# 《墨渊》战斗核心 OOP 导读

## 从一张「压纸」说起

在[第一个命令测试](../tests/core/battle_commands_test.cc#L16)里，玩家只有一张普通「压纸」，对手是 30 点生命、没有护盾的木桩。测试没有启用字帖和遗物，所以能单独观察卡牌效果。

| 时刻 | 玩家能量 | 玩家护盾 | 木桩生命 | 牌的位置 |
| --- | ---: | ---: | ---: | --- |
| 出牌前 | 3 | 0 | 30 | 手中 |
| 取牌并付费 | 2 | 0 | 30 | 结算中 |
| 第一个效果生效 | 2 | 0 | 26 | 结算中 |
| 第二个效果生效 | 2 | 4 | 26 | 结算中 |
| 结算完毕 | 2 | 4 | 26 | 弃牌堆 |

**为什么牌要先离开手牌，最后才进弃牌堆？** 有些牌会让玩家立即抽牌。如果这时抽牌堆空了，弃牌堆就要重新洗入抽牌堆。让正在结算的牌暂时离开两个牌堆，可以避免它把自己抽回来。

## 顺着源码走一遍

1. [战斗接收命令](../Classes/core/battle/battle_commands.cc#L6)。`Battle::Execute` 先调用 `Validate`。越过回合限制、费用不足或目标无效都会直接返回拒绝原因，不改手牌和能量。
2. [角色处理自己的资源](../Classes/core/character/player_character.cc#L52)。`CheckPlay` 只检查，`TakeCardForPlay` 才取牌、扣费并增加出牌次数。计数在执行效果之前更新，所以「连笔」计算此前打过的牌数时要减去自己。
3. [战斗选定目标](../Classes/core/battle/battle_commands.cc#L138)。单体攻击选一个活着的敌人。队友牌可以点名，不点名就选生命最低的存活队友，无队友时作用于自己。全体攻击由效果遍历敌人。
4. [卡牌调用效果](../Classes/core/card/card.cc#L51)。[「压纸」的定义](../Classes/core/card/card_definitions.cc#L118)里，先放 `DamageEffect(4)`，再放 `BlockEffect(4)`。`Card::Play` 按顺序遍历这两个对象，调用同一个虚函数 `Apply`。
5. [实际结算伤害](../Classes/core/battle/battle.cc#L445)。`Battle` 处理晕墨、纸裂并写日志。[战斗单位](../Classes/core/character/combatant.cc#L18)自己执行先扣盾再扣血的规则。随后 [BlockEffect](../Classes/core/effect/effects.cc#L91) 给出牌者加盾。
6. [处理后续动作](../Classes/core/battle/battle_commands.cc#L177)。普通牌进入弃牌堆，带「消耗」的牌进入消耗堆。如果可以写字，就推进字帖，再处理角色的出牌能力、出牌遗物和胜负。最后由 [Snapshot](../Classes/core/battle/battle_snapshot.cc#L101) 生成界面读取的数据。

## 用三个问题讲清类之间的关系

**为什么角色继承战斗单位，却把牌堆作为成员？** 角色和敌人都是战斗单位，共用生命、护盾和状态规则，所以都继承 `Combatant`。一个角色拥有一个牌堆，`PlayerCharacter` 直接保存 `Deck deck_`，两者是组合关系。牌堆只引用牌库里的卡牌定义，两张同名牌可以共用一份定义。

**多态在哪一行发生？** [Card::Play](../Classes/core/card/card.cc#L54) 的 `effect->Apply(...)` 就是一个例子。指针指向的对象类型决定运行哪个版本的函数。再看[全队成字](../Classes/core/battle/battle.cc#L225)，战斗统一调用 `OnTeamGlyph`，普通单位默认什么也不做，[刻印师](../Classes/core/character/characters.cc#L93)获得 4 点护盾并在偶数次成字时抽牌，[错简之主](../Classes/core/enemy/enemies.h#L235)记录本轮已经破印。战斗流程无需比较角色名称。

**哪些类是抽象类？** 判断一个类是否抽象，要看它有没有尚未实现的纯虚函数，包括从父类继承的。`Combatant` 和 `Relic` 都能创建对象。例如[遗物的八个触发函数](../Classes/core/relic/relic.h#L40)都有默认实现，子类只需重写自己关心的部分。`PlayerCharacter`、`Enemy`、`Effect` 各有纯虚函数，具体子类要补齐这些行为才能实例化。例如首领重写 `ChooseIntent` 选择下一招，出手次数由 `Enemy::Act` 统一更新。

## 老师追问时可以现场验证

- **墨丸为什么不会触发出牌遗物？** 对照 [PlayCard 和 UseItem](../Classes/core/battle/battle_commands.cc#L177)。二者共用选目标和效果执行逻辑，只有出牌才通过角色扣费、计数并触发出牌遗物。运笔丸写字来自它自身的效果。
- **为什么保留智能指针？** `Card` 持有不同子类的效果对象，`unique_ptr<Effect>` 表示对象由卡牌独占并自动释放。`Effect` 的析构函数是虚函数，能正确析构具体子类。普通成员如 `Deck` 直接随角色构造和销毁。
- **新加一张攻击后抽牌的牌要改哪里？** 参考[「回锋」](../Classes/core/card/card_definitions.cc#L121)，组合已有的伤害效果和抽牌效果，再把牌加入奖励池。出现新的结算规则时才需要实现新的 `Effect` 子类。
- **怎么证明拒绝命令不会吞牌？** 在[费用测试](../tests/core/battle_commands_test.cc#L37)里连续尝试打两张 2 费牌。第二次能量不足，玩家还剩 1 能量、1 张手牌，本回合只记 1 次出牌。

## 文件索引

`battle_commands.cc`、`battle.cc`、`battle_snapshot.cc` 实现的是[同一个 Battle 类](../Classes/core/battle/battle.h)，分别负责玩家命令、战斗流程和状态读取。分文件只是方便查找。卡牌通过 `BattleContext` 请求结算，不能直接调用结束回合等命令。

创建角色、敌人和遗物时，只有[内容表](../Classes/core/content/game_content.cc#L18)需要知道具体子类。它把每种类型登记到 `Registry<T>`，读取存档时按编号创建独立对象。卡牌、字和墨丸的效果列表用普通函数 `Effects` 构造。

更多细节见[战斗类图与时序图](diagrams/README.md)和[测试运行方法](../tests/README.md)。

## 用执灯人和衔月鲤演示继承与多态

**同样打三张牌，为什么只有执灯人回能？** [出牌流程](../Classes/core/battle/battle_commands.cc#L197)对存活的出牌人统一调用 `player.OnCardPlayed(*this)`。基类默认不做事。[执灯人](../Classes/core/character/characters.cc#L126)重写这个函数，先判断当前回合是否点灯，再检查玩家本回合已经打出的牌数是否恰好为 3。命中时回复 1 点能量。第 4 张不会再次触发。出牌计数和回合重置都由原有角色基类处理。

**首领怎么判断被打断？** [衔月鲤](../Classes/core/enemy/enemies.cc#L321)继承 `Enemy`。它用 `ChooseIntent` 预告下一招，在[执行衔月](../Classes/core/enemy/enemies.cc#L333)时逐个查看存活玩家。只要有一人打满 4 张就直接返回，否则获得护盾和蓄力。这样，任何角色都能打断它。战斗类不用知道谁是执灯人，也无需为这个首领单写一条出牌流程。

演示时可以先让两人各打两张牌，下一局让一人打四张。两次总数相同，结果不同，正好说明每个角色对象都有自己的出牌计数。第 1、5、9…回合可以续灯。首领在第 1、4、7…回合蓄势，两种时机分别由角色和首领管理。上一版的首领对比见[第四阶段数值测试](balance-r3.md)，当前角色数据见[第五阶段模拟](signature.md)。

## 答辩演示 · 为什么只有第一次施毒能加两层

在单人练习战选择蚀师，打开「专属试牌」并选择双敌。先打「百毒」，无其他加成时，第一个敌人中毒 7 层，第二个敌人中毒 5 层。再对第二个敌人打「青露」，它增加 2 层。两次行动都能看见遗物的触发条件。

1. **封装**　[青瓷毒盏](../Classes/core/relic/relics.cc#L383)把本场是否已经生效保存在自己的 `used_` 成员里。下一场战斗会创建新的遗物对象，初始值又是 `false`。
2. **继承和多态**　[Relic](../Classes/core/relic/relic.h#L59)为施毒提供默认加成 0。青瓷毒盏重写 `BonusPoison`，第一次返回 2，以后返回 0。战斗代码遍历施毒者的遗物，对每个对象调用相同的函数，无需按遗物名称逐个判断。
3. **组合**　「百毒」把全体施毒和全体晕墨组合起来。群体施毒按目标依次结算，第一个目标已经用掉青瓷毒盏的加成。队友的遗物是独立对象，互不占用次数。

[专属牌与遗物测试](../tests/core/content_test.cc#L892)还逐张验证了四个角色的 24 张新牌和 24 个精修版。组队成字的测试见 [glyph_test.cc](../tests/core/glyph_test.cc)。

## 答辩演示 · 为什么来回切换刷不出新牌

用执灯人进入默认难度、种子 2078 的冒险。打赢首战后，先点「长明连打」，再点「自由选牌」，最后回到「长明连打」。前两张牌一直保留，第三张两次都换成「万家灯火」。

- [BuildPath::Offer](../Classes/adventure/build_path.cc) 只根据传入的原奖励、卡牌稀有度和固定数值计算候选，不修改牌组。八条路线共用一个类，区别保存在成员数据中。
- [AdventureRun::SelectBuildPath](../Classes/adventure/adventure_run.cc) 负责判断当前能不能切换，保存选择，并按本局种子和所在节点生成固定数值。选择流程与卡牌分类分开处理。
- [RewardScene](../Classes/scenes/reward_scene.cc) 负责界面。玩家点选某张牌后，才会调用 `ChooseReward` 把牌加入牌组。[八条路线与测试结果](build-paths.md)列出了复现步骤。
