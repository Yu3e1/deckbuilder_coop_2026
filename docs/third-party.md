# 第三方代码与素材

课程要求：使用第三方库或授权素材时，须注明来源、用途及许可；第三方源码放在 `third_party/`，与团队代码分开。

## 第三方库

| 名称 | 版本 | 来源 | 用途 | 许可 | 位置 |
| ---- | ---- | ---- | ---- | ---- | ---- |
| Cocos2d-x | 4.0 | https://github.com/cocos2d/cocos2d-x | 游戏引擎（课程指定）：窗口、渲染、文字、输入事件、场景切换 | MIT | 本地 `cocos2d/`（不入库） |

除 Cocos2d-x 外**没有使用任何第三方库**，`third_party/` 目录里目前没有第三方源码。下面这些常见的现成方案都没有用，对应的功能是自己写的：

| 功能 | 自己实现的位置 | 没有使用 |
| ---- | -------------- | -------- |
| 单元测试框架 | `tests/test_framework.h`（`TEST`、`EXPECT_EQ` 等宏，约一个头文件） | GoogleTest、Catch2、doctest |
| 联机消息的编解码和分帧 | `Classes/net/byte_buffer.*`、`message.*`、`frame_codec.*` | Protobuf、JSON 库、MessagePack |
| 网络收发 | `Classes/net/socket.*`：直接调用操作系统的套接字接口（Winsock / POSIX） | Boost.Asio、ENet、引擎自带的网络模块 |
| 随机地图生成、奖励和遗物的随机抽取 | `Classes/adventure/chapters.cc`、`adventure_run.cc`（只用 C++ 标准库的 `std::mt19937`） | 任何第三方算法库 |

C++ 标准库和操作系统自带的接口不算第三方库。

## 美术 / 音效 / 字体

用到的素材有两类：15 张人物图片（本组原创，绘制时用了 AI 工具辅助，不是从别的游戏或网上取的）和两个外部字体文件，见下面两张表。**没有使用音效**。`Resources/` 下的 `audio/`、`data/` 目录是空的（只有占位用的 `.gitkeep`）。

- 人物：角色和怪物的形象用 `Resources/images/units/` 里的图片。每个单位两个文件：`<名字>.png` 是战斗里站在场上的大图，`<名字>_icon.png` 是圆形小头像。这两个文件是用仓库里的 `scripts/make_unit_art.py` 从原图处理出来的（缩放、加一圈像墨晕开一样的透明边、裁出头像），脚本是本组自己写的。
- 界面的其余部分：卡牌牌面、面板、印章、血条、背景、图标全部用代码绘制（`Classes/ui/`），配色集中在 `Classes/ui/theme.h`。
- 文字：用 `Resources/fonts/` 里的两个字体文件显示（`cocos2d::Label::createWithTTF`），随游戏一起分发；字体文件加载失败时退回操作系统自带的字体。
- 音效：目前没有声音。

| 图片（`Resources/images/units/`） | 对应的单位 | 来源 |
| ---- | ---- | ---- |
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
| 《杀戮尖塔》（Slay the Spire）、课程提供的网页试玩 Slay the Web | 卡组构筑类游戏通用的玩法思路：抽牌、能量、护盾、敌人意图、分支地图、战后选牌、休整时升级牌、文字事件、商店和删牌 | 代码、名称、美术、音效、文字、数值 |

游戏的世界观、角色、卡牌、遗物、敌人、奇遇都是本项目自己设计的，详见 [`design.md`](design.md) 第 8 节。
