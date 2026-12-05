# 分工与可递交文件清单

（版本：2026-12-05）

本项目由两名成员共同完成，按模块划分负责范围。下面的「模块文件数」不含公共文档；公共文档（`README.md`、`CONTRIBUTING.md`、`docs/`，共 10 个文件）两份个人包各带一份，方便单独阅读。

## 1. 负责范围

| 成员 | 负责模块 | 模块文件数 | 体量 |
| ---- | -------- | --------: | ---: |
| 成员一（[xuzichen562-debug](https://github.com/xuzichen562-debug)） | 基础架构：`Classes/core/battle/`、`Classes/core/common/`；联机与服务器：`Classes/net/`、`server/`；冒险流程：`Classes/adventure/`（含联机冒险）；入口：`Classes/app/`；测试：`tests/`；构建与配置：`CMakeLists.txt`、`proj.win32/`、`proj.linux/`、`scripts/package_release.ps1`、`.github/` 和根目录配置 | 107 | 约 826 KB |
| 成员二（[Yu3e1](https://github.com/Yu3e1)） | 卡牌与内容：`Classes/core/` 下的 `card/`、`character/`、`content/`、`effect/`、`enemy/`、`glyph/`、`item/`、`relic/`；界面与视觉：`Classes/scenes/`、`Classes/ui/`；美术资源：`Resources/`（30 张单位图、两个字体及许可）；美术生成脚本：`scripts/make_unit_art.py`；第三方登记：`third_party/` | 131 | 约 14.7 MB |

两人合计 248 个文件（含公共文档 10 个）。文件数接近（107 : 131），体量差异主要来自成员二负责的美术图片（约 14 MB）。

## 2. 各模块体量

| 模块 | 文件数 | 体量 | 负责 |
| ---- | -----: | ---: | ---- |
| 卡牌与内容 | 32 | 149.6 KB | 二 |
| 界面与视觉 | 59 | 407.7 KB | 二 |
| 美术资源 | 38 | 14474.2 KB | 二 |
| 测试 | 27 | 461.2 KB | 一 |
| 联机与服务器 | 27 | 128.7 KB | 一 |
| 冒险流程 | 25 | 144.2 KB | 一 |
| 战斗核心流程 | 14 | 78.1 KB | 一 |
| 构建与配置 | 11 | 9.8 KB | 一 |
| 入口与工具 | 3 | 3.8 KB | 一 |
| 美术生成脚本 | 1 | 5.6 KB | 二 |
| 第三方登记 | 1 | 0.4 KB | 二 |
| 公共文档 | 10 | 567.7 KB | 两人共用 |

## 3. 可递交文件清单

| 类别 | 内容 | 是否提交 |
| ---- | ---- | -------- |
| 源码 | `Classes/`、`server/`、`proj.win32/`、`proj.linux/`、`CMakeLists.txt` | 是 |
| 测试 | `tests/`（含 `tests/README.md`、数值模拟工具和联机冒险测试） | 是 |
| 资源 | `Resources/`（字体、单位图与许可） | 是 |
| 构建脚本与 CI | `scripts/`、`.github/` | 是 |
| 文档 | `README.md`、`CONTRIBUTING.md`、`docs/` | 是 |
| AI 使用记录 | `docs/ai-logs/` | 是（课程要求） |
| 引擎 | `cocos2d/` | 否（体积大，按 README 自行下载） |
| 构建产物与缓存 | `build*/`、`dist/`、`.vs/`、`CMakeCache.txt` 等 | 否 |
| 版本库元数据 | `.git/` | 否（提交包不含） |
| 存档与战绩 | `%LOCALAPPDATA%\DeckbuilderCoop\` 下的两个文本文件 | 否 |

## 4. 提交包

- `MoYuan-submit-member1-2026-12-05.zip`：成员一的模块 + 公共文档 + 提交说明 + 文件清单 + 校验脚本。
- `MoYuan-submit-member2-2026-12-05.zip`：成员二的模块 + 公共文档 + 提交说明 + 文件清单 + 校验脚本。

两份包的并集（去掉公共文档的重复）就是完整工程。需要能直接编译运行的整包时，把两份合并即可，或另行生成。

## 5. 说明

实现过程中使用了 AI 辅助，具体范围、对应的提交与模块见 [`docs/ai-logs/README.md`](ai-logs/README.md)。本表只划分负责范围，不改变各模块里 AI 生成代码的登记。