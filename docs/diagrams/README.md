# 类图和时序图

这些图用 Mermaid 写在 Markdown 里，GitHub 网页上直接显示成图；在本地可以用支持 Mermaid 的编辑器（例如 VS Code 装 Markdown Preview Mermaid Support 插件）查看。图里只画主要的类和主要的调用，完整的职责说明见 [`../design.md`](../design.md) 第 2 节，规则见第 3 节。

目录：

1. [战斗核心的类图](#1-战斗核心的类图)
2. [冒险模块的类图](#2-冒险模块的类图)
3. [联机模块的类图](#3-联机模块的类图)
4. [时序图：单机出一张牌（含成字）](#4-时序图单机出一张牌含成字)
5. [时序图：联机时客机出一张牌](#5-时序图联机时客机出一张牌)
6. [时序图：连服务器、进房间、准备、开战](#6-时序图连服务器进房间准备开战)
7. [时序图：冒险里打一场战斗](#7-时序图冒险里打一场战斗)
8. [状态图：一局冒险的阶段](#8-状态图一局冒险的阶段)

## 1. 战斗核心的类图

`Classes/core/`。界面和网络只能通过 `BattleController` 提交命令；牌、字、遗物、敌人只能通过 `BattleContext` 这个窄接口改战斗状态。

```mermaid
classDiagram
  direction LR

  class Combatant {
    +OnTeamGlyph(ctx, count)
    #BlockRetainedAtTurnStart() int
    +hp() int
    +block() int
    +TakeDamage(amount)
    +GainBlock(amount)
    +GetStatus(type) int
  }
  class PlayerCharacter {
    <<abstract>>
    +StarterDeckIds()
    +RewardPoolIds()
    +CheckPlay(card) RejectReason
    +TakeCardForPlay(index) Card
    +OnCardPlayed(ctx)
    +BonusAttackDamage(target) int
  }
  class Enemy {
    <<abstract>>
    #ChooseIntent(ctx) Intent
    #PerformSpecial(ctx)
    +OnDeath(ctx)
  }
  Combatant <|-- PlayerCharacter
  Combatant <|-- Enemy
  PlayerCharacter <|-- Inkguard
  PlayerCharacter <|-- Blightscribe
  PlayerCharacter <|-- SealCarver
  PlayerCharacter <|-- LanternKeeper
  LanternKeeper : +OnCardPlayed(ctx)
  SealCarver : +OnTeamGlyph(ctx, count)
  Enemy <|-- PaperWraith
  Enemy <|-- MothMatron
  Enemy <|-- AbyssShade
  Enemy <|-- MoonCarp
  MoonCarp : #ChooseIntent(ctx)
  MoonCarp : #PerformSpecial(ctx)
  Enemy <|-- SlipMaster
  SlipMaster : +OnTeamGlyph(ctx, count)
  note for Enemy "一共 15 个子类，图里只画 5 个"

  class Effect {
    <<interface>>
    +Apply(ctx, source, target)
    +Describe() string
  }
  Effect <|-- DamageEffect
  Effect <|-- BlockEffect
  Effect <|-- PoisonEffect
  Effect <|-- WriteStrokeEffect
  note for Effect "一共 30 个子类，图里只画 4 个"

  class Card {
    +cost() int
    +stroke() Stroke
    +Play(ctx, source, target)
  }
  class Deck {
    +Draw(count, rng)
    +CardsInPlay()
  }
  class CardLibrary {
    +Get(id) Card
  }
  Card "1" *-- "0..*" Effect
  CardLibrary "1" *-- "*" Card
  Deck "1" o-- "*" Card : 只引用牌库里的定义
  PlayerCharacter "1" *-- "1" Deck

  class Relic {
    +OnBattleStart(ctx, owner)
    +OnTurnStart(ctx, owner)
    +OnCardPlayed(ctx, owner, card, enemy)
    +OnTurnEnd(ctx, owner)
    +OnEnemyDied(ctx, owner, enemy)
    +OnVictory(ctx, owner)
    +OnGlyphCompleted(ctx, owner)
  }
  Relic <|-- OldBookmark
  Relic <|-- BrokenBrush
  Relic <|-- RubbingCopy
  note for Relic "一共 32 个子类，图里只画 3 个"
  PlayerCharacter "1" *-- "*" Relic

  class Glyph {
    +strokes() vector~Stroke~
    +Complete(ctx, writer)
  }
  class Copybook {
    +Begin(available)
    +Write(stroke) WriteResult
    +OnTurnStart(available) bool
  }
  Glyph "1" *-- "1..*" Effect
  Copybook "1" o-- "*" Glyph

  class BattleContext {
    <<interface>>
    +DealDamage(source, target, amount)
    +GainBlock(target, amount)
    +AddStatus(target, type, stacks)
    +DrawCards(player, count)
    +SummonEnemy(id)
    +WriteNextStroke(writer)
  }
  class BattleContent {
    <<interface>>
    +CardById(id) Card
    +CreateEnemy(id) Enemy
  }
  class Battle {
    +Validate(command) RejectReason
    +Execute(command) CommandResult
    +Snapshot() BattleSnapshot
    +log() BattleLog
  }
  BattleContext <|.. Battle : 私有继承
  Battle "1" *-- "1..4" PlayerCharacter
  Battle "1" *-- "1..*" Enemy
  Battle "1" *-- "1" BattleLog
  Battle "1" *-- "0..1" Copybook
  Battle ..> BattleContent : 按 id 要废牌和召唤物
  Effect ..> BattleContext
  Relic ..> BattleContext
  Enemy ..> BattleContext

  class GameContent {
    +CreateBattle(players, enemy_ids, seed)
    +CreatePlayer(setup)
    +CreateEnemy(id)
    +CreateRelic(id)
  }
  BattleContent <|.. GameContent
  GameContent "1" *-- "1" CardLibrary
  GameContent ..> Battle : 创建

  class BattleController {
    <<abstract>>
    +Submit(command)
    +snapshot() BattleSnapshot
    +local_player() PlayerIndex
    +set_observer(observer)
  }
  class BattleObserver {
    <<interface>>
    +OnBattleEvent(event)
    +OnSnapshot(snapshot)
    +OnCommandRejected(reason)
  }
  BattleController <|-- LocalBattleController
  BattleController <|-- HostBattleController
  BattleController <|-- ClientBattleController
  LocalBattleController "1" *-- "1" Battle
  HostBattleController ..> Room : 转交命令
  Room "1" *-- "0..1" Battle
  BattleController ..> BattleObserver : 通知
  BattleObserver <|.. BattleScene
```

## 2. 冒险模块的类图

`Classes/adventure/`。`AdventureRun` 是一局冒险的状态机；节点和奇遇的结果都是多态的小对象。

```mermaid
classDiagram
  direction LR

  class MapNode {
    <<abstract>>
    +Interaction() NodeInteraction
    +EnemyIds()
    +Complete(state)
    +RelicChoiceCount() int
    +Describe(content) string
  }
  MapNode <|-- BattleNode
  MapNode <|-- RestNode
  MapNode <|-- TreasureNode
  MapNode <|-- EventNode
  MapNode <|-- ShopNode

  class AdventureMap {
    +Get(id) MapNode
    +start_id()
    +relic_pool_ids()
  }
  AdventureMap "1" *-- "1..*" MapNode

  class RunState {
    +hp() int
    +gold() int
    +deck_ids()
    +relic_ids()
  }

  class EventContext {
    <<interface>>
    +GainGold(amount)
    +LoseHp(amount)
    +AddRandomCard(rarity)
    +GainRandomRelic()
  }
  class EventOutcome {
    <<abstract>>
    +Apply(ctx)
    +Describe() string
  }
  EventOutcome <|-- GainGoldOutcome
  EventOutcome <|-- LoseHpOutcome
  EventOutcome <|-- RandomRelicOutcome
  note for EventOutcome "一共 11 个子类，图里只画 3 个"
  class EventOption
  class AdventureEvent
  AdventureEvent "1" *-- "2..3" EventOption
  EventOption "1" *-- "*" EventOutcome
  EventOutcome ..> EventContext

  class AdventureRun {
    +seed() uint32
    +phase() RunPhase
    +EnterNode(id) bool
    +CreateBattle() Battle
    +CompleteBattle(snapshot) bool
    +ChooseReward(index) bool
    +ChooseRelic(index) bool
    +RestHeal() bool
    +RestUpgrade(deck_index) bool
    +ChooseEventOption(index) bool
    +BuyCard(index) bool
    +LeaveShop() bool
  }
  EventContext <|.. AdventureRun : 私有继承
  AdventureRun "1" *-- "1" RunState
  AdventureRun "1" *-- "1..*" AdventureMap : 每章一张
  AdventureRun ..> AdventureEvent : 当前的奇遇
  AdventureRun ..> GameContent : 搭建战斗

  class GenerateCampaign {
    <<function>>
    +GenerateCampaign(seed) 三章地图
  }
  GenerateCampaign ..> AdventureMap : 创建
```

## 3. 联机模块的类图

`Classes/net/`，自下而上分层，每层只依赖下面的层。房主的游戏和独立服务器里的房间是同一个类 `Room`：前者是一个门口（`Greeter`）加一个房间，后者是一个门口加很多个房间。

```mermaid
classDiagram
  direction TB

  class OnlineSession {
    +CreateHost(listener, factory)$
    +CreateGuest(channel, room_code)$
    +Update()
    +SelectCharacter(id)
    +SetReady(ready)
    +battle_controller() BattleController
    +AttachBattleView(view)
  }
  class HostSession {
    +Update()
    +ReturnToLobby()
    +lobby() LobbyState
  }
  class ClientSession {
    +Update()
    +lobby() LobbyState
    +seat() int
    +room_code() string
    +refusal() string
  }
  class RoomServer {
    +Update()
    +room_count() size_t
    +player_count() int
    +FindRoom(code) Room
  }
  class Greeter {
    +Poll() vector~Arrival~
  }
  note for Greeter "接受连接并握手：第一条消息必须是版本相同的 kHello"
  class Room {
    +Join(channel) bool
    +Update()
    +Submit(command)
    +ReturnToLobby()
    +lobby() LobbyState
    +in_battle() bool
    +snapshot() BattleSnapshot
  }
  note for Room "权威主机：最多 4 个位置，规则只在这里运行"
  OnlineSession "1" *-- "0..1" HostSession
  OnlineSession "1" *-- "0..1" ClientSession

  class BattleController {
    <<interface>>
  }
  class HostBattleController {
    +Submit(command)
    +snapshot() BattleSnapshot
  }
  class ClientBattleController {
    +Submit(command)
    +HandleMessage(message)
  }
  BattleController <|-- HostBattleController
  BattleController <|-- ClientBattleController
  HostSession "1" *-- "0..1" HostBattleController
  ClientSession "1" *-- "0..1" ClientBattleController
  HostBattleController ..> Room : 转给本机的房间

  class MessageChannel {
    <<interface>>
    +Send(message)
    +Receive() vector~Message~
    +is_open() bool
  }
  class ChannelListener {
    <<interface>>
    +Accept() MessageChannel
  }
  MessageChannel <|-- TcpChannel
  MessageChannel <|-- ResumeChannel
  ResumeChannel ..> MessageChannel : 断线后更换底层连接
  ChannelListener <|-- TcpListener
  HostSession "1" *-- "1" Greeter
  HostSession "1" *-- "1" Room : 房主是 0 号位
  RoomServer "1" *-- "1" Greeter
  RoomServer "1" *-- "0..64" Room : 按房间号
  Greeter "1" *-- "1" ChannelListener
  Room "1" *-- "0..4" MessageChannel : 连进来的玩家
  Room "1" *-- "0..1" Battle : 只有房间运行规则
  ClientSession "1" *-- "1" MessageChannel : 主机

  class Socket {
    +Listen(port)$
    +Connect(host, port)$
    +Send(bytes)
    +Receive(buffer)
    +Close()
  }
  note for Socket "析构时自动关闭句柄，只能移动不能拷贝"
  class FrameAssembler {
    +Append(bytes)
    +Next(payload) bool
  }
  TcpChannel "1" *-- "1" Socket
  TcpChannel "1" *-- "1" FrameAssembler
  TcpListener "1" *-- "1" Socket

  class Message {
    +type MessageType
    +EncodeMessage(message)$
    +DecodeMessage(bytes)$
  }
  MessageChannel ..> Message
```

测试里用内存通道 `LoopbackChannel`（`tests/net/net_test_support.h`）代替 `TcpChannel`，所以房间流程和同步规则不需要真的联网就能测。

## 4. 时序图：单机出一张牌（含成字）

字帖上的「人」已经写完「撇」。玩家已有护盾，打出「以守为攻」，用「捺」完成这个字。示例假设伤害结算后仍有敌人存活。

```mermaid
sequenceDiagram
  actor 玩家
  participant 界面 as BattleScene
  participant 控制器 as LocalBattleController
  participant B as Battle
  participant 角色 as PlayerCharacter
  participant 牌 as Card / Effect
  participant 单位 as Combatant
  participant 字帖 as Copybook
  participant 字 as Glyph
  participant 遗物 as Relic

  玩家->>界面: 点手牌，再点敌人
  界面->>控制器: Submit(PlayCard)
  控制器->>B: Execute(command)
  B->>B: Validate：回合、手牌、能量、目标
  alt 不合法
    B-->>控制器: RejectReason
    控制器-->>界面: OnCommandRejected(原因)
    界面-->>玩家: 顶部红色提示，状态不变
  else 合法
    B->>角色: TakeCardForPlay（取牌、扣能量、计数）
    B->>B: SelectTarget（选取敌人）
    B->>牌: Card::Play
    牌->>B: BattleContext::DealDamage（按护盾值计算伤害）
    B->>单位: TakeDamage（先扣盾，再扣血）
    B->>B: 牌进弃牌堆
    B->>字帖: Write(捺)
    字帖-->>B: kCompleted（写完了最后一笔）
    B->>字帖: TurnPage（翻到下一个字）
    B->>字: Complete
    字->>B: BattleContext::DrawCards（每名玩家抽 1 张）
    B->>单位: OnTeamGlyph（先存活敌人，再存活角色）
    B->>遗物: OnGlyphCompleted（拓本、朱笔）
    B->>角色: OnCardPlayed（存活出牌者的角色能力）
    B->>遗物: OnCardPlayed（按获得顺序）
    B->>B: 检查战斗是否结束
    B-->>控制器: kNone
    控制器-->>界面: 逐条 OnBattleEvent，最后 OnSnapshot
    界面-->>玩家: 日志、数字、字帖一起刷新
  end
```

## 5. 时序图：联机时客机出一张牌

规则只在主机上的那个房间（`Room`）里运行；客机只发命令、收结果。图里画的是房主模式；连独立服务器时把 `HostSession` 换成 `RoomServer`、去掉房主界面就是了。

```mermaid
sequenceDiagram
  actor 客机玩家
  participant 客机界面 as BattleScene（客机）
  participant CC as ClientBattleController
  participant 网络 as TcpChannel
  participant HS as HostSession
  participant R as Room
  participant B as Battle
  participant 房主界面 as BattleScene（房主）

  客机玩家->>客机界面: 点手牌
  客机界面->>CC: Submit(PlayCard)
  CC->>网络: kCommand
  网络->>HS: Update()
  HS->>R: Update() 收到这个位置发来的消息
  R->>R: 玩家编号改写为位置号（不信对方填的）
  R->>B: Execute(command)
  alt 不合法
    R->>网络: kCommandRejected（只回给发命令的人）
    网络->>CC: 拒绝原因
    CC-->>客机界面: OnCommandRejected
  else 合法
    B-->>R: 新事件 + 快照
    R->>网络: kStateUpdate（事件 + 整份快照，发给房间里每个人）
    R-->>房主界面: OnBattleEvent / OnSnapshot
    网络->>CC: HandleMessage
    CC-->>客机界面: OnBattleEvent / OnSnapshot
  end
```

递牌走的是同一条路，只是命令类型是 `kPassCard`：房间校验通过后，牌从一名玩家的手牌移到另一名玩家的手牌，每个人收到的下一份快照里各自的手牌已经变了。三四个人时命令里带着给哪一名队友。

## 6. 时序图：连服务器、进房间、准备、开战

两个朋友约好房间号 1234，先后连上独立服务器。房主模式少了房间号这一步：连上房主就进他那一间。

```mermaid
sequenceDiagram
  actor 甲
  actor 乙
  participant A as ClientSession（甲）
  participant Bc as ClientSession（乙）
  participant S as RoomServer
  participant G as Greeter
  participant R as Room 1234

  甲->>A: 输入服务器地址和房间号 1234，加入
  A->>S: kHello（协议版本，房间号 1234）
  S->>G: Poll()
  alt 版本不一致
    G--xA: kRefused（原因），断开
  else 版本一致
    G-->>S: 一条握手通过的连接 + 房间号
    S->>R: 还没有 1234：新开一间，Join
    R->>A: kWelcome（1 号位，房间号 1234）
    R->>A: kLobbyState（四个位置的状态）
  end
  乙->>Bc: 输入同一个地址和房间号
  Bc->>S: kHello（协议版本，房间号 1234）
  S->>R: 已经有 1234：Join
  alt 房间满了，或者正在战斗
    R--xBc: kRefused（原因），断开
  else 有空位
    R->>Bc: kWelcome（2 号位，房间号 1234）
    R->>A: kLobbyState
    R->>Bc: kLobbyState
  end
  甲->>A: 选角色、准备
  A->>R: kSelectCharacter、kSetReady
  乙->>Bc: 选角色、准备
  Bc->>R: kSelectCharacter、kSetReady
  R->>R: 至少两人、在场的人都准备好：用 BattleFactory 创建 Battle
  R->>A: kBattleStart（开场事件 + 首个快照）
  R->>Bc: kBattleStart
  Note over A,R: 战斗中：kCommand / kStateUpdate，见上一张图
  乙->>Bc: 战斗结束后点「返回房间」
  Bc->>R: kReturnToLobby
  R->>A: kLobbyState（准备状态清空）
  R->>Bc: kLobbyState
  Note over S,R: 两个人都离开后，RoomServer 关掉 1234 这一间
```

## 7. 时序图：冒险里打一场战斗

战斗界面不认识冒险：它只在结束时调用创建者给的回调。

```mermaid
sequenceDiagram
  actor 玩家
  participant 地图 as AdventureMapScene
  participant 流程 as ShowSceneForRun
  participant R as AdventureRun
  participant G as GameContent
  participant 战斗 as BattleScene
  participant 选牌 as RewardScene

  玩家->>地图: 点金色的节点
  地图->>R: EnterNode(id)
  R->>R: 检查是不是后继节点，阶段变为 kInBattle
  地图->>流程: ShowSceneForRun(run)
  流程->>R: CreateBattle()
  R->>G: CreateBattle(当前牌组、遗物、生命, 敌人, 种子)
  G-->>R: Battle
  流程->>战斗: CreateLocal(battle, 回调)
  玩家->>战斗: 打完这场战斗，点「继续」
  战斗->>流程: 回调(最终快照)
  流程->>R: CompleteBattle(快照)
  alt 失败
    R->>R: kDefeat
    流程->>玩家: 结算界面
  else 胜利
    R->>R: 写回剩余生命，给墨锭，抽 3 张奖励牌
    流程->>选牌: Create(run)
    玩家->>选牌: 选一张
    选牌->>R: ChooseReward(index)
    选牌->>流程: ShowSceneForRun(run)
    流程->>玩家: 回到地图
  end
```

## 8. 状态图：一局冒险的阶段

`AdventureRun::phase()` 的全部取值和它们之间的转换。不在对应阶段调用的操作一律被拒绝，状态不变。

```mermaid
stateDiagram-v2
  state "选节点 kChoosingNode" as Node
  state "战斗中 kInBattle" as Fight
  state "挑遗物 kChoosingRelic" as Relic
  state "选牌 kChoosingReward" as Reward
  state "休整 kResting" as Rest
  state "奇遇 kInEvent" as Event
  state "墨坊 kInShop" as Shop
  state "胜利 kVictory" as Victory
  state "失败 kDefeat" as Defeat

  [*] --> Node
  Node --> Fight: 战斗、精英、首领
  Node --> Relic: 宝箱
  Node --> Rest: 休整
  Node --> Event: 奇遇
  Node --> Shop: 墨坊
  Fight --> Defeat: 生命归零
  Fight --> Relic: 第一、二章首领
  Fight --> Reward: 普通战斗，精英（先随机得一个遗物）
  Fight --> Victory: 最终首领
  Relic --> Reward: 战斗节点
  Relic --> Node: 宝箱
  Reward --> Node: 选一张或不拿（打完首领则换成下一章的地图）
  Rest --> Node: 回复生命或精修一张牌
  Event --> Node: 选一个选项
  Shop --> Node: 离开墨坊
  Victory --> [*]
  Defeat --> [*]
```
