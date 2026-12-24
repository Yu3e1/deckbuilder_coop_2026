#include "core/card/deck.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace deckbuilder {

// C++14 中类内初始化的静态常量如果被取地址或绑定到引用，需要类外定义。
constexpr std::size_t Deck::kMaxHandSize;

Deck::Deck(std::vector<const Card*> cards) : all_cards_(std::move(cards)) {}

void Deck::Reset(std::mt19937& rng) {
  draw_pile_ = all_cards_;
  hand_.clear();
  discard_pile_.clear();
  exhaust_pile_.clear();
  std::shuffle(draw_pile_.begin(), draw_pile_.end(), rng);
}

DrawResult Deck::Draw(int count, std::mt19937& rng) {
  DrawResult result;
  for (int i = 0; i < count; ++i) {
    if (draw_pile_.empty()) {
      if (discard_pile_.empty()) {
        break;  // 两个牌堆都空：本次抽牌结束。
      }
      // 抽牌堆空了：把弃牌堆洗入抽牌堆。
      draw_pile_.swap(discard_pile_);
      std::shuffle(draw_pile_.begin(), draw_pile_.end(), rng);
      ++result.reshuffles;
    }
    const Card* card = draw_pile_.back();
    draw_pile_.pop_back();
    if (IsHandFull()) {
      // 手牌已满：抽到的牌直接进弃牌堆。
      discard_pile_.push_back(card);
      ++result.overflowed;
    } else {
      hand_.push_back({card, kNoTarget});
      ++result.drawn;
    }
  }
  return result;
}

const Card* Deck::TakeFromHand(std::size_t hand_index) {
  if (hand_index >= hand_.size()) {
    throw std::out_of_range("Deck: hand index out of range");
  }
  const Card* card = hand_[hand_index].card;
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(hand_index));
  return card;
}

void Deck::AddToDiscard(const Card* card) { discard_pile_.push_back(card); }

bool Deck::AddToHand(const Card* card, PlayerIndex sender) {
  if (IsHandFull()) {
    return false;
  }
  hand_.push_back({card, sender});
  return true;
}

void Deck::AddToExhaust(const Card* card) { exhaust_pile_.push_back(card); }

std::vector<const Card*> Deck::CardsInPlay() const {
  std::vector<const Card*> cards = draw_pile_;
  for (const HandCard& slot : hand_) cards.push_back(slot.card);
  cards.insert(cards.end(), discard_pile_.begin(), discard_pile_.end());
  return cards;
}

int Deck::DiscardHand() {
  const int count = static_cast<int>(hand_.size());
  for (const HandCard& slot : hand_) discard_pile_.push_back(slot.card);
  hand_.clear();
  return count;
}

}  // namespace deckbuilder
