#include "core/character/player_character.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "core/battle/battle_context.h"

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

void PlayerCharacter::BeginTurn() {
  ended_turn_ = false;
  passed_card_ = false;
  if (!IsAlive()) {
    return;  // 倒下的角色不补资源。
  }
  energy_ = kEnergyPerTurn;
  cards_played_this_turn_ = 0;
  assist_used_ = false;
}

int PlayerCharacter::EndTurn() {
  const int discarded = deck_.DiscardHand();
  ended_turn_ = true;
  return discarded;
}

RejectReason PlayerCharacter::CheckPassTo(const PlayerCharacter& receiver) const {
  if (!CanAct()) {
    return RejectReason::kNotYourTurn;
  }
  if (&receiver == this || !receiver.IsAlive()) {
    return RejectReason::kInvalidTarget;
  }
  if (passed_card_) {
    return RejectReason::kAlreadyPassed;
  }
  if (receiver.ended_turn()) {
    return RejectReason::kTeammateTurnEnded;
  }
  if (receiver.deck().IsHandFull()) {
    return RejectReason::kTeammateHandFull;
  }
  return RejectReason::kNone;
}

const Card* PlayerCharacter::PassCardTo(std::size_t index,
                                        PlayerCharacter& receiver,
                                        PlayerIndex sender) {
  const Card* card = deck_.hand().at(index).card;
  if (CheckPassTo(receiver) != RejectReason::kNone ||
      !receiver.deck_.AddToHand(card, sender)) {
    throw std::logic_error("PlayerCharacter: cannot pass this card");
  }
  deck_.TakeFromHand(index);
  passed_card_ = true;
  return card;
}

RejectReason PlayerCharacter::CheckPlay(const Card& card) const {
  if (!CanAct()) {
    return RejectReason::kNotYourTurn;
  }
  if (card.traits().unplayable) {
    return RejectReason::kUnplayable;
  }
  if (card.cost() < 0 || card.cost() > energy_) {
    return RejectReason::kNotEnoughEnergy;
  }
  return RejectReason::kNone;
}

HandCard PlayerCharacter::TakeCardForPlay(std::size_t index) {
  const HandCard played = deck_.hand().at(index);
  if (CheckPlay(*played.card) != RejectReason::kNone) {
    throw std::logic_error("PlayerCharacter: cannot play this card");
  }
  deck_.TakeFromHand(index);
  energy_ -= played.card->cost();
  ++cards_played_this_turn_;
  return played;
}

bool PlayerCharacter::ReceiveAssist(BattleContext& ctx,
                                    const PlayerCharacter& giver,
                                    const Card& card, Enemy* target) {
  if (assist_used_ || !IsAlive() || ctx.AliveEnemyCount() == 0) {
    return false;
  }
  // 效果没能生效时，下一张递来的牌仍有机会触发援助。
  assist_used_ = giver.Assist(ctx, *this, card.target_type(), target);
  return assist_used_;
}

void PlayerCharacter::OnTurnStart(BattleContext& /*ctx*/) {}

void PlayerCharacter::OnCardPlayed(BattleContext& /*ctx*/) {}

int PlayerCharacter::BonusAttackDamage(const Combatant& /*target*/) const {
  return 0;
}

}  // namespace deckbuilder
