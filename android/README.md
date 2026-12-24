# 墨渊 6.3 安卓版

发布包为 MoYuan-Android-6.3-build7.apk，支持 ARM64 和 ARMv7，最低 Android 5.0。下载后用手机的文件管理器打开 APK。请先核对随包提供的 SHA256SUMS.txt，只安装来自可信来源的文件。build 6 与 build 7 使用相同包名和测试证书。若签名不一致，请先保留旧安装和存档。

## 手机上怎么玩

横屏进入游戏，点按卡牌和目标，长按查看卡牌详情，松开会收起预览。先在练习战中试一张防御牌，再进入冒险或与朋友组队。联机使用协议 16，双方要选择同一服务器或同一局域网。普通好友房凭房号加入。在支持房间列表的服务器上可浏览公开房间，退出大厅后点「再加入」可尝试回房。后台切换可能中断连接，联机时请保持游戏在前台。

## 从源码构建

Windows 上使用 Python 3.10 或更新版本、JDK 17、Android SDK 平台 35 和构建工具 35、NDK r27d、CMake 和 Ninja。先把 cmake、ninja 添加到 PATH。准备带 external 的 Cocos2d-x 4.0 完整版。以下路径按本机安装位置调整。

在仓库根目录运行前两行，会把共用的战斗代码、资源与本目录的移动端界面、触控处理合成一个独立工程。目标目录已存在时脚本会停止，请先保留上次工程。使用独立安卓源码压缩包时，直接进入解压出的目录，从第三行开始。

~~~powershell
python android/prepare.py
Set-Location build-android-src
$env:JAVA_HOME = 'D:\tools\jdk-17'
$env:ANDROID_BUILD_TOOLS = 'D:\Android\sdk\build-tools\35.0.0'
$env:ANDROID_JAR = 'D:\Android\sdk\platforms\android-35\android.jar'
$env:ANDROID_NDK_HOME = 'D:\Android\ndk-r27d'
$env:COCOS2DX_ROOT_PATH = 'D:\engines\cocos2d-x-4.0'
$env:MOYUAN_KEYSTORE = 'D:\keys\moyuan-local.p12'
$secret = Read-Host '本地测试签名口令' -AsSecureString
$env:MOYUAN_KEY_PASSWORD = [System.Net.NetworkCredential]::new('', $secret).Password
try {
    python scripts/package_android.py all --jobs 5
} finally {
    Remove-Item Env:\MOYUAN_KEY_PASSWORD
}
~~~

构建入口为 scripts/package_android.py。脚本读取 app/build.gradle 中的版本号，直接调用 CMake、Android SDK 和 JDK，无需启动 Gradle。签名文件不存在时，脚本会创建个人测试证书。请将其保存在仓库外。个人签名的包无法覆盖发布包。输出在 dist 目录下。

本次构建已检查两个架构、签名、资源和 16 KB 对齐。真机安装、长按与抬手、前后台切换、手机与电脑异地联机仍需在实际设备上验证。
