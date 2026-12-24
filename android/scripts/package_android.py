"""Build a local Android test APK with CMake, Ninja, JDK 17 and Android SDK tools."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
WORK = Path("build-apk")
WORK.mkdir(exist_ok=True)
os.environ["TEMP"] = os.environ["TMP"] = str(WORK.resolve())
tempfile.tempdir = str(WORK.resolve())
APP = Path("proj.android/app")
ENGINE = Path(os.environ.get("COCOS2DX_ROOT_PATH", "cocos2d")).resolve()
ABIS = ("arm64-v8a", "armeabi-v7a")
LIB = "libDeckbuilderCoop.so"



def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def native(abi, jobs):
    out = WORK / abi
    ndk = Path(os.environ["ANDROID_NDK_HOME"])
    toolchain = ndk / "build/cmake/android.toolchain.cmake"
    ninja = shutil.which("ninja")
    if not ninja or not toolchain.is_file():
        raise RuntimeError("Check Ninja and ANDROID_NDK_HOME")
    run("cmake", "-S", ".", "-B", out, "-G", "Ninja",
        "-DCMAKE_MAKE_PROGRAM=" + Path(ninja).as_posix(),
        "-DCOCOS2DX_ROOT_PATH=" + ENGINE.as_posix(),
        "-DCMAKE_TOOLCHAIN_FILE=" + toolchain.as_posix(),
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5", "-DCMAKE_BUILD_TYPE=Release",
        "-DANDROID_ABI=" + abi, "-DANDROID_PLATFORM=android-21",
        "-DANDROID_STL=c++_static", "-DANDROID_ARM_NEON=ON",
        "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
        "-DCMAKE_CXX_FLAGS=-frtti -fexceptions -fsigned-char -include cstdint -include cstring -include functional -include limits -Wno-deprecated-declarations",
        "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384",
        "-DBUILD_EDITOR_COCOSTUDIO=OFF")
    run("cmake", "--build", out, "--target", "DeckbuilderCoop",
        "--parallel", jobs, "--", "-k", "6")
    strip = ndk / "toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe"
    run(strip, "--strip-unneeded", "-o", out / "stripped.so", out / LIB)


def bytecode(bt, platform, jdk):
    src = ENGINE / "cocos/platform/android/java"
    generated = WORK / "generated"
    generated.mkdir(exist_ok=True)
    run(bt / "aidl.exe", "-I" + str(src / "src"), "-o" + str(generated),
        src / "src/com/enhance/gameservice/IGameTuningService.aidl")
    # Windows aidl writes its command line using the local code page.
    # Drop only this generated comment so javac can read UTF-8 under Chinese paths.
    aidl_java = generated / "com/enhance/gameservice/IGameTuningService.java"
    aidl_java.write_bytes(re.sub(rb"(?m)^ \* Using: [^\n]*\n", b"", aidl_java.read_bytes(), count=1))
    (generated / "BuildConfig.java").write_text(
        "package org.cocos2dx.lib; public final class BuildConfig {"
        " public static final boolean DEBUG=false; }", encoding="ascii")
    jars = sorted((src / "libs").glob("*.jar"))
    sources = [f for base in (src / "src", APP / "src", generated)
               for f in base.rglob("*.java")]
    with tempfile.TemporaryDirectory(dir=WORK) as classes:
        run(jdk / "javac.exe", "-encoding", "UTF-8", "-source", "8",
            "-target", "8", "-bootclasspath", platform, "-classpath",
            os.pathsep.join(map(str, jars)), "-d", classes, *sources)
        run(jdk / "jar.exe", "cf", WORK / "game.jar", "-C", classes, ".")
    run(jdk / "java.exe", "-cp", bt / "lib/d8.jar", "com.android.tools.r8.D8", "--min-api", 21,
        "--lib", platform, "--release", "--output", WORK, WORK / "game.jar", *jars)


def package(bt, platform, jdk):
    gradle = (APP / "build.gradle").read_text(encoding="utf-8")
    code = re.search(r'versionCode\s+(\d+)', gradle)[1]
    version = re.search(r'versionName\s+"([^"]+)"', gradle)[1]
    output = Path("dist") / f"MoYuan-Android-{version}-build{code}.apk"
    base = WORK / "resources.apk"
    apk = WORK / "unsigned.apk"
    run(bt / "aapt2.exe", "compile", "--dir", APP / "res", "-o", WORK / "resources.zip")
    run(bt / "aapt2.exe", "link", "-o", base, "--manifest", APP / "AndroidManifest.xml",
        "-I", platform, "--min-sdk-version", 21, "--target-sdk-version", 35,
        "--rename-manifest-package", "com.moyuan.deckbuilder.lantern",
        "--version-code", code, "--version-name", version, "-A", "Resources", WORK / "resources.zip")
    # Keep AAPT2's compression choices, with matching local and central headers.
    with zipfile.ZipFile(base) as resources, zipfile.ZipFile(apk, "w", zipfile.ZIP_DEFLATED) as archive:
        for entry in resources.infolist():
            archive.writestr(entry.filename, resources.read(entry), compress_type=entry.compress_type)
        archive.write(WORK / "classes.dex", "classes.dex")
        for abi in ABIS:
            archive.write(WORK / abi / "stripped.so", f"lib/{abi}/{LIB}")
    aligned = WORK / "aligned.apk"
    run(bt / "zipalign.exe", "-f", "-P", 16, 4, apk, aligned)
    key = Path(os.environ["MOYUAN_KEYSTORE"]).resolve()
    if not os.environ.get("MOYUAN_KEY_PASSWORD"):
        raise RuntimeError("Set MOYUAN_KEY_PASSWORD first")
    if not key.exists():
        key.parent.mkdir(parents=True, exist_ok=True)
        run(jdk / "keytool.exe", "-genkeypair", "-alias", "moyuan", "-keyalg", "RSA",
            "-keysize", 3072, "-validity", 10000, "-keystore", key, "-storetype", "PKCS12",
            "-storepass:env", "MOYUAN_KEY_PASSWORD", "-dname", "CN=MoYuan Local Test")
    sign = (jdk / "java.exe", "-jar", bt / "lib/apksigner.jar")
    output.parent.mkdir(exist_ok=True)
    run(*sign, "sign", "--ks", key, "--ks-pass", "env:MOYUAN_KEY_PASSWORD",
        "--v4-signing-enabled", "false", "--out", output, aligned)
    run(*sign, "verify", "--verbose", "--print-certs", output)
    run(bt / "zipalign.exe", "-c", "-P", 16, 4, output)
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
        for f in Path("Resources").rglob("*"):
            if f.is_file() and not f.name.startswith("."):
                assert archive.read("assets/" + f.relative_to("Resources").as_posix()) == f.read_bytes(), f
    print(output.resolve())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("step", choices=["all", "java", "package", *ABIS], default="all", nargs="?")
    parser.add_argument("--jobs", default=12, type=int)
    args = parser.parse_args()
    for arch in ABIS:
        if args.step in ("all", arch):
            native(arch, args.jobs)
    if args.step in ("all", "java", "package"):
        tools = Path(os.environ["ANDROID_BUILD_TOOLS"])
        android = Path(os.environ["ANDROID_JAR"])
        java = Path(os.environ["JAVA_HOME"]) / "bin"
        if args.step != "package":
            bytecode(tools, android, java)
        if args.step != "java":
            package(tools, android, java)
