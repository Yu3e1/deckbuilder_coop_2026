// 敌人基类与意图。
#ifndef CLASSES_CORE_ENEMY_ENEMY_H_
#define CLASSES_CORE_ENEMY_ENEMY_H_

#include <string>
#include <vector>

#include "core/character/combatant.h"
#include "core/common/types.h"

namespace deckbuilder {

class BattleContext;
class PlayerCharacter;

enum class IntentType {
  kAttack,           // 攻击
  kDefend,           // 获得护盾
  kAttackAndDefend,  // 攻击并获得护盾
  kBuff,             // 强化自己
  kDebuff,           // 削弱玩家：施加晕墨或纸裂，可以同时攻击
  kSpecial,          // 特殊招式：塞废牌、召唤等，说明写在 special 里
};

// 只公开无法从血量和出牌数推断的状态，供断线重连和提示使用。
enum class BossState { kNormal, kSecondPhase, kSealBroken };

// 敌人下一步要做什么。玩家操作前就能在界面上看到全部字段。
struct Intent {
  IntentType type = IntentType::kAttack;
  std::string name;  // 招式名，例如「撕咬」
  int damage = 0;  // 单次伤害（已计入蓄力加成），0 表示不攻击
  int hits = 1;    // 攻击次数
  int block = 0;   // 自己获得的护盾
  int strength = 0;  // 自己获得的蓄力层数
  // 给攻击目标施加的状态（晕墨或纸裂）和层数；debuff_stacks 为 0 表示没有。
  StatusType debuff = StatusType::kDaze;
  int debuff_stacks = 0;
  // 特殊招式的文字说明，例如「塞入 1 张污页」「召唤墨蠹」。没有时为空。
  std::string special;
  // 攻击目标的玩家编号；kNoTarget 表示攻击全体玩家。
  PlayerIndex target_player = 0;
};

// 敌人基类。每种敌人是一个子类，重写 ChooseIntent 决定行动规律：
// 固定循环、按生命值切换、分阶段等。新增敌人不需要改 Battle。
//
// 意图的时机（与 docs/design.md 3.4 一致）：战斗开始时以及每次行动结束后，
// Battle 立刻调用 PlanNextIntent 决定并锁定下一个意图，
// 玩家的整个回合内它都不会再变。
class Enemy : public Combatant {
 public:
  Enemy(std::string id, std::string name, int max_hp);

  const std::string& id() const { return id_; }
  const Intent& intent() const { return intent_; }
  virtual BossState boss_state() const { return BossState::kNormal; }

  // 决定并锁定下一个意图。intent().damage 是不含蓄力的基础伤害。
  void PlanNextIntent(const BattleContext& ctx);

  // 当前意图每一段攻击的伤害：基础伤害加上此刻的蓄力层数；不攻击时为 0。
  // 还没有算晕墨和纸裂，那两项由 Battle 在结算和预告时统一处理。
  int AttackDamage() const;

  // 执行当前意图，并把行动次数加 1。
  void Act(BattleContext& ctx);

  // 自己刚刚倒下时由 Battle 调用一次。默认什么都不做；
  // 「残卷灵」重写它，倒下时给同伴加蓄力。
  virtual void OnDeath(BattleContext& ctx);

 protected:
  // 子类根据战斗状态返回下一个意图，damage 填不含蓄力的基础伤害。
  // 只读访问战斗状态，不能在这里改状态。
  virtual Intent ChooseIntent(const BattleContext& ctx) = 0;

  // 实际执行意图。默认实现按 Intent 的字段依次结算攻击、给目标的状态、
  // 护盾、蓄力，最后调用 PerformSpecial。多数敌人不需要重写。
  virtual void PerformIntent(BattleContext& ctx);

  // 特殊招式（Intent::special 不为空）的结算：塞废牌、召唤等。
  // 默认什么都不做，有特殊招式的敌人重写它。
  virtual void PerformSpecial(BattleContext& ctx);

  // 当前意图会打到的玩家。原定目标已经阵亡时改打第一个存活的玩家。
  std::vector<PlayerCharacter*> IntentTargets(BattleContext& ctx) const;

  // 已经行动过的次数，方便子类写循环。
  int actions_taken() const { return actions_taken_; }

  // 单体攻击默认打谁：当前生命最高的存活玩家，相同时选编号小的（房主）。
  static PlayerIndex PickAttackTarget(const BattleContext& ctx);

 private:
  std::string id_;
  Intent intent_;
  int actions_taken_ = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_ENEMY_ENEMY_H_
