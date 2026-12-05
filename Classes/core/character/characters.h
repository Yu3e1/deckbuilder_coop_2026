// 两名可选角色：砚卫和蚀师。
#ifndef CLASSES_CORE_CHARACTER_CHARACTERS_H_
#define CLASSES_CORE_CHARACTER_CHARACTERS_H_

#include <string>
#include <vector>

#include "core/character/player_character.h"

namespace deckbuilder {

// 砚卫：生命 75。专属机制「凝墨」——回合开始时护盾不清零，保留一半
// （向下取整）。实现方式是重写 Combatant 的 BlockRetainedAtTurnStart()，
// Battle 的回合流程完全不知道有这个角色。
class Inkguard : public PlayerCharacter {
 public:
  static constexpr char kId[] = "inkguard";
  static constexpr int kMaxHp = 75;

  Inkguard();

  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;

 protected:
  int BlockRetainedAtTurnStart() const override;
};

// 蚀师：生命 70。专属机制「蚀发」——用攻击牌打中毒的敌人时，每一段伤害
// 加 2（重写 BonusAttackDamage）。专属牌（引蚀、汲取等）还能消耗目标身上的
// 中毒层数，换取爆发伤害或护盾，那一部分体现在牌的效果上。
class Blightscribe : public PlayerCharacter {
 public:
  static constexpr char kId[] = "blightscribe";
  static constexpr int kMaxHp = 70;
  // 「蚀发」：攻击中毒的敌人时每一段伤害的加成。
  static constexpr int kPoisonedBonus = 2;

  Blightscribe();

  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;
  int BonusAttackDamage(const Combatant& target) const override;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CHARACTER_CHARACTERS_H_
