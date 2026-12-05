#include "core/character/characters.h"

namespace deckbuilder {

// C++14 里类内初始化的 static constexpr 成员被取地址时需要类外定义。
constexpr char Inkguard::kId[];
constexpr int Inkguard::kMaxHp;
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
  return {"heavy_stroke",  "bronze_wall",  "sweep",         "unroll",
          "shield_ally",   "pause_stroke", "press_strike",  "return_stroke",
          "ink_screen",    "ink_hold",     "hidden_edge",   "amass",
          "through_paper", "gather_force"};
}

std::string Inkguard::MechanicDescription() const {
  return "凝墨：回合开始时护盾不清零，保留一半（向下取整）";
}

int Inkguard::BlockRetainedAtTurnStart() const { return block() / 2; }

Blightscribe::Blightscribe() : PlayerCharacter(kId, "蚀师", kMaxHp) {}

std::vector<std::string> Blightscribe::StarterDeckIds() const {
  return {"needle",   "needle",   "needle",   "needle",  "sidestep",
          "sidestep", "sidestep", "sidestep", "corrode", "detonate"};
}

std::vector<std::string> Blightscribe::RewardPoolIds() const {
  return {"venom_edge", "suffuse",  "siphon", "twin_needle",  "cover_ally",
          "bone_rot",   "seep",     "veil",   "flying_white", "catalyze",
          "flare_up",   "deep_rot", "miasma", "backflow"};
}

std::string Blightscribe::MechanicDescription() const {
  return "蚀发：用攻击牌打中毒的敌人时，每段伤害加 2";
}

int Blightscribe::BonusAttackDamage(const Combatant& target) const {
  return target.GetStatus(StatusType::kPoison) > 0 ? kPoisonedBonus : 0;
}

}  // namespace deckbuilder
