#include "core/effect/effects.h"

#include <utility>

#include "core/battle/battle_context.h"
#include "core/character/player_character.h"
#include "core/enemy/enemy.h"

namespace deckbuilder {

EffectList Effects(std::unique_ptr<Effect> first,
                   std::unique_ptr<Effect> second) {
  EffectList list;
  list.push_back(std::move(first));
  if (second != nullptr) {
    list.push_back(std::move(second));
  }
  return list;
}

// 说明：需要目标的效果在 target 为 nullptr 或目标已死亡时直接跳过。
// 这对应规则「目标中途死亡时，后续指向它的效果跳过」。

namespace {

// 攻击牌打在 target 身上的一段伤害：牌面数值，加上出牌者的蓄力层数，
// 再加上角色专属的加成（蚀师打中毒的敌人）。
int AttackDamage(const PlayerCharacter& source, const Combatant& target,
                 int amount) {
  return amount + source.GetStatus(StatusType::kStrength) +
         source.BonusAttackDamage(target);
}

// 用在「队友」牌上的效果需要把 target 当作玩家来用。队友牌的 target 一定
// 是 AllyOf(source)，所以直接向战斗要，不做类型转换。
PlayerCharacter& AllyTarget(BattleContext& ctx, PlayerCharacter& source) {
  return ctx.AllyOf(source);
}

}  // namespace

DamageEffect::DamageEffect(int amount, int hits)
    : amount_(amount), hits_(hits) {}

void DamageEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                         Combatant* target) const {
  if (target == nullptr) {
    return;
  }
  for (int hit = 0; hit < hits_ && target->IsAlive(); ++hit) {
    ctx.DealDamage(source, *target, AttackDamage(source, *target, amount_));
  }
}

std::string DamageEffect::Describe() const {
  std::string text = "造成 " + std::to_string(amount_) + " 点伤害";
  if (hits_ > 1) {
    text += " " + std::to_string(hits_) + " 次";
  }
  return text;
}

DamageAllEffect::DamageAllEffect(int amount) : amount_(amount) {}

void DamageAllEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                            Combatant* /*target*/) const {
  for (Enemy* enemy : ctx.AliveEnemies()) {
    ctx.DealDamage(source, *enemy, AttackDamage(source, *enemy, amount_));
  }
}

std::string DamageAllEffect::Describe() const {
  return "对所有敌人造成 " + std::to_string(amount_) + " 点伤害";
}

void DamageFromBlockEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                                  Combatant* target) const {
  if (target == nullptr || !target->IsAlive() || source.block() <= 0) {
    return;
  }
  ctx.DealDamage(source, *target,
                 AttackDamage(source, *target, source.block()));
}

std::string DamageFromBlockEffect::Describe() const {
  return "造成等于自身当前护盾值的伤害";
}

BlockEffect::BlockEffect(int amount) : amount_(amount) {}

void BlockEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                        Combatant* /*target*/) const {
  ctx.GainBlock(source, amount_);
}

std::string BlockEffect::Describe() const {
  return "获得 " + std::to_string(amount_) + " 点护盾";
}

TargetBlockEffect::TargetBlockEffect(int amount) : amount_(amount) {}

void TargetBlockEffect::Apply(BattleContext& ctx, PlayerCharacter& /*source*/,
                              Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  ctx.GainBlock(*target, amount_);
}

std::string TargetBlockEffect::Describe() const {
  return "队友获得 " + std::to_string(amount_) + " 点护盾";
}

PoisonEffect::PoisonEffect(int stacks) : stacks_(stacks) {}

void PoisonEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                         Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  ctx.ApplyPoison(source, *target, stacks_);
}

std::string PoisonEffect::Describe() const {
  return "施加 " + std::to_string(stacks_) + " 层中毒";
}

PoisonAllEffect::PoisonAllEffect(int stacks) : stacks_(stacks) {}

void PoisonAllEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                            Combatant* /*target*/) const {
  for (Enemy* enemy : ctx.AliveEnemies()) {
    ctx.ApplyPoison(source, *enemy, stacks_);
  }
}

