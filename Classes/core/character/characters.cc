#include "core/character/characters.h"

#include "core/battle/battle_context.h"
#include "core/enemy/enemy.h"

namespace deckbuilder {

// C++14 里类内初始化的 static constexpr 成员被取地址时需要类外定义。
constexpr char Inkguard::kId[];
constexpr int Inkguard::kMaxHp;
constexpr int Inkguard::kBlockDivisor;
constexpr char Blightscribe::kId[];
constexpr int Blightscribe::kMaxHp;
constexpr int Blightscribe::kPoisonedBonus;

Inkguard::Inkguard() : PlayerCharacter(kId, "砚卫", kMaxHp) {}

std::vector<std::string> Inkguard::StarterDeckIds() const {
  return {"brushstroke",  "brushstroke", "brushstroke", "brushstroke",
          "paper_press",  "paper_press", "paper_press", "paper_press",
          "guard_strike", "grind_ink"};
}

std::vector<std::string> Inkguard::RewardPoolIds() const {
  return {
      "heavy_stroke", "bronze_wall", "sweep",
      "shield_ally", "pause_stroke", "press_strike",
      "ink_screen", "ink_hold", "hidden_edge",
      "amass", "through_paper", "guard_iron",
      "guard_armor", "guard_rebound", "guard_ridge",
      "guard_mountain", "guard_cliff"};
}

std::string Inkguard::MechanicDescription() const {
  return "凝墨：回合开始时，每剩 " + std::to_string(kBlockDivisor) +
         " 点护盾保留 1 点";
}

int Inkguard::BlockRetainedAtTurnStart() const {
  return block() / kBlockDivisor;
}

Blightscribe::Blightscribe() : PlayerCharacter(kId, "蚀师", kMaxHp) {}

std::vector<std::string> Blightscribe::StarterDeckIds() const {
  return {"needle",   "needle",   "needle",   "needle",  "sidestep",
          "sidestep", "sidestep", "sidestep", "corrode", "detonate"};
}

std::vector<std::string> Blightscribe::RewardPoolIds() const {
  return {
      "venom_edge", "suffuse", "siphon",
      "cover_ally", "bone_rot", "seep",
      "veil", "catalyze", "flare_up",
      "deep_rot", "backflow", "blight_heart",
      "blight_dew", "blight_fang", "blight_mist",
      "blight_hundred", "blight_abyss"};
}

std::string Blightscribe::MechanicDescription() const {
  return "蚀发：攻击中毒的敌人时，每段伤害加 " + std::to_string(kPoisonedBonus);
}

int Blightscribe::BonusAttackDamage(const Combatant& target) const {
  return target.GetStatus(StatusType::kPoison) > 0 ? kPoisonedBonus : 0;
}

constexpr char SealCarver::kId[];
constexpr int SealCarver::kMaxHp;
constexpr int SealCarver::kBlockPerGlyph;

SealCarver::SealCarver() : PlayerCharacter(kId, "刻印师", kMaxHp) {}

std::vector<std::string> SealCarver::StarterDeckIds() const {
  return {"brushstroke", "brushstroke", "brushstroke", "needle", "needle",
          "paper_press", "paper_press", "paper_press", "guard_strike", "grind_ink"};
}

std::vector<std::string> SealCarver::RewardPoolIds() const {
  return {
      "unroll", "press_strike", "through_paper",
      "pause_stroke", "ink_screen", "hidden_edge",
      "heavy_stroke", "twin_needle", "gather_force",
      "return_stroke", "ink_hold", "seal_stamp",
      "seal_border", "seal_cut", "seal_mirror",
      "seal_copy", "seal_weight"};
}

std::string SealCarver::MechanicDescription() const {
  return "叠印：全队每成一字，自身获得 " + std::to_string(kBlockPerGlyph) +
         " 点护盾。每成两字再抽 1 张牌";
}

void SealCarver::OnTeamGlyph(BattleContext& ctx, int count) {
  ctx.GainBlock(*this, kBlockPerGlyph);
  if (count % 2 == 0) {
    ctx.DrawCards(*this, 1);
  }
}

constexpr char LanternKeeper::kId[];
constexpr int LanternKeeper::kMaxHp;
constexpr int LanternKeeper::kLightAt;

LanternKeeper::LanternKeeper() : PlayerCharacter(kId, "执灯人", kMaxHp) {}

std::vector<std::string> LanternKeeper::StarterDeckIds() const {
  return {"brushstroke", "brushstroke", "brushstroke", "brushstroke",
          "paper_press", "paper_press", "paper_press", "paper_press",
          "lamp_spark", "grind_ink"};
}

std::vector<std::string> LanternKeeper::RewardPoolIds() const {
  return {
      "sweep", "unroll", "press_strike",
      "pause_stroke", "return_stroke", "twin_needle",
      "flying_white", "hidden_edge", "gather_force",
      "through_paper", "miasma", "lamp_kindle",
      "lamp_ember", "lamp_veil", "lamp_wick",
      "lamp_city", "lamp_oil"};
}

std::string LanternKeeper::MechanicDescription() const {
  return "续灯：第 1、5、9…回合出第 " + std::to_string(kLightAt) + " 张牌回 1 能量";
}

void LanternKeeper::OnCardPlayed(BattleContext& ctx) {
  if (IsLanternTurn(ctx.turn_number()) && cards_played_this_turn() == kLightAt) {
    ctx.GainEnergy(*this, 1);
  }
}

PassSkill Inkguard::GetPassSkill() const {
  return {"护墨", "获得 3 点护盾"};
}

bool Inkguard::Assist(BattleContext& ctx, PlayerCharacter& receiver,
                      TargetType, Enemy*) const {
  ctx.GainBlock(receiver, 3);
  return true;
}

PassSkill Blightscribe::GetPassSkill() const {
  return {"引毒", "对本牌命中后仍存活的敌人施加 1 层中毒"};
}

bool Blightscribe::Assist(BattleContext& ctx, PlayerCharacter& receiver,
                          TargetType type, Enemy* target) const {
  if (type == TargetType::kAllEnemies) {
    const auto enemies = ctx.AliveEnemies();
    for (Enemy* enemy : enemies) ctx.ApplyPoison(receiver, *enemy, 1);
    return !enemies.empty();
  }
  if (target == nullptr || !target->IsAlive()) return false;
  ctx.ApplyPoison(receiver, *target, 1);
  return true;
}

PassSkill SealCarver::GetPassSkill() const {
  return {"合书", "按字帖额外补写一笔"};
}

bool SealCarver::Assist(BattleContext& ctx, PlayerCharacter& receiver,
                        TargetType, Enemy*) const {
  return ctx.WriteNextStroke(receiver);
}

PassSkill LanternKeeper::GetPassSkill() const {
  return {"传灯", "额外抽 1 张牌"};
}

bool LanternKeeper::Assist(BattleContext& ctx, PlayerCharacter& receiver,
                           TargetType, Enemy*) const {
  const Deck& deck = receiver.deck();
  if (deck.IsHandFull() ||
      (deck.draw_pile_size() == 0 && deck.discard_pile_size() == 0)) {
    return false;
  }
  ctx.DrawCards(receiver, 1);
  return true;
}

}  // namespace deckbuilder
