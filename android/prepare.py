"""Assemble a standalone Android tree from a clean checkout."""
from pathlib import Path
import shutil

here = Path(__file__).resolve().parent
root = here.parent
out = root / "build-android-src"
out.mkdir(exist_ok=False)
for base, names in [(root, ["Classes", "Resources", "cmake"]),
                    (here, ["Classes", "proj.android", "scripts"])]:
    for name in names:
        shutil.copytree(base / name, out / name, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("saves", "*.sav*", "*.log", "__pycache__"))
for name in ["CMakeLists.txt", "README.md"]:
    shutil.copy2(here / name, out / name)
print(out)
