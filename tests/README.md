# 《墨渊》自动化测试

[返回首页](../README.md) · [设计与结算规则](../docs/design.md) · [联机操作](../docs/playing.md#联机步骤)

## 运行

在项目根目录使用 C++14 编译器和 CMake。测试不需要 Cocos2d-x，也不需要开启游戏或公网服务器。

### Windows

以下命令在 Visual Studio 2026 的 Developer PowerShell 中执行。使用 VS 2022 时把生成器换成 `Visual Studio 17 2022`。将三处 `Release` 改成 `Debug` 即可检查调试版。

```powershell
cmake -S tests -B build-tests -G "Visual Studio 18 2026" -A Win32
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release -V
.\build-tests\Release\core_tests.exe
```

最后一行可选，用于直接查看每一项测试的结果。只想查看失败信息时，把 CTest 的 `-V` 换成 `--output-on-failure`。

### Linux

```bash
cmake -S tests -B build-tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build-tests -j
ctest --test-dir build-tests -V
```

### 如何读结果

项目向 CTest 注册了一个名为 `core_tests` 的测试程序，所以汇总显示 `1/1`。程序内部逐条运行 **588 个用例**，全部通过时会显示 `588 / 588 tests passed`，退出码为 0。

| 目录 | 用例数 | 重点 |
| --- | ---: | --- |
| `core/` | 261 | 战斗结算、角色和卡牌、遗物、成字、递牌与非法操作 |
| `adventure/` | 116 | 随机地图、选牌、跨战斗状态、存档与多人冒险 |
| `net/` | 160 | 消息编解码、房间同步、响应计时、断线重连、本机 TCP |
| `ui/` | 51 | 手牌布局、点击与目标判断、邀请、角色笔触和首领状态 |
| **合计** | **588** | **31 个测试源文件** |

### 出牌与递牌的边界条件

[战斗命令测试](core/battle_commands_test.cc)覆盖费用不足、手牌已满、回合结束和多人目标选择。

| 用例 | 观察结果 |
| --- | --- |
| `Character_IllegalPlayKeepsCardEnergyAndCount` | 打出一张 2 费牌后，第二张费用不足。越界取牌同样失败，剩余 1 点能量、1 张牌，出牌数为 1 |
| `Character_FailedPassPreservesCardAndAllowance` | 接收者手牌满时递牌失败，腾出位置后可重试。打出接到的牌时仍能读到递牌者编号 |
| `Character_TurnFlagsBelongToEachPlayer` | 乙结束回合后甲仍能行动，递牌次数与回合结束标记各自重置 |
| `Commands_SelfCardSharesBlockWithLowestHpTeammate` | 甲用「对印」，乙有 40 点生命、丙有 20 点生命，三人的护盾依次为 5、0、5 |

[自动化工作流](../.github/workflows/tests.yml)在推送和拉取请求时分别配置 Windows 和 Linux，构建测试程序、执行 CTest 并编译独立服务器。图形客户端另按[构建指南](../docs/build.md)验证。模拟工具按下文单独运行，不计入用例数。

## 结构

| 文件 | 内容 |
| ---- | ---- |
| `test_framework.h` | 团队自写的极简测试框架：`TEST`、`EXPECT_EQ`、`EXPECT_TRUE`、`EXPECT_FALSE`、`EXPECT_THROW`。没有用 GoogleTest 等第三方框架 |
| `test_main.cc` | 运行全部测试并汇总 |
| `test_support.h` | 测试专用的角色、敌人、遗物、牌库，以及搭建战斗的小工具 |
| `core/combatant_test.cc` | 战斗单位、牌堆、注册表、牌库 |
| `core/battle_test.cc` | 回合流程、出牌校验、效果结算、遗物、敌人意图、日志、单机控制器 |
| `core/battle_commands_test.cc` | 压纸的结算顺序、非法出牌、递牌失败、各自回合、墨丸目标、点名队友、对印共享护盾、错简之主的循环 |
| `core/simulation_test.cc` | 单人队友牌、首领打断时机和出牌统计的规则校验 |
| `core/assist_test.cc` | 四种递牌援助、同名牌、回合重置、转递和多人受援上限。消息、双端会话和真实 TCP 同步另见 net 下的测试 |
| `core/coop_test.cc` | 双人合作规则（不涉及网络），包括递牌 |
| `core/party_test.cc` | 三到四人的规则（不涉及网络）：给队友的牌和递牌指定给谁、有人中途离开、敌人按人数加码、重名时的称呼 |
| `core/content_test.cc` | 四名角色、专属试牌、基础牌和精修牌、遗物触发时机、`GameContent` 搭建战斗 |
| `core/glyph_test.cc` | 「成字」玩法：笔画、十二个字、字帖的进度和挑字、写成时的结算顺序、搁笔、配套的牌和遗物 |
| `core/expansion_test.cc` | 扩充的规则和内容：晕墨、纸裂、蓄力、消耗、废牌；74 种牌及其中 72 种的精修版；新增的敌人（塞牌、召唤、倒下时的效果、两阶段首领）；蚀师的「蚀发」；九个新遗物 |
| `core/item_test.cc` | 一次性道具「墨丸」：九种的定义和效果、用掉就没有、不花能量、不算出牌、不触发遗物、各种被拒绝的情况、联机时各用各的；难度给战斗带来的调整（敌人生命倍率、开场蓄力） |
| `adventure/adventure_test.cc` | 冒险模式的基本流程（用一张手写的小地图）：地图定义与校验、路线分支、战后选牌、遗物池和挑遗物、休整（回血或精修）和宝箱、生命和牌组跨战斗保留、整章打到结束 |
| `adventure/campaign_test.cc` | 三章冒险：随机地图是否符合楼层安排、墨锭、八个奇遇、墨坊买卖和删牌、稀有牌概率、打完第一章进入第二章、最终首领通关、用简单打法把几十局随机冒险打到结束；种子复盘（同一个种子的整局经过完全相同） |
| `adventure/progress_test.cc` | 冒险里跨战斗的几样东西：墨丸的携带、掉落和墨坊买卖；难度阶梯六级的规则；存档写成文字再读回来、读档后和原来那一局每一步都相同、对不上的存档被拒绝；战绩和难度解锁 |
| `adventure/coop_adventure_test.cc` | 联机冒险的规则（不涉及网络）：各人各的一局和同一张地图、投票（多数、平票听带路人、改票、带路人轮换）、全队的战斗和按人数加码、打赢后各拿各的结果和倒下的人站起来、全队倒下、有人离开和补位置、客机的副本和主机那一局每一步都相同 |
| `adventure/run_describe.h` | 把一局冒险的状态写成一段文字，用来比较两局是不是一模一样 |
| `sim/glyph_sim.cc` | 不是测试：「成字」的数值模拟，见下面一节 |
| `sim/campaign_sim.cc` | 单人冒险、流派和卡牌收益的模拟工具，单独运行 |
| `ui/battle_input_test.cc` | 拦截重复点击、区分队友的回执、重连时清理未发出的操作 |
| `ui/coop_input_test.cc` | 避免错选已替换的手牌，处理目标阵亡、受援资格和队友操作 |
| `ui/hand_layout_test.cc` | 满手牌时的可点击区域、悬停放大与屏幕边界 |
| `ui/room_code_test.cc` | 保留房号前导零、处理聊天消息、不接受版本不符的邀请 |
| `ui/room_connection_test.cc` | 取消连接、重试、迟到的旧结果和不同连接方式的报错 |
| `ui/boss_hint_test.cc` | 个人出牌、全队成字、半血转阶、召唤、重击和重连快照 |
| `ui/role_ink_test.cc` | 四名角色的事件选择、同职业队友、失效事件和重复播放。只测试规则，绘制效果在游戏中检查 |
| `net/net_test_support.h` | 内存通道 `LoopbackChannel`、测试用的战斗工厂和观察者 |
| `net/message_test.cc` | 二进制读写、消息编解码、分帧 |
| `net/session_test.cc` | 房主开的房间：房间流程、战斗同步、断线；三到四人的房间（位置、准备、有人离开后往前挪、战斗中掉线其余的人接着打）（内存通道） |
| `net/room_server_test.cc` | 独立服务器：按先后分配位置、谁都能换对手和返回房间、不能冒充别人；多个房间（房间号、不填时新开一间、「只加入」时房间号对不上被拒绝、各打各的、空了关掉、开满了拒绝）；四个人的房间 |
| `net/adventure_sync_test.cc` | 联机冒险的联网部分（内存通道，服务器和房主两种主机）：开局、中途不能加入、投票大家都看得到、战斗结果写进每个人的副本、自己的操作在主机上照做、一路走到结束副本和主机始终一致、全队倒下后回房间再开一局、在地图上和战斗中有人离开、剩一个人接着走、人走光了房间关掉、会话销毁后手里的副本仍然安全 |
| `net/server_address_test.cc` | 在线联机的服务器地址：写在程序里的默认值、换地址用的小文件怎么读、写得不对时退回默认值 |
| `net/online_session_test.cc` | `OnlineSession`：房主和客机的统一接口、界面接上之前的事件补发、返回房间、客机使用执灯人打断衔月时的快照同步 |
| `net/reply_timer_test.cc` | 区分握手与命令响应，处理重复回执、休眠和断连 |
| `net/resume_test.cc` | 断线后双向续传、重复消息、过期或无效的重连凭据、分帧和长战斗日志 |
| `net/tcp_test.cc` | 真实套接字：在本机 127.0.0.1 上收发消息、打完一场双人战斗、验证合作破印与状态重置 |

## 添加测试

在 `tests/core/`、`tests/adventure/`、`tests/net/` 或 `tests/ui/` 下新建或修改 `*_test.cc`，用 `TEST(名字) { ... }` 写一个测试，重新运行上面的命令即可，不需要手动登记。

## 数值模拟

本版的流派测试覆盖同稀有度替换、预览还原、选牌与跳过、存档兼容和联机同步。[流派构筑](../docs/build-paths.md)列出 240,000 局模拟的复现命令。

r4 的 80,000 局模拟与 74 种卡牌统计见[角色专属牌与遗物](../docs/signature.md)。

上一版四个角色的配对测试和卡牌收益统计见[第四阶段数值测试](../docs/balance-r3.md)。历史记录见[第三阶段](../docs/lantern.md)和[第二阶段](../docs/balance.md)。

`sim/campaign_sim.cc` 按固定策略模拟默认难度的单人冒险。运行 `campaign_sim 900 0` 时，每个角色使用种子 0 到 899 各打一局。输出依次列出每章的失败局数和最终通关局数。比较不同版本时，应同时固定策略、局数和起始种子。

模拟器的完整参数为 `campaign_sim 局数 起始种子 步长 模式 输出前缀`。模式默认是 `normal`，按正式地图运行。`path1` 和 `path2` 从首次胜利开始选中角色的第一或第二条路线，其他策略保持不变。`paired` 会从第二章首领前的相同存档重打一条路线。主统计和卡牌表只计原路线。`sample` 轮流选择不同位置的奖励牌，单独观察较少使用的牌。后两种模式需提供输出前缀。

提供前缀后生成 `-runs.csv`（每局的结果和首领数据）与 `-cards.csv`（每张牌的使用场数、效果合计）。`simulation_test.cc` 核对单人队友牌、打断时机、灯花顺序和出牌统计。

`sim/glyph_sim.cc` 用固定的种子和一种简单打法（手里有字帖该写的那一笔就先出它，否则出最左边一张能出的牌），拿初始牌组打第一章的三种普通战斗，统计每场写成几个字、每个字的写成率、搁笔换字的次数。单人两名角色和双人各一组。种子固定，同一份代码每次输出完全一样，所以调数值时可以直接对比改前改后。

```bash
cmake --build build-tests --config Debug --target glyph_sim
build-tests/glyph_sim          # Windows 上是 build-tests\Debug\glyph_sim.exe
build-tests/glyph_sim 1000     # 每组打 1000 场，默认 300
```

它不判断对错，不会被 `ctest` 运行。

## 6.2 联机与操作回归

本版新增 9 个测试。网络增加 4 个，分别检查准备人数、待确认队列、补发计时和重复消息回执。界面逻辑增加 5 个，覆盖中文短房号、队友状态、递牌提醒、援助通知和操作确认。原有测试也补充了协议号提示与重连过期检查。

在 6.2 的 Windows Win32 构建目录分别运行 Release 与 Debug 测试。独立服务端另有本机回环自检，在 `DeckbuilderServer.exe` 所在目录运行 `.\DeckbuilderServer.exe --check`，程序会创建临时端口，检查两名玩家建房、加入、准备、开战，然后退出。该检查不访问内置公网服务器。

本轮未执行大规模压力测试。游戏主菜单启动、自动化测试和服务端回环自检分别记录。跨电脑联机、系统剪贴板、真实战斗点击和动画仍需实机验证。

## 关于联机测试

[本机 TCP 测试](net/tcp_test.cc)通过 `127.0.0.1` 建立真实套接字连接，系统为测试分配临时端口。内存通道和本机连接可以验证协议与战斗同步，无法检测两台电脑之间的网络隔离、路由和系统防火墙设置。

### 双机局域网验收

以下是实机检查步骤，不计入自动化测试结果。

1. 两台电脑接入允许设备互访的同一局域网，完整解压同一版本的试玩包。A 选择「局域网联机」并创建房间。
2. B 输入 A 界面显示的完整 IPv4 地址，房间号留空。加入后核对两边的玩家列表，分别选择不同角色并准备。
3. 选择纸魅。双方各出一张牌，核对本人的手牌和能量、共同敌人的生命与字帖进度。两人依次结束回合，观察敌方行动。
4. 打完这场战斗，核对结算并返回房间。记录使用的版本、设备及失败步骤，便于复测。

### 手动检查界面

在客户端检查真实鼠标、数字键、Esc 和系统剪贴板粘贴邀请。战斗中连续点击同一张牌，核对能量只扣一次。测试里的界面用例只检查输入判断、布局和事件选择，不覆盖真实渲染和系统输入。

[中文文字绘制回归测试](label-atlas.md)需要运行带图形界面的客户端，单独检查同一文字控件连续更新时的稳定性。
