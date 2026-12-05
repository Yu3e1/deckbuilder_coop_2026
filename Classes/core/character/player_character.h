// 玩家角色基类。
#ifndef CLASSES_CORE_CHARACTER_PLAYER_CHARACTER_H_
#define CLASSES_CORE_CHARACTER_PLAYER_CHARACTER_H_

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "core/card/deck.h"
#include "core/character/combatant.h"
#include "core/relic/relic.h"

namespace deckbuilder {

class BattleContext;

// 一名玩家在战斗中的全部状态：继承 Combatant 的生命和护盾，
// 再组合牌堆（Deck）、能量和遗物。
//
// 具体角色（砚卫 Inkguard、蚀师 Blightscribe）继承本类：
// - 用纯虚函数给出各自的初始牌组和奖励牌池；
// - 重写钩子实现专属机制，例如砚卫重写 BlockRetainedAtTurnStart()。
// 新增角色只需要新增一个子类并注册，战斗流程不用改。
class PlayerCharacter : public Combatant {
 public:
  static constexpr int kEnergyPerTurn = 3;
  static constexpr int kCardsPerTurn = 5;

  // id 用于存档和联机消息，例如 "inkguard"。
  PlayerCharacter(std::string id, std::string name, int max_hp);

  const std::string& id() const { return id_; }

  // 初始牌组的卡牌 id（允许重复）。
  virtual std::vector<std::string> StarterDeckIds() const = 0;
  // 战后三选一时可能出现的本角色专属牌的 id（通用牌另算，见
  // NeutralRewardCardIds）。
  virtual std::vector<std::string> RewardPoolIds() const = 0;
  // 专属机制的文字说明，显示在选角界面。
  virtual std::string MechanicDescription() const = 0;

  // 进入战斗前由调用方装配牌组和遗物。
  void SetDeck(std::vector<const Card*> cards);
  void AddRelic(std::unique_ptr<Relic> relic);
  // 带进战斗的一次性道具「墨丸」（core/item/item_definitions.h）。
  void SetItems(std::vector<const Card*> items);

  int energy() const { return energy_; }
  void RefillEnergy() { energy_ = kEnergyPerTurn; }
  // 本回合额外获得能量（遗物效果），下次 RefillEnergy 时不保留。
  // amount 不大于 0 时什么都不做。
  void GainEnergy(int amount);
  // 扣除能量。不足时抛出 std::logic_error（Battle 会先校验，正常不会发生）。
  void SpendEnergy(int amount);

  // 本回合已打出的牌数，回合开始时清零。
  int cards_played_this_turn() const { return cards_played_this_turn_; }
  void ResetCardsPlayed() { cards_played_this_turn_ = 0; }
  void IncrementCardsPlayed() { ++cards_played_this_turn_; }

  Deck& deck() { return *deck_; }
  const Deck& deck() const { return *deck_; }
  // 按获得顺序排列，这也是同一时机的触发顺序。
  const std::vector<std::unique_ptr<Relic>>& relics() const { return relics_; }

  // 身上还没用掉的墨丸，按获得顺序。
  const std::vector<const Card*>& items() const { return items_; }
  // 拿走第 index 颗墨丸（用掉）。下标越界时抛出 std::out_of_range
  // （Battle 会先校验，正常不会发生）。
  const Card* TakeItem(std::size_t index);

  // 角色专属的回合开始钩子，在抽牌之后调用。默认什么都不做。
  virtual void OnTurnStart(BattleContext& ctx);

  // 角色专属的攻击加成：用攻击牌打 target 时，每一段伤害额外加多少。
  // 默认没有加成。
  virtual int BonusAttackDamage(const Combatant& target) const;

 private:
  std::string id_;
  int energy_ = 0;
  int cards_played_this_turn_ = 0;
  std::unique_ptr<Deck> deck_;
  std::vector<std::unique_ptr<Relic>> relics_;
  std::vector<const Card*> items_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CHARACTER_PLAYER_CHARACTER_H_
