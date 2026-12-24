// 一名玩家在一场战斗中的牌堆：抽牌堆、手牌、弃牌堆，以及被消耗的牌。
#ifndef CLASSES_CORE_CARD_DECK_H_
#define CLASSES_CORE_CARD_DECK_H_

#include <cstddef>
#include <random>
#include <vector>

#include "core/card/card.h"

namespace deckbuilder {

// 同名牌共享 Card 定义。手牌保留各自的来源，打出时随牌结算，进入弃牌堆后不再保留。
struct HandCard {
  const Card* card;
  PlayerIndex passed_by = kNoTarget;

  bool operator==(const HandCard& other) const {
    return card == other.card && passed_by == other.passed_by;
  }
};

// 一次抽牌的结果，Battle 用它写日志。
struct DrawResult {
  int drawn = 0;       // 实际进入手牌的张数
  int overflowed = 0;  // 因手牌已满直接进弃牌堆的张数
  int reshuffles = 0;  // 期间把弃牌堆洗回抽牌堆的次数
};

// 规则（与 docs/design.md 3.1 一致）：
// - 抽牌堆为空且还要抽时，把弃牌堆洗入抽牌堆；两堆都空时本次抽牌结束。
// - 手牌上限 kMaxHandSize，超出时抽到的牌直接进弃牌堆。
// 随机数发生器由 Battle 传入：同一个种子可以复现同一局，联机时只有主机洗牌。
class Deck {
 public:
  static constexpr std::size_t kMaxHandSize = 10;

  explicit Deck(std::vector<const Card*> cards);

  // 战斗开始：全部牌放入抽牌堆并洗牌，手牌、弃牌堆和消耗堆清空。
  void Reset(std::mt19937& rng);

  DrawResult Draw(int count, std::mt19937& rng);

  // 从手牌中取出第 hand_index 张并返回。此时这张牌不在任何牌堆里，
  // 效果结算完后由 Battle 调用 AddToDiscard 放入弃牌堆，
  // 这样「抽牌」类效果触发洗牌时不会把正在结算的牌洗回去。
  // 下标越界时抛出 std::out_of_range（Battle 会先校验，正常不会发生）。
  const Card* TakeFromHand(std::size_t hand_index);
  void AddToDiscard(const Card* card);
  // 把一张牌直接放进手牌（队友递过来的牌）。手牌已满时不放，返回 false。
  bool AddToHand(const Card* card, PlayerIndex sender = kNoTarget);
  // 把一张牌移出这场战斗（「消耗」）。只增加计数，之后不会再抽到。
  void AddToExhaust(const Card* card);

  // 回合结束：手牌全部进弃牌堆。返回弃掉的张数。
  int DiscardHand();

  bool IsHandFull() const { return hand_.size() >= kMaxHandSize; }
  const std::vector<HandCard>& hand() const { return hand_; }
  std::size_t draw_pile_size() const { return draw_pile_.size(); }
  std::size_t discard_pile_size() const { return discard_pile_.size(); }
  std::size_t exhaust_pile_size() const { return exhaust_pile_.size(); }
  // 三个牌堆里的牌，给界面的「查看牌堆」用。抽牌堆的末尾是牌堆顶。
  const std::vector<const Card*>& draw_pile() const { return draw_pile_; }
  const std::vector<const Card*>& discard_pile() const { return discard_pile_; }
  const std::vector<const Card*>& exhaust_pile() const { return exhaust_pile_; }
  // 这场战斗里还会抽到的牌：抽牌堆、手牌、弃牌堆（不含消耗堆）。
  std::vector<const Card*> CardsInPlay() const;

 private:
  std::vector<const Card*> all_cards_;
  std::vector<const Card*> draw_pile_;  // 末尾是牌堆顶
  std::vector<HandCard> hand_;
  std::vector<const Card*> discard_pile_;
  std::vector<const Card*> exhaust_pile_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CARD_DECK_H_