std::string PoisonAllEffect::Describe() const {
  return "对所有敌人施加 " + std::to_string(stacks_) + " 层中毒";
}

MultiplyPoisonEffect::MultiplyPoisonEffect(int factor) : factor_(factor) {}

void MultiplyPoisonEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                                 Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  // 乘以 factor 等价于再叠加 (factor - 1) 倍的现有层数。
  const int extra = target->GetStatus(StatusType::kPoison) * (factor_ - 1);
  if (extra > 0) {
    ctx.ApplyPoison(source, *target, extra);
  }
}

std::string MultiplyPoisonEffect::Describe() const {
  if (factor_ == 2) {
    return "目标的中毒层数翻倍";
  }
  return "目标的中毒层数变为 " + std::to_string(factor_) + " 倍";
}

ConsumePoisonForDamageEffect::ConsumePoisonForDamageEffect(int damage_per_stack)
    : damage_per_stack_(damage_per_stack) {}

void ConsumePoisonForDamageEffect::Apply(BattleContext& ctx,
                                         PlayerCharacter& source,
                                         Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  const int all_stacks = target->GetStatus(StatusType::kPoison);
  const int consumed = ctx.ConsumePoison(*target, all_stacks);
  if (consumed > 0) {
    ctx.DealDamage(source, *target, consumed * damage_per_stack_);
  }
}

std::string ConsumePoisonForDamageEffect::Describe() const {
  return "消耗目标全部中毒，每层造成 " + std::to_string(damage_per_stack_) +
         " 点伤害";
}

ConsumePoisonForBlockEffect::ConsumePoisonForBlockEffect(int max_stacks,
                                                         int block_per_stack)
    : max_stacks_(max_stacks), block_per_stack_(block_per_stack) {}

void ConsumePoisonForBlockEffect::Apply(BattleContext& ctx,
                                        PlayerCharacter& source,
                                        Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  const int consumed = ctx.ConsumePoison(*target, max_stacks_);
  if (consumed > 0) {
    ctx.GainBlock(source, consumed * block_per_stack_);
  }
}

std::string ConsumePoisonForBlockEffect::Describe() const {
  return "消耗目标最多 " + std::to_string(max_stacks_) + " 层中毒，每层获得 " +
         std::to_string(block_per_stack_) + " 点护盾";
}

DrawEffect::DrawEffect(int count) : count_(count) {}

void DrawEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                       Combatant* /*target*/) const {
  ctx.DrawCards(source, count_);
}

std::string DrawEffect::Describe() const {
  return "抽 " + std::to_string(count_) + " 张牌";
}

GainStatusEffect::GainStatusEffect(StatusType type, int stacks,
                                   std::string description)
    : type_(type), stacks_(stacks), description_(std::move(description)) {}

void GainStatusEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                             Combatant* /*target*/) const {
  ctx.AddStatus(source, type_, stacks_);
}

std::string GainStatusEffect::Describe() const { return description_; }

ApplyStatusEffect::ApplyStatusEffect(StatusType type, int stacks)
    : type_(type), stacks_(stacks) {}

void ApplyStatusEffect::Apply(BattleContext& ctx, PlayerCharacter& /*source*/,
                              Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  ctx.AddStatus(*target, type_, stacks_);
}

std::string ApplyStatusEffect::Describe() const {
  return "施加 " + std::to_string(stacks_) + " 层" + ToName(type_);
}

ApplyStatusAllEffect::ApplyStatusAllEffect(StatusType type, int stacks)
    : type_(type), stacks_(stacks) {}

void ApplyStatusAllEffect::Apply(BattleContext& ctx,
                                 PlayerCharacter& /*source*/,
                                 Combatant* /*target*/) const {
  for (Enemy* enemy : ctx.AliveEnemies()) {
    ctx.AddStatus(*enemy, type_, stacks_);
  }
}

std::string ApplyStatusAllEffect::Describe() const {
  return "对所有敌人施加 " + std::to_string(stacks_) + " 层" + ToName(type_);
}

