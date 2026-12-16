#include "core/character/player_character.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace deckbuilder {

constexpr int PlayerCharacter::kEnergyPerTurn;
constexpr int PlayerCharacter::kCardsPerTurn;

PlayerCharacter::PlayerCharacter(std::string id, std::string name, int max_hp)
    : Combatant(std::move(name), max_hp),
      id_(std::move(id)),
      deck_({}) {}

void PlayerCharacter::SetDeck(std::vector<const Card*> cards) {
  deck_ = Deck(std::move(cards));
}

void PlayerCharacter::AddRelic(std::unique_ptr<Relic> relic) {
  if (!relic || !relic->CanEquip(id_)) {
    throw std::invalid_argument("PlayerCharacter: incompatible relic");
  }
  relics_.push_back(std::move(relic));
}

void PlayerCharacter::SetItems(std::vector<const Card*> items) {
  items_ = std::move(items);
}

const Card* PlayerCharacter::TakeItem(std::size_t index) {
  if (index >= items_.size()) {
    throw std::out_of_range("PlayerCharacter::TakeItem: bad index");
  }
  const Card* item = items_[index];
  items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(index));
  return item;
}

void PlayerCharacter::GainEnergy(int amount) {
  if (amount > 0) {
    energy_ += amount;
  }
}

void PlayerCharacter::ResetTurnResources() {
  energy_ = kEnergyPerTurn;
  cards_played_this_turn_ = 0;
}

RejectReason PlayerCharacter::CheckPlay(const Card& card) const {
  if (card.traits().unplayable) {
    return RejectReason::kUnplayable;
  }
  if (card.cost() < 0 || card.cost() > energy_) {
    return RejectReason::kNotEnoughEnergy;
  }
  return RejectReason::kNone;
}

const Card* PlayerCharacter::TakeCardForPlay(std::size_t index) {
  const Card* card = deck_.hand().at(index);
  if (CheckPlay(*card) != RejectReason::kNone) {
    throw std::logic_error("PlayerCharacter: cannot play this card");
  }
  deck_.TakeFromHand(index);
  energy_ -= card->cost();
  ++cards_played_this_turn_;
  return card;
}

void PlayerCharacter::OnTurnStart(BattleContext& /*ctx*/) {}

void PlayerCharacter::OnCardPlayed(BattleContext& /*ctx*/) {}

int PlayerCharacter::BonusAttackDamage(const Combatant& /*target*/) const {
  return 0;
}

}  // namespace deckbuilder
