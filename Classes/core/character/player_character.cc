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
      deck_(new Deck({})) {}

void PlayerCharacter::SetDeck(std::vector<const Card*> cards) {
  deck_.reset(new Deck(std::move(cards)));
}

void PlayerCharacter::AddRelic(std::unique_ptr<Relic> relic) {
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

void PlayerCharacter::SpendEnergy(int amount) {
  if (amount < 0 || amount > energy_) {
    throw std::logic_error("PlayerCharacter: not enough energy");
  }
  energy_ -= amount;
}

void PlayerCharacter::OnTurnStart(BattleContext& /*ctx*/) {}

int PlayerCharacter::BonusAttackDamage(const Combatant& /*target*/) const {
  return 0;
}

}  // namespace deckbuilder
