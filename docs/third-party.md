# 第三方代码与素材

本页记录客户端使用的引擎、随包运行库和资源。引擎与项目源码分开放置。团队代码位于 `Classes/`、`server/`、`tests/` 和平台入口中。

## 第三方库

| 名称 | 版本 | 来源 | 用途 | 许可 | 位置 |
| ---- | ---- | ---- | ---- | ---- | ---- |
| Cocos2d-x | 4.0 | https://github.com/cocos2d/cocos2d-x | 游戏引擎：窗口、渲染、文字、输入事件、场景切换 | MIT | 本地 `cocos2d/`（不入库） |

Windows 免安装包附带 `glew32.dll` 和 `zlib1.dll`，用于 OpenGL 扩展加载和压缩数据处理，来源为引擎随附组件。另附 `msvcp140.dll`、`vcruntime140.dll`，用于运行 MSVC 编译的程序。依赖信息可查阅 [GLEW](https://glew.sourceforge.net/credits.html)、[zlib](https://zlib.net/zlib_license.html) 和 [Microsoft Visual C++ 运行库](https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files)。源码构建时，引擎会按构建配置复制所需的动态库。

以下模块在项目中实现，便于对照代码核查。

| 功能 | 自己实现的位置 | 没有使用 |
| ---- | -------------- | -------- |
| 单元测试框架 | `tests/test_framework.h`（`TEST`、`EXPECT_EQ` 等宏，约一个头文件） | GoogleTest、Catch2、doctest |
| 联机消息的编解码和分帧 | `Classes/net/byte_buffer.*`、`message.*`、`frame_codec.*` | Protobuf、JSON 库、MessagePack |
| 网络收发 | `Classes/net/socket.*`：直接调用操作系统的套接字接口（Winsock / POSIX） | Boost.Asio、ENet、引擎自带的网络模块 |
| 随机地图生成、奖励和遗物的随机抽取 | `Classes/adventure/chapters.cc`、`adventure_run.cc`（只用 C++ 标准库的 `std::mt19937`） | 任何第三方算法库 |

C++ 标准库和操作系统自带的接口不算第三方库。

## 美术 / 音效 / 字体

### 视觉设计与 AI 辅助创作

本项目的大多数美术图片采用 AI 辅助生成，包括全部 19 张玩家角色与敌人立绘、战斗背景和卡面插图。

本组确定纸墨风格、界面布局和交互需求，编写提示词，并根据试玩反馈提出修改意见。AI 辅助完成以下工作。

- **战斗 UI**　辅助设计字帖、能量显示和卡牌分类标记，并协助实现界面代码。攻击牌用朱红剑形，防御牌用青绿盾形，同时保留文字标签。
- **特效**　辅助设计出牌、受击和状态变化的视觉反馈。游戏运行时，由 Cocos2d-x 根据战斗事件播放动画并显示数值。
- **图像**　辅助生成角色与敌人立绘、水墨湖景（`Resources/images/terrace.png`）、玉石能量球与宣纸牌框（`Resources/images/jade_paper.png`）和九幅共用的卡面插图（`Resources/images/card_inks.png`）。背景只保留一段远山、雾中的湖面和石台，渲染时降低背景不透明度，突出角色、意图和手牌。

### 资源清单

**没有使用音效**。`Resources/` 下的 `audio/`、`data/` 目录是空的（只有占位用的 `.gitkeep`）。

- 人物立绘共 19 张，位于 `Resources/images/units/`。其中 15 个单位另有 `_icon.png` 头像，另外 4 个单位的头像由游戏从立绘中截取。
- 面板、印章、血条和分类图标由代码绘制，卡面插图从图集中按区域取用。
- 文字：用 `Resources/fonts/` 里的两个字体文件显示（`cocos2d::Label::createWithTTF`），随游戏一起分发；字体文件加载失败时退回操作系统自带的字体。
- 音效：目前没有声音。

| 图片（`Resources/images/units/`） | 对应的单位 | 来源 |
| ---- | ---- | ---- |
| `keyinshi`、`cuojian` | 刻印师（玩家角色）、错简之主（首领） | 本组提供提示词，AI 辅助绘制 |
| `zhidengren`、`xianyueli` | 执灯人（玩家角色）、衔月鲤（第二章首领） | 按水墨风格和角色设定使用提示词，AI 辅助生成透明立绘，头像在游戏中按区域取用 |
| `yanwei`、`shishi` | 砚卫、蚀师（玩家角色） | 本组成员原创，绘制时用了 AI 工具辅助 |
| `zhimei`、`modu`、`shudu`、`fengtiao`、`tuoying`、`yankui`、`canjuanling`、`modi`、`motan`、`jinshu` | 纸魅、墨蠹、书蠹、封条、拓影、砚傀、残卷灵、墨滴、墨潭、禁书（普通敌人） | 本组成员原创，绘制时用了 AI 工具辅助 |
| `jingyingdumu` | 蠹母（精英） | 本组成员原创，绘制时用了 AI 工具辅助 |
| `wuzibei`、`yuanying` | 无字碑、渊影（首领） | 本组成员原创，绘制时用了 AI 工具辅助 |

| 文件 | 来源 | 作者 | 用途 |
| ---- | ---- | ---- | ---- |
| `Resources/fonts/MaShanZheng-Regular.ttf` | 马善政毛笔楷书（Ma Shan Zheng），https://github.com/google/fonts 的 `ofl/mashanzheng` | The Ma Shan Zheng Project Authors | 标题、牌名、按钮、字帖上的大字 |
| `Resources/fonts/MoyuanKai-Regular.ttf` | 从霞鹜文楷 GB（https://github.com/lxgw/LxgwWenKaiGB）里只保留常用字裁剪出来的版本，裁剪后换了名字 | LXGW（霞鹜文楷基于 Fontworks 的 Klee One 字体） | 说明、日志等正文小字，以及带数字的文字 |

## 参考但没有使用其内容的作品

| 作品 | 参考了什么 | 没有使用什么 |
| ---- | ---------- | ------------ |
| 《杀戮尖塔》（Slay the Spire）、网页试玩 Slay the Web | 卡组构筑类游戏通用的玩法思路：抽牌、能量、护盾、敌人意图、分支地图、战后选牌、休整时升级牌、文字事件、商店和删牌 | 代码、名称、美术、音效、文字、数值 |

游戏的世界观、角色、卡牌、遗物、敌人、奇遇都是本项目自己设计的，详见 [`design.md`](design.md) 第 7 节。
