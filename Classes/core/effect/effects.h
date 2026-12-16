// 全部具体效果。每个类只做一件事，卡牌通过组合它们得到完整效果。
//
// 攻击类效果（名字里带 Damage，「引蚀」除外）会把出牌者的蓄力层数加到
// 每一段伤害上；晕墨和纸裂由 BattleContext::DealDamage 统一处理。
#ifndef CLASSES_CORE_EFFECT_EFFECTS_H_
#define CLASSES_CORE_EFFECT_EFFECTS_H_

#include <string>

#include "core/common/types.h"
#include "core/effect/effect.h"

namespace deckbuilder {

// 对目标造成 amount 点伤害，重复 hits 次。每一段单独结算护盾。
class DamageEffect : public Effect {
 public:
  explicit DamageEffect(int amount, int hits = 1);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
  int hits_;
};

// 对所有存活敌人各造成 amount 点伤害。
class DamageAllEffect : public Effect {
 public:
  explicit DamageAllEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 对目标造成等于出牌者当前护盾值的伤害，不消耗护盾（砚卫「以守为攻」）。
class DamageFromBlockEffect : public Effect {
 public:
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;
};

// 出牌者获得 amount 点护盾。
class BlockEffect : public Effect {
 public:
  explicit BlockEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 目标获得 amount 点护盾。用在目标类型为「队友」的牌上（「护友」「援护」）。
class TargetBlockEffect : public Effect {
 public:
  explicit TargetBlockEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 给目标施加 stacks 层中毒。
class PoisonEffect : public Effect {
 public:
  explicit PoisonEffect(int stacks);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int stacks_;
};

// 给所有存活敌人各施加 stacks 层中毒。
class PoisonAllEffect : public Effect {
 public:
  explicit PoisonAllEffect(int stacks);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int stacks_;
};

// 目标的中毒层数乘以 factor（蚀师「催化」，factor 为 2 即翻倍）。
class MultiplyPoisonEffect : public Effect {
 public:
  explicit MultiplyPoisonEffect(int factor);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int factor_;
};

// 消耗目标全部中毒，每层造成 damage_per_stack 点伤害（蚀师「引蚀」）。
// 伤害合并为一次攻击结算，会被护盾抵挡。
class ConsumePoisonForDamageEffect : public Effect {
 public:
  explicit ConsumePoisonForDamageEffect(int damage_per_stack);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int damage_per_stack_;
};

// 消耗目标最多 max_stacks 层中毒，每层让出牌者获得 block_per_stack 点护盾
// （蚀师「汲取」）。目标没有中毒时什么都不发生，但牌仍然算打出。
class ConsumePoisonForBlockEffect : public Effect {
 public:
  ConsumePoisonForBlockEffect(int max_stacks, int block_per_stack);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int max_stacks_;
  int block_per_stack_;
};

// 出牌者抽 count 张牌。
class DrawEffect : public Effect {
 public:
  explicit DrawEffect(int count);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int count_;
};

// 出牌者获得 stacks 层某种状态（砚卫「墨守」= 1 层 kRetainBlock）。
// description 是牌面文字，因为不同状态的说法差别很大。
class GainStatusEffect : public Effect {
 public:
  GainStatusEffect(StatusType type, int stacks, std::string description);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  StatusType type_;
  int stacks_;
  std::string description_;
};

// 给目标敌人施加 stacks 层某种状态（晕墨、纸裂）。
class ApplyStatusEffect : public Effect {
 public:
  ApplyStatusEffect(StatusType type, int stacks);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  StatusType type_;
  int stacks_;
};

// 给所有存活敌人各施加 stacks 层某种状态。
class ApplyStatusAllEffect : public Effect {
 public:
  ApplyStatusAllEffect(StatusType type, int stacks);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  StatusType type_;
  int stacks_;
};

// 造成 amount 点伤害；目标身上有 condition 状态时改为 boosted 点。
// 蚀师「蚀骨」：目标中毒时伤害更高。
class DamageVsStatusEffect : public Effect {
 public:
  DamageVsStatusEffect(int amount, StatusType condition, int boosted);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
  StatusType condition_;
  int boosted_;
};

// 造成 base 点伤害，本回合在这张牌之前每打出过一张牌再加 per_card 点
// （通用牌「连笔」）。
class DamagePerCardPlayedEffect : public Effect {
 public:
  DamagePerCardPlayedEffect(int base, int per_card);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int base_;
  int per_card_;
};

// 灯影按本回合此前打出的牌数增加护盾。
class BlockPerCardPlayedEffect final : public Effect {
 public:
  BlockPerCardPlayedEffect(int base, int per_card)
      : base_(base), per_card_(per_card) {}
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int base_;
  int per_card_;
};

// 对随机一个存活的敌人造成 amount 点伤害，重复 hits 次，每次重新选目标
// （蚀师「飞白」）。
class DamageRandomEffect : public Effect {
 public:
  DamageRandomEffect(int amount, int hits);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
  int hits_;
};

// 出牌者的护盾翻倍（砚卫「厚积」）。
class DoubleBlockEffect : public Effect {
 public:
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;
};

// 把目标的中毒层数原样施加给其他所有存活的敌人（蚀师「洇开」）。
class SpreadPoisonEffect : public Effect {
 public:
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;
};

// 目标立刻按当前层数结算一次中毒伤害，层数不减（蚀师「发作」）。
class TriggerPoisonEffect : public Effect {
 public:
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;
};

// 消耗目标最多 max_stacks 层中毒，每层让出牌者回复 heal_per_stack 点生命
// （蚀师「回流」）。
class ConsumePoisonForHealEffect : public Effect {
 public:
  ConsumePoisonForHealEffect(int max_stacks, int heal_per_stack);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int max_stacks_;
  int heal_per_stack_;
};

// 出牌者回复 amount 点生命。
class HealEffect : public Effect {
 public:
  explicit HealEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 出牌者失去 amount 点生命，绕过护盾（通用牌「破釜」的代价）。
class LoseHpEffect : public Effect {
 public:
  explicit LoseHpEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 出牌者获得 amount 点能量。
class GainEnergyEffect : public Effect {
 public:
  explicit GainEnergyEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 清除出牌者身上的中毒、晕墨和纸裂（通用牌「净手」）。
class CleanseEffect : public Effect {
 public:
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;
};

// 以下三个用在目标类型为「队友」的牌上：target 是队友，单机时是自己。

// 队友获得 amount 点能量（通用牌「递墨」）。
class AllyEnergyEffect : public Effect {
 public:
  explicit AllyEnergyEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 队友抽 count 张牌（通用牌「递墨」）。
class AllyDrawEffect : public Effect {
 public:
  explicit AllyDrawEffect(int count);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int count_;
};

// 出牌者和队友各获得 stacks 层某种状态；单机时只有自己获得一次
// （通用牌「砥砺」给蓄力）。
class SharedStatusEffect : public Effect {
 public:
  SharedStatusEffect(StatusType type, int stacks);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  StatusType type_;
  int stacks_;
};

// 出牌者和队友各获得 amount 点护盾；单机时只有自己获得一次
// （通用牌「齐心」）。
class SharedBlockEffect : public Effect {
 public:
  explicit SharedBlockEffect(int amount);
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int amount_;
};

// 「成字」：不论笔画，写下字帖上该写的那一笔（通用牌「描红」）。
class WriteStrokeEffect : public Effect {
 public:
  explicit WriteStrokeEffect(int count = 1) : count_(count) {}
  void Apply(BattleContext& ctx, PlayerCharacter& source,
             Combatant* target) const override;
  std::string Describe() const override;

 private:
  int count_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_EFFECT_EFFECTS_H_
