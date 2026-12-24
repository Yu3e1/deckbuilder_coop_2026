# 战斗与联机流程

1. [单机出一张牌（含成字）](#1-单机出一张牌含成字)
2. [联机时客机出一张牌](#2-联机时客机出一张牌)
3. [连服务器、进房间、准备、开战](#3-连服务器进房间准备开战)
4. [冒险里打一场战斗](#4-冒险里打一场战斗)
5. [一局冒险的阶段](#5-一局冒险的阶段)

## 1. 单机出一张牌（含成字）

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
    角色-->>B: HandCard（卡牌定义和来源）
    B->>B: SelectTarget（选取敌人）
    B->>牌: Card::Play
    牌->>B: BattleContext::DealDamage（按护盾值计算伤害）
    B->>单位: TakeDamage（先扣盾，再扣血）
    B->>B: 牌进弃牌堆
    B->>字帖: Write(捺)
    字帖-->>B: kCompleted（写完了最后一笔）
    B->>B: CompleteGlyph（结算刚完成的字）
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

### 同一回合里，递牌和受援如何分开计算

下面只展开单次递牌与之后的援助。假设甲为砚卫，乙打出收到的牌后仍有敌人存活。乙能否受援由乙自己记录，护盾数值由甲的角色类型决定。

```mermaid
sequenceDiagram
  participant B as Battle
  participant A as 甲（砚卫）
  participant T as 乙（接牌者）
  B->>A: CheckPassTo(乙)
  alt 乙的手牌已满
    A-->>B: kTeammateHandFull
    Note over A,T: 甲保留卡牌和递牌机会
  else 可以递牌
    B->>A: PassCardTo(index, 乙, 甲的编号)
    A->>T: 放入带来源的手牌
    A->>A: 移除原牌，记录已经递牌
    Note over B,T: 乙稍后选择这张牌，通过校验
    B->>T: TakeCardForPlay(index)
    T-->>B: HandCard，来源为甲
    B->>B: 结算卡牌、笔画、角色能力和遗物
    B->>T: ReceiveAssist(ctx, 甲, card, target)
    opt 乙本回合尚未受援且仍存活
      T->>A: Assist(ctx, 乙, type, target)
      A->>B: GainBlock(乙, 3)
      A-->>T: true
      T->>T: 记录本回合已受援
      T-->>B: true
      B->>B: 写入援助日志
    end
  end
```

## 2. 联机时客机出一张牌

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

## 3. 连服务器、进房间、准备、开战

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

## 4. 冒险里打一场战斗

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

## 5. 一局冒险的阶段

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
