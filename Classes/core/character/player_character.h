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
class Enemy;

struct PassSkill {
  std::string name;
  std::string description;
};

// 一名玩家在战斗中的全部状态：继承 Combatant 的生命和护盾，
// 再组合牌堆（Deck）、能量和遗物。
//
// 每名可选角色都继承本类。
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
  void GainEnergy(int amount);
  int cards_played_this_turn() const { return cards_played_this_turn_; }

  // Battle 决定何时切换阶段，每名角色只管理自己的回合。
  void BeginTurn();
  int EndTurn();  // 弃掉剩余手牌，返回弃牌数。
  bool ended_turn() const { return ended_turn_; }
  bool CanAct() const { return IsAlive() && !ended_turn_; }

  // 递牌不扣能量。接收成功后才移除原手牌，并记录最后一名递牌者。
  bool passed_card() const { return passed_card_; }
  RejectReason CheckPassTo(const PlayerCharacter& receiver) const;
  const Card* PassCardTo(std::size_t index, PlayerCharacter& receiver,
                         PlayerIndex sender);

  // 只检查角色自身能否打出这张牌。目标和战斗阶段由 Battle 检查。
  RejectReason CheckPlay(const Card& card) const;
  // 取牌、扣能量并计数。保留手牌的递牌来源，供出牌后结算援助。
  HandCard TakeCardForPlay(std::size_t index);

  Deck& deck() { return deck_; }
  const Deck& deck() const { return deck_; }
  // 按获得顺序排列，这也是同一时机的触发顺序。
  const std::vector<std::unique_ptr<Relic>>& relics() const { return relics_; }

  // 身上还没用掉的墨丸，按获得顺序。
  const std::vector<const Card*>& items() const { return items_; }
  // 拿走第 index 颗墨丸（用掉）。下标越界时抛出 std::out_of_range
  // （Battle 会先校验，正常不会发生）。
  const Card* TakeItem(std::size_t index);

  // 角色专属的回合开始钩子，在抽牌之后调用。默认什么都不做。
  virtual void OnTurnStart(BattleContext& ctx);
  // 本人成功出牌、结算字帖之后触发。使用墨丸和递牌均不触发。
  virtual void OnCardPlayed(BattleContext& ctx);

  // 递牌者决定援助效果，接牌者记录本回合是否已受益。
  virtual PassSkill GetPassSkill() const { return {}; }
  virtual bool Assist(BattleContext&, PlayerCharacter&, TargetType,
                      Enemy*) const { return false; }
  bool assist_used() const { return assist_used_; }
  bool ReceiveAssist(BattleContext& ctx, const PlayerCharacter& giver,
                     const Card& card, Enemy* target);

  // 角色专属的攻击加成：用攻击牌打 target 时，每一段伤害额外加多少。
  // 默认没有加成。
  virtual int BonusAttackDamage(const Combatant& target) const;

 private:
  std::string id_;
  int energy_ = 0;
  int cards_played_this_turn_ = 0;
  bool ended_turn_ = false;
  bool passed_card_ = false;
  bool assist_used_ = false;
  Deck deck_;
  std::vector<std::unique_ptr<Relic>> relics_;
  std::vector<const Card*> items_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CHARACTER_PLAYER_CHARACTER_H_
