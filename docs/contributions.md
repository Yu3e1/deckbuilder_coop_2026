# 《墨渊》团队分工与交付说明

[返回首页](../README.md) · [项目结构](build.md#项目结构) · [测试说明](../tests/README.md)

## 成员与模块

按项目原有分工列出两位成员主要维护的模块。多个模块会共同完成一次操作，具体改动以 Git 提交记录为准。

| 成员 | 主要工作 | 代码与资源位置 |
| --- | --- | --- |
| [xuzichen562-debug](https://github.com/xuzichen562-debug) | 战斗流程和命令校验、回合结算、战斗日志 | `Classes/core/battle/`、`Classes/core/common/` |
| xuzichen562-debug | 冒险地图、战后选牌、存档、联机冒险 | `Classes/adventure/` |
| xuzichen562-debug | 建房、消息同步、重连和独立服务器 | `Classes/net/`、`server/` |
| xuzichen562-debug | 客户端入口、测试、跨平台构建与打包 | `Classes/app/`、`tests/`、`proj.win32/`、`proj.linux/`、根目录 CMake、`scripts/package_release.ps1`、`.github/workflows/` |
| [Yu3e1](https://github.com/Yu3e1) | 卡牌、角色能力、敌人意图和首领机制 | `Classes/core/` 中的 `card/`、`character/`、`enemy/` 和 `content/` |
| Yu3e1 | 效果、成字、墨丸与遗物 | `Classes/core/` 中的 `effect/`、`glyph/`、`item/` 和 `relic/` |
| Yu3e1 | 菜单、地图、战斗界面、联机界面与视觉效果 | `Classes/scenes/`、`Classes/ui/` |
| Yu3e1 | 角色和敌人立绘、卡面、背景与字体资源 | `Resources/`、`scripts/make_unit_art.py`，详见[素材说明](third-party.md) |

## 一次递牌如何跨模块完成

1. 战斗界面根据当前手牌和队友状态显示可选目标。队友已结束回合、倒下或手牌已满时，界面会将其排除在可选目标之外。可查看[操作判断](../Classes/ui/coop_input.h)。
2. 联机模块把玩家操作发给房主或服务器。战斗规则复核状态，合法时才转移手牌并记录递牌者。可查看[命令校验与结算](../Classes/core/battle/battle_commands.cc)。
3. 接牌者在本回合打出这张牌时，战斗流程检查受援条件，再调用递牌角色的 `Assist`。砚卫提供护盾，执灯人让队友抽牌。可查看[角色实现](../Classes/core/character/characters.cc)。
4. 各端根据同步结果刷新手牌和笔触。可用[援助规则测试](../tests/core/assist_test.cc)、[联机输入测试](../tests/ui/coop_input_test.cc)和[本机 TCP 测试](../tests/net/tcp_test.cc)分别核对。

## 如何查看开发记录

在包含 Git 历史的项目目录中执行下列命令。查看具体提交时，可用 `git show` 加提交编号核对差异。

```bash
git shortlog -sne HEAD
git log --oneline -- Classes/core/battle Classes/adventure Classes/net server tests
git log --oneline -- Classes/core/card Classes/core/character Classes/scenes Classes/ui Resources
```

## 交付内容

| 用途 | 文件 | 使用方式 |
| --- | --- | --- |
| 阅读和编译 | `MoYuan-6.3-Source.zip` | 包括 `Classes/`、`Resources/`、平台入口、服务器、测试、脚本、构建配置、README 和 `docs/`。客户端另需 Cocos2d-x 4.0。 |
| Windows 直接试玩 | `MoYuan-6.3-Portable.zip` | 全部解压，双击 `MoYuanPreview.exe`。一起保留 DLL、`Resources/`、试玩和联机说明。 |
| 安卓直接试玩 | `MoYuan-Android-6.3-build7.apk` | 使用 ARM64 或 ARMv7 设备，详见[安卓说明](../android/README.md)。 |
| 自行搭建服务 | `MoYuan-6.3-Server.zip` | 按[联机指南](playing.md#联机步骤)运行 `DeckbuilderServer.exe`。使用默认在线服务或局域网直连时无须此包。 |

上述文件对应 6.3 发布版。编译生成的文件、引擎副本、个人存档、测试日志和 `.git/` 不放入源码压缩包。
