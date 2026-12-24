# 《墨渊》客户端构建指南

[返回首页](../README.md) · [测试说明](../tests/README.md) · [联机与服务器](playing.md#联机步骤)

## 开发环境

| 项目 | 版本 |
| ---- | ---- |
| 操作系统 | Windows 11 x64（主要开发平台）；Ubuntu 24.04 也能编译运行，见「Linux 上构建」 |
| IDE / 编译器 | Visual Studio 2026（18.x，MSVC v145 工具集，需安装「使用 C++ 的桌面开发」）；VS 2022（v143）也可以。Linux 上是 GCC 13 |
| CMake | VS 自带的 4.3.1 即可（建议 3.12 及以上）；CMake 4.x 需加 `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`，见下方 |
| Cocos2d-x | 4.0（官方完整包） |
| Python | 不需要（只有 `cocos` 命令行工具才用 Python 2.7，本项目直接用 CMake） |
| C++ 标准 | C++14 |

## 准备工程

如果已有源码包，完整解压后进入含有 `CMakeLists.txt` 的目录。从 Git 获取代码时，请确认所用分支和试玩包版本一致。

```powershell
git clone https://github.com/Yu3e1/deckbuilder_coop_2026.git
cd deckbuilder_coop_2026
```

### 1. 获取 Cocos2d-x 引擎

下载官方完整包 [cocos2d-x-4.0.zip](https://digitalocean.cocos2d-x.org/Cocos2D-X/cocos2d-x-4.0.zip)（约 271 MB，已包含 `external/` 预编译第三方库），解压后把 `cocos2d-x-4.0` 文件夹**改名为 `cocos2d`** 放到仓库根目录（该目录已在 `.gitignore` 中忽略，不会被提交）：

```
<仓库根目录>/
├── cocos2d/        ← 引擎放这里（里面应有 cocos/、external/、cmake/）
├── Classes/
├── Resources/
└── CMakeLists.txt
```

### 2. 生成工程并编译（Windows）

在仓库根目录打开 PowerShell：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32 '-DCMAKE_POLICY_VERSION_MINIMUM=3.5'
cmake --build build --config Debug
```

注意事项：

- **`-A Win32` 不能省**：Cocos2d-x 4.0 在 Windows 上只支持 32 位。
- **生成器名称**：VS 2026 用 `"Visual Studio 18 2026"`，VS 2022 用 `"Visual Studio 17 2022"`。
- **`-DCMAKE_POLICY_VERSION_MINIMUM=3.5`**：CMake 4.x 不再接受引擎里旧的 `cmake_minimum_required` 写法，需要这个参数；用 CMake 3.x 可以省略。
- **PowerShell 里这个参数要加单引号**，否则 PowerShell 会在 `.` 处把参数拆开，CMake 拿到的值变成 `3` 而报错。
- 如果 `cmake` 不在 PATH 中，可以用 VS 自带的：`<VS安装目录>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`，或者在「Developer PowerShell for VS」里运行。
- 首次构建会编译引擎，后续构建通常只需重新编译受影响的文件。
- 也可以直接用 VS 打开 `build/DeckbuilderCoop.sln`，把 `DeckbuilderCoop` 设为启动项目后按 F5 调试。

### 3. Linux 上构建（Ubuntu 24.04，GCC 13）

同一份代码在 Linux 上也能编译运行，下面的步骤在 Ubuntu 24.04 上实际操作过。macOS 没有试过。

安装编译工具和引擎需要的开发库（`fonts-noto-cjk` 是游戏自带的字体文件加载失败时备用的中文字体）：

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake git \
  libglew-dev libglfw3-dev libx11-dev libxrandr-dev libxi-dev libxinerama-dev \
  libxcursor-dev libxmu-dev libxxf86vm-dev libgl1-mesa-dev libglu1-mesa-dev \
  libfontconfig1-dev libfreetype-dev libpng-dev libjpeg-dev libwebp-dev \
  libtiff-dev zlib1g-dev libsqlite3-dev libcurl4-openssl-dev libssl-dev \
  libgtk-3-dev fonts-noto-cjk
```

获取引擎（和 Windows 用的是同一个 4.0 版本），放到仓库根目录的 `cocos2d/`：

```bash
# 在工程根目录执行
git clone --depth 1 --branch cocos2d-x-4.0 https://github.com/cocos2d/cocos2d-x.git cocos2d
git clone --depth 1 --branch metal-support-22 https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin.git /tmp/cocos-external
cp -r /tmp/cocos-external/* cocos2d/external/
```

编译和运行：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build -j
project_root="$PWD"
cd build/bin/DeckbuilderCoop
LD_LIBRARY_PATH="$project_root"/cocos2d/external/linux-specific/fmod/prebuilt/64-bit ./DeckbuilderCoop
```

说明：

- 引擎 4.0 比较旧，在 GCC 13 和新版 glibc 上直接编会遇到两个问题（缺头文件、预编译的物理库找不到 `__powf_finite` 等符号）。这两处已经在本仓库的 `CMakeLists.txt` 和 `proj.linux/libm_compat.cc` 里处理了，不需要改引擎，也不需要额外的参数。
- `LD_LIBRARY_PATH` 是为了让系统找到引擎自带的音频库 `libfmod.so`。
- 没有显示器的机器（例如服务器、容器）可以用虚拟显示运行：`Xvfb :99 -screen 0 1280x720x24 +extension GLX &`，然后在上面的运行命令前加 `DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1`。
- 已知差别：Linux 上文字换行由引擎自己处理，个别带数字的长句子换行位置和 Windows 不同；规则、联机和操作完全一样。

## Windows 运行及打包

编译完成后可执行文件位于 `build/bin/DeckbuilderCoop/Debug/DeckbuilderCoop.exe`（Release 配置则在 `Release/` 下），运行所需的 `Resources/` 和 DLL 会被自动复制到同目录。双击 exe 即可启动。

窗口刚打开时会按屏幕大小自动放大（最多占屏幕的八成），也可以拖动边框改大小或点最大化；画面按 16:9 等比缩放，窗口比例不同时上下或左右留黑边。

### 打包可执行程序

仓库里有一个打包脚本，在仓库根目录的 PowerShell 里运行：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package_release.ps1
```

它会编译 Release 版，把 `DeckbuilderCoop.exe`、引擎的 DLL、`Resources/` 和一份运行说明放进 `dist\MoYuan\`，再压缩成 `dist\MoYuan-win32.zip`（`dist/` 不入库）。用 VS 2022 时加 `-Generator "Visual Studio 17 2022"`；`cmake` 不在 PATH 里时加 `-CMake "<cmake.exe 的完整路径>"`。

### 排查构建问题

- 报引擎目录缺失时，检查是否多套了一层目录。应当能直接找到 `cocos2d/cocos/CMakeLists.txt`。
- 从其他架构、不同 Visual Studio 版本或不同目录切换工程时，请给 `-B` 指定新目录，并在后续构建命令中使用同一目录。
- 免安装包 `MoYuan-6.2-Portable.zip` 使用 `MoYuanPreview.exe`。上述脚本生成的本机打包版使用 `DeckbuilderCoop.exe`。保留各自的运行库和资源，避免跨目录混用。
- Win32 客户端和引擎使用动态运行库。Cocos2d-x 4.0 的部分预编译图像库还请求静态库，根目录 CMake 只在客户端链接时排除冲突项。编译器对引擎自身的类型转换提示与项目源码警告应分开核对。
- Windows 客户端采用二维卡牌布局和动画，不使用物理模拟。CMake 在编译引擎与客户端时一并关闭 Chipmunk 和 Bullet，避免链接未使用的物理库。

## 项目结构

```
├── Classes/              团队编写的源码（Google C++ Style）
│   ├── app/              程序入口、AppDelegate
│   ├── core/             战斗规则核心（不依赖 Cocos，可单元测试）
│   │   ├── battle/       战斗流程、回合、牌堆、战斗日志
│   │   ├── card/         卡牌定义
│   │   ├── character/    可玩角色与专属机制
│   │   ├── content/      内容总表：注册全部内容、按 id 搭建战斗
│   │   ├── effect/       伤害、护盾、中毒、晕墨、纸裂等效果结算
│   │   ├── enemy/        敌人与意图
│   │   ├── glyph/        「成字」玩法：笔画、字、字帖
│   │   ├── item/         一次性道具「墨丸」的定义
│   │   └── relic/        遗物与触发时机
│   ├── adventure/        冒险：三章随机地图、路线分支、战后选牌、休整、奇遇、墨坊、种子、难度阶梯、存档、战绩；联机冒险的规则（投票选路、全队的战斗）（不依赖 Cocos，可单元测试）
│   ├── net/              联机：房间、多房间服务器、消息协议、同步
│   ├── scenes/           Cocos 场景（主菜单、冒险的选角色 / 地图 / 休整 / 奇遇 / 墨坊 / 挑遗物 / 选牌 / 结算、练习战准备、战斗、联机入口、联机房间），以及存档和战绩文件的读写
│   ├── ui/               界面小工具（配色与字体、文字、面板、按钮、印章、血条、卡牌牌面、牌组网格、墨丸图标、人物图和头像）
│   └── util/             预留目录
├── Resources/            运行时资源目录（`fonts/` 里是两个字体文件，`images/units/` 里是角色和怪物的人物图；没有音效）
├── server/               独立服务器（控制台程序，不依赖引擎）
├── tests/                战斗规则、冒险流程和联机模块的单元测试
│   └── sim/              数值模拟工具（成字率和通关统计），不是测试
├── .github/workflows/    GitHub 自动编译和测试（Windows + Linux）
├── proj.win32/           Windows 平台入口
├── proj.linux/           Linux 平台入口
└── docs/                 项目文档
    ├── design.md         游戏规则、战斗流程与联机同步
    ├── diagrams/         战斗与联机流程
    └── third-party.md    第三方代码与素材来源、许可
```