DamageVsStatusEffect::DamageVsStatusEffect(int amount, StatusType condition,
                                           int boosted)
    : amount_(amount), condition_(condition), boosted_(boosted) {}

void DamageVsStatusEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                                 Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  const int amount = target->GetStatus(condition_) > 0 ? boosted_ : amount_;
  ctx.DealDamage(source, *target, AttackDamage(source, *target, amount));
}

std::string DamageVsStatusEffect::Describe() const {
  return "造成 " + std::to_string(amount_) + " 点伤害，目标有" +
         ToName(condition_) + "时改为 " + std::to_string(boosted_) + " 点";
}

DamagePerCardPlayedEffect::DamagePerCardPlayedEffect(int base, int per_card)
    : base_(base), per_card_(per_card) {}

void DamagePerCardPlayedEffect::Apply(BattleContext& ctx,
                                      PlayerCharacter& source,
                                      Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  // Battle 在结算效果之前已经把这张牌计入「本回合已出牌数」，要减掉它自己。
  const int earlier_cards = source.cards_played_this_turn() - 1;
  const int amount = base_ + per_card_ * (earlier_cards > 0 ? earlier_cards : 0);
  ctx.DealDamage(source, *target, AttackDamage(source, *target, amount));
}

std::string DamagePerCardPlayedEffect::Describe() const {
  return "造成 " + std::to_string(base_) + " 点伤害，本回合每打出过一张牌多 " +
         std::to_string(per_card_) + " 点";
}

void BlockPerCardPlayedEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                                     Combatant* /*target*/) const {
  const int earlier = source.cards_played_this_turn() - 1;
  ctx.GainBlock(source, base_ + per_card_ * (earlier > 0 ? earlier : 0));
}

std::string BlockPerCardPlayedEffect::Describe() const {
  return "获得 " + std::to_string(base_) + " 护盾，本回合此前每张牌再加 " +
         std::to_string(per_card_);
}

DamageRandomEffect::DamageRandomEffect(int amount, int hits)
    : amount_(amount), hits_(hits) {}

void DamageRandomEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                               Combatant* /*target*/) const {
  for (int hit = 0; hit < hits_; ++hit) {
    Enemy* enemy = ctx.RandomAliveEnemy();
    if (enemy == nullptr) {
      return;  // 敌人已经全部倒下。
    }
    ctx.DealDamage(source, *enemy, AttackDamage(source, *enemy, amount_));
  }
}

std::string DamageRandomEffect::Describe() const {
  return "对随机敌人造成 " + std::to_string(amount_) + " 点伤害 " +
         std::to_string(hits_) + " 次";
}

void DoubleBlockEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                              Combatant* /*target*/) const {
  // 翻倍等价于再获得一份现有的护盾。
  ctx.GainBlock(source, source.block());
}

std::string DoubleBlockEffect::Describe() const { return "自身护盾翻倍"; }

void SpreadPoisonEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                               Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  const int stacks = target->GetStatus(StatusType::kPoison);
  for (Enemy* enemy : ctx.AliveEnemies()) {
    if (enemy != target) {
      ctx.ApplyPoison(source, *enemy, stacks);
    }
  }
}

std::string SpreadPoisonEffect::Describe() const {
  return "其他所有敌人获得与目标相同层数的中毒";
}

void TriggerPoisonEffect::Apply(BattleContext& ctx, PlayerCharacter& /*source*/,
                                Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  ctx.TriggerPoison(*target);
}

std::string TriggerPoisonEffect::Describe() const {
  return "目标立刻受到一次中毒伤害，层数不减";
}

ConsumePoisonForHealEffect::ConsumePoisonForHealEffect(int max_stacks,
                                                       int heal_per_stack)
    : max_stacks_(max_stacks), heal_per_stack_(heal_per_stack) {}

