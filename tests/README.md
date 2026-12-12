# tests

`Classes/core/`（战斗规则）、`Classes/adventure/`（冒险流程）和 `Classes/net/`（联机模块）的单元测试。不需要 Cocos2d-x 引擎，也不需要第二台电脑：联机测试用内存通道和本机 127.0.0.1 完成。

## 运行

在仓库根目录执行：

```bash
cmake -S tests -B build-tests
cmake --build build-tests --config Debug
ctest --test-dir build-tests -C Debug --output-on-failure
```

也可以直接运行生成的 `core_tests` 可执行文件，它会逐条列出每个测试的结果，全部通过时返回 0。目前一共 458 个测试。

GitHub 上每次推送和每个 PR 会自动在 Windows（MSVC，Win32）和 Linux（GCC）上各跑一遍，配置在 `.github/workflows/tests.yml`。

> CMake 4.x 不需要加 `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`，那个参数只是引擎自带的旧脚本需要。

## 结构

| 文件 | 内容 |
| ---- | ---- |
| `test_framework.h` | 团队自写的极简测试框架：`TEST`、`EXPECT_EQ`、`EXPECT_TRUE`、`EXPECT_FALSE`、`EXPECT_THROW`。没有用 GoogleTest 等第三方框架 |
| `test_main.cc` | 运行全部测试并汇总 |
| `test_support.h` | 测试专用的角色、敌人、遗物、牌库，以及搭建战斗的小工具 |
| `core/combatant_test.cc` | 战斗单位、牌堆、注册表、牌库 |
| `core/battle_test.cc` | 回合流程、出牌校验、效果结算、遗物、敌人意图、日志、单机控制器 |
| `core/coop_test.cc` | 双人合作规则（不涉及网络），包括递牌 |
| `core/party_test.cc` | 三到四人的规则（不涉及网络）：给队友的牌和递牌指定给谁、有人中途离开、敌人按人数加码、重名时的称呼 |
| `core/content_test.cc` | 正式内容的基础部分：两名角色、最早的 20 种牌、前九个遗物、三种敌人、`GameContent` 搭建战斗 |
| `core/glyph_test.cc` | 「成字」玩法：笔画、十二个字、字帖的进度和挑字、写成时的结算顺序、搁笔、配套的牌和遗物 |
| `core/expansion_test.cc` | 扩充的规则和内容：晕墨、纸裂、蓄力、消耗、废牌；49 种牌和精修版；新增的敌人（塞牌、召唤、倒下时的效果、两阶段首领）；蚀师的「蚀发」；九个新遗物 |
| `core/item_test.cc` | 一次性道具「墨丸」：九种的定义和效果、用掉就没有、不花能量、不算出牌、不触发遗物、各种被拒绝的情况、联机时各用各的；难度给战斗带来的调整（敌人生命倍率、开场蓄力） |
| `adventure/adventure_test.cc` | 冒险模式的基本流程（用一张手写的小地图）：地图定义与校验、路线分支、战后选牌、遗物池和挑遗物、休整（回血或精修）和宝箱、生命和牌组跨战斗保留、整章打到结束 |
| `adventure/campaign_test.cc` | 两章冒险：随机地图是否符合楼层安排、墨锭、八个奇遇、墨坊买卖和删牌、稀有牌概率、打完第一章进入第二章、最终首领通关、用简单打法把几十局随机冒险打到结束；种子复盘（同一个种子的整局经过完全相同） |
| `adventure/progress_test.cc` | 冒险里跨战斗的几样东西：墨丸的携带、掉落和墨坊买卖；难度阶梯六级的规则；存档写成文字再读回来、读档后和原来那一局每一步都相同、对不上的存档被拒绝；战绩和难度解锁 |
| `adventure/coop_adventure_test.cc` | 联机冒险的规则（不涉及网络）：各人各的一局和同一张地图、投票（多数、平票听带路人、改票、带路人轮换）、全队的战斗和按人数加码、打赢后各拿各的结果和倒下的人站起来、全队倒下、有人离开和补位置、客机的副本和主机那一局每一步都相同 |
| `adventure/run_describe.h` | 把一局冒险的状态写成一段文字，用来比较两局是不是一模一样 |
| `sim/glyph_sim.cc` | 不是测试：「成字」的数值模拟，见下面一节 |
| `net/net_test_support.h` | 内存通道 `LoopbackChannel`、测试用的战斗工厂和观察者 |
| `net/message_test.cc` | 二进制读写、消息编解码、分帧 |
| `net/session_test.cc` | 房主开的房间：房间流程、战斗同步、断线；三到四人的房间（位置、准备、有人离开后往前挪、战斗中掉线其余的人接着打）（内存通道） |
| `net/room_server_test.cc` | 独立服务器：按先后分配位置、谁都能换对手和返回房间、不能冒充别人；多个房间（房间号、不填时新开一间、「只加入」时房间号对不上被拒绝、各打各的、空了关掉、开满了拒绝）；四个人的房间 |
| `net/adventure_sync_test.cc` | 联机冒险的联网部分（内存通道，服务器和房主两种主机）：开局、中途不能加入、投票大家都看得到、战斗结果写进每个人的副本、自己的操作在主机上照做、一路走到结束副本和主机始终一致、全队倒下后回房间再开一局、在地图上和战斗中有人离开、剩一个人接着走、人走光了房间关掉、会话销毁后手里的副本仍然安全 |
| `net/server_address_test.cc` | 在线联机的服务器地址：写在程序里的默认值、换地址用的小文件怎么读、写得不对时退回默认值 |
| `net/online_session_test.cc` | `OnlineSession`：房主和客机的统一接口、界面接上之前的事件补发、返回房间 |
| `net/tcp_test.cc` | 真实套接字：在本机 127.0.0.1 上收发消息、打完一场双人战斗 |

## 添加测试

在 `tests/core/`、`tests/adventure/` 或 `tests/net/` 下新建或修改 `*_test.cc`，用 `TEST(名字) { ... }` 写一个测试，重新运行上面的命令即可，不需要手动登记。

## 数值模拟

`sim/glyph_sim.cc` 用固定的种子和一种简单打法（手里有字帖该写的那一笔就先出它，否则出最左边一张能出的牌），拿初始牌组打第一章的三种普通战斗，统计每场写成几个字、每个字的写成率、搁笔换字的次数。单人两名角色和双人各一组。种子固定，同一份代码每次输出完全一样，所以调数值时可以直接对比改前改后。

```bash
cmake --build build-tests --config Debug --target glyph_sim
build-tests/glyph_sim          # Windows 上是 build-tests\Debug\glyph_sim.exe
build-tests/glyph_sim 1000     # 每组打 1000 场，默认 300
```

它不判断对错，不会被 `ctest` 运行。

## 关于联机测试

`net/tcp_test.cc` 会在本机临时监听一个系统分配的空闲端口，测试结束即释放，不会占用游戏的 47000 端口。第一次运行时 Windows 防火墙可能弹出提示，允许或取消都不影响测试（连接只在本机内部）。
