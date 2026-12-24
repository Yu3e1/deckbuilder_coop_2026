// 可选角色：砚卫、蚀师、刻印师和执灯人。
#ifndef CLASSES_CORE_CHARACTER_CHARACTERS_H_
#define CLASSES_CORE_CHARACTER_CHARACTERS_H_

#include <string>
#include <vector>

#include "core/character/player_character.h"

namespace deckbuilder {

// 砚卫的「凝墨」只影响回合开始时的留盾量，当回合的「以守为攻」仍按完整护盾结算。
class Inkguard : public PlayerCharacter {
 public:
  static constexpr char kId[] = "inkguard";
  static constexpr int kMaxHp = 75;
  static constexpr int kBlockDivisor = 5;  // 剩余护盾每满 5 点，保留 1 点。

  Inkguard();

  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;
  PassSkill GetPassSkill() const override;
  bool Assist(BattleContext& ctx, PlayerCharacter& receiver, TargetType type,
              Enemy* target) const override;

 protected:
  int BlockRetainedAtTurnStart() const override;
};

// 蚀师的「蚀发」对每段攻击单独生效。消耗中毒层数的效果由卡牌自己处理。
class Blightscribe : public PlayerCharacter {
 public:
  static constexpr char kId[] = "blightscribe";
  static constexpr int kMaxHp = 72;
  // 「蚀发」：攻击中毒的敌人时每一段伤害的加成。
  static constexpr int kPoisonedBonus = 3;

  Blightscribe();

  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;
  PassSkill GetPassSkill() const override;
  bool Assist(BattleContext& ctx, PlayerCharacter& receiver, TargetType type,
              Enemy* target) const override;
  int BonusAttackDamage(const Combatant& target) const override;
};

// 刻印师：全队每次成字得护盾，每两个字再抽一张牌。
class SealCarver final : public PlayerCharacter {
 public:
  static constexpr char kId[] = "seal_carver";
  static constexpr int kMaxHp = 72;
  static constexpr int kBlockPerGlyph = 4;

  SealCarver();

  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;
  PassSkill GetPassSkill() const override;
  bool Assist(BattleContext& ctx, PlayerCharacter& receiver, TargetType type,
              Enemy* target) const override;
  void OnTeamGlyph(BattleContext& ctx, int count) override;
};

// 续灯只读本回合已出的牌数，计数及回合重置由基类统一处理。
class LanternKeeper final : public PlayerCharacter {
 public:
  static constexpr char kId[] = "lantern_keeper";
  static constexpr int kMaxHp = 70;
  static constexpr int kLightAt = 3;
  static bool IsLanternTurn(int turn) {
    return turn > 0 && (turn - 1) % 4 == 0;
  }

  LanternKeeper();
  std::vector<std::string> StarterDeckIds() const override;
  std::vector<std::string> RewardPoolIds() const override;
  std::string MechanicDescription() const override;
  PassSkill GetPassSkill() const override;
  bool Assist(BattleContext& ctx, PlayerCharacter& receiver, TargetType type,
              Enemy* target) const override;
  void OnCardPlayed(BattleContext& ctx) override;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CHARACTER_CHARACTERS_H_