void ConsumePoisonForHealEffect::Apply(BattleContext& ctx,
                                       PlayerCharacter& source,
                                       Combatant* target) const {
  if (target == nullptr || !target->IsAlive()) {
    return;
  }
  const int consumed = ctx.ConsumePoison(*target, max_stacks_);
  if (consumed > 0) {
    ctx.Heal(source, consumed * heal_per_stack_);
  }
}

std::string ConsumePoisonForHealEffect::Describe() const {
  return "消耗目标最多 " + std::to_string(max_stacks_) + " 层中毒，每层回复 " +
         std::to_string(heal_per_stack_) + " 点生命";
}

HealEffect::HealEffect(int amount) : amount_(amount) {}

void HealEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                       Combatant* /*target*/) const {
  ctx.Heal(source, amount_);
}

std::string HealEffect::Describe() const {
  return "回复 " + std::to_string(amount_) + " 点生命";
}

LoseHpEffect::LoseHpEffect(int amount) : amount_(amount) {}

void LoseHpEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                         Combatant* /*target*/) const {
  ctx.LoseHp(source, amount_);
}

std::string LoseHpEffect::Describe() const {
  return "失去 " + std::to_string(amount_) + " 点生命";
}

GainEnergyEffect::GainEnergyEffect(int amount) : amount_(amount) {}

void GainEnergyEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                             Combatant* /*target*/) const {
  ctx.GainEnergy(source, amount_);
}

std::string GainEnergyEffect::Describe() const {
  return "获得 " + std::to_string(amount_) + " 点能量";
}

void CleanseEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                          Combatant* /*target*/) const {
  const StatusType harmful[] = {StatusType::kPoison, StatusType::kDaze,
                                StatusType::kFracture};
  for (const StatusType type : harmful) {
    ctx.RemoveStatus(source, type, source.GetStatus(type));
  }
}

std::string CleanseEffect::Describe() const {
  return "清除自身的中毒、晕墨和纸裂";
}

AllyEnergyEffect::AllyEnergyEffect(int amount) : amount_(amount) {}

void AllyEnergyEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                             Combatant* /*target*/) const {
  ctx.GainEnergy(AllyTarget(ctx, source), amount_);
}

std::string AllyEnergyEffect::Describe() const {
  return "队友获得 " + std::to_string(amount_) + " 点能量";
}

AllyDrawEffect::AllyDrawEffect(int count) : count_(count) {}

void AllyDrawEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                           Combatant* /*target*/) const {
  ctx.DrawCards(AllyTarget(ctx, source), count_);
}

std::string AllyDrawEffect::Describe() const {
  return "队友抽 " + std::to_string(count_) + " 张牌";
}

SharedStatusEffect::SharedStatusEffect(StatusType type, int stacks)
    : type_(type), stacks_(stacks) {}

void SharedStatusEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                               Combatant* /*target*/) const {
  ctx.AddStatus(source, type_, stacks_);
  PlayerCharacter& ally = AllyTarget(ctx, source);
  if (&ally != &source) {
    ctx.AddStatus(ally, type_, stacks_);
  }
}

std::string SharedStatusEffect::Describe() const {
  return "自己和队友各获得 " + std::to_string(stacks_) + " 层" + ToName(type_);
}

SharedBlockEffect::SharedBlockEffect(int amount) : amount_(amount) {}

void SharedBlockEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                              Combatant* /*target*/) const {
  ctx.GainBlock(source, amount_);
  PlayerCharacter& ally = AllyTarget(ctx, source);
  if (&ally != &source) {
    ctx.GainBlock(ally, amount_);
  }
}

std::string SharedBlockEffect::Describe() const {
  return "自己和队友各获得 " + std::to_string(amount_) + " 点护盾";
}

void WriteStrokeEffect::Apply(BattleContext& ctx, PlayerCharacter& source,
                              Combatant* /*target*/) const {
  for (int i = 0; i < count_; ++i) ctx.WriteNextStroke(source);
}

std::string WriteStrokeEffect::Describe() const {
  if (count_ == 1) return "写下字帖的下一笔";
  return "按字帖连续补 " + std::to_string(count_) + " 笔";
}

}  // namespace deckbuilder
