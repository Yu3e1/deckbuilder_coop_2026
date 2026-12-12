// 战斗核心的公共基础类型：玩家编号、各类枚举、非法操作原因。
// core/ 下的代码不依赖 Cocos2d-x，可以脱离引擎单独编译和测试。
#ifndef CLASSES_CORE_COMMON_TYPES_H_
#define CLASSES_CORE_COMMON_TYPES_H_

namespace deckbuilder {

// 玩家编号：0 是单机玩家或联机房主，1 到 3 是联机时的其他玩家。
using PlayerIndex = int;

// 一场战斗最多几名玩家。
constexpr int kMaxPlayers = 4;
// 表示「没有目标」或「全体」的下标。
constexpr int kNoTarget = -1;

// 一张牌需要玩家指定什么目标。
enum class TargetType {
  kNone,         // 不需要目标，例如「抽 2 张牌」
  kSelf,         // 作用于出牌者自己
  kSingleEnemy,  // 需要指定一个存活的敌人
  kAllEnemies,   // 作用于所有存活的敌人
  // 作用于一名队友。队友不止一人时由出牌者指定，不指定就给当前生命最少的
  // 那一名；单机时没有队友，作用于自己。
  kAlly,
};

enum class CardType {
  kAttack,
  kSkill,
  kStatus,  // 废牌：敌人塞进牌堆的「污页」「墨渍」，只占位置
};

// 牌的稀有度，决定它从哪里来。
enum class CardRarity {
  kStarter,  // 初始牌组里的牌，不出现在奖励里
  kCommon,   // 普通奖励牌
  kRare,     // 稀有奖励牌：出现得少，精英战和首领战后更容易出现
  kSpecial,  // 废牌，只会被敌人或奇遇塞进牌堆
};

const char* ToName(CardRarity rarity);

// 笔画：原创玩法「成字」用（docs/design.md 1.6、3.6）。每张牌带一种笔画，
// 废牌和少数特殊牌没有。只取五种基本笔画，钩、折、提并入相近的一种。
enum class Stroke {
  kNone,  // 没有笔画：打出时不会推进字帖
  kHeng,  // 横
  kShu,   // 竖
  kPie,   // 撇
  kNa,    // 捺
  kDian,  // 点
};

// 笔画的中文名（一个字）。kNone 返回空字符串。
const char* ToName(Stroke stroke);

// 可叠加的状态。层数的含义由状态自己决定，规则见 docs/design.md 第 3 节。
enum class StatusType {
  kPoison,  // 中毒：自己回合开始时受到等于层数的伤害（绕过护盾），然后层数减 1
  kRetainBlock,  // 墨守：下个回合开始时护盾全部保留，生效后移除
  kStrength,  // 蓄力：每层使攻击伤害加 1，持续整场战斗
  // 晕墨：造成的攻击伤害减少 25%（向下取整）。自己的回合结束时减 1 层。
  kDaze,
  // 纸裂：受到的攻击伤害增加 50%（向下取整）。自己的回合开始时减 1 层。
  kFracture,
  kNextTurnEnergy,  // 下个回合开始时多获得等于层数的能量，生效后移除
  kNextTurnDraw,    // 下个回合开始时多抽等于层数的牌，生效后移除
};

// 晕墨和纸裂对攻击伤害的修正，百分比。
constexpr int kDazeDamagePercent = 75;
constexpr int kFractureDamagePercent = 150;

// 一次攻击伤害经过晕墨和纸裂修正后的数值。先算晕墨再算纸裂，每一步
// 向下取整。Battle 结算伤害和界面预告敌人伤害用的是同一个函数。
int ModifyAttackDamage(int amount, bool source_dazed, bool target_fractured);

// Battle 拒绝一条命令的原因。kNone 表示命令合法。
// 出牌的校验顺序固定为：战斗是否结束 → 回合 → 牌的归属 → 能否打出 → 能量
// → 目标。递牌的校验顺序：战斗是否结束 → 回合 → 牌的归属 → 有没有队友、
// 指定的队友对不对 → 本回合递过没有 → 队友是否已结束回合 → 队友手牌
// 是否已满。
// 用墨丸的校验顺序：战斗是否结束 → 回合 → 身上有没有这颗墨丸 → 目标。
enum class RejectReason {
  kNone,
  kBattleOver,       // 战斗已经结束
  kNotYourTurn,      // 不是玩家阶段，或该玩家本回合已点结束
  kCardNotInHand,    // 手牌下标越界：这张牌不在该玩家手里
  kUnplayable,       // 这张牌不能打出（废牌）
  kNotEnoughEnergy,  // 能量不足
  // 目标不存在、已死亡，或与牌的目标类型不符（指定的队友是自己也算）
  kInvalidTarget,
  kNoTeammate,  // 递牌：没有队友（单人模式，或队友已经倒下）
  kAlreadyPassed,      // 递牌：这个回合已经递过一张牌
  kTeammateTurnEnded,  // 递牌：队友已经结束回合，接不到牌
  kTeammateHandFull,   // 递牌：队友的手牌已经满了
  kNoSuchItem,         // 用墨丸：下标越界，身上没有这颗墨丸
};

// 给界面显示的中文提示。
const char* ToMessage(RejectReason reason);

// 状态的中文名，用于日志和界面。
const char* ToName(StatusType type);

}  // namespace deckbuilder

#endif  // CLASSES_CORE_COMMON_TYPES_H_
