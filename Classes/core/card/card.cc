#include "core/card/card.h"

#include <stdexcept>
#include <utility>

namespace deckbuilder {

Card::Card(std::string id, std::string name, int cost, CardType type,
           TargetType target_type, std::vector<std::unique_ptr<Effect>> effects,
           CardRarity rarity, CardTraits traits, std::string upgrade_id,
           Stroke stroke)
    : id_(std::move(id)),
      name_(std::move(name)),
      cost_(cost),
      type_(type),
      target_type_(target_type),
      effects_(std::move(effects)),
      rarity_(rarity),
      traits_(traits),
      upgrade_id_(std::move(upgrade_id)),
      stroke_(stroke) {}

bool Card::IsUpgraded() const { return !id_.empty() && id_.back() == '+'; }

std::string Card::Description() const {
  std::string text;
  const auto append = [&text](const std::string& part) {
    if (!text.empty()) {
      text += "，";
    }
    text += part;
  };
  for (const auto& effect : effects_) {
    append(effect->Describe());
  }
  if (traits_.unplayable) {
    append("不能打出");
  }
  if (traits_.end_turn_hp_loss > 0) {
    append("回合结束时还在手牌里：失去 " +
           std::to_string(traits_.end_turn_hp_loss) + " 点生命");
  }
  if (traits_.exhaust) {
    append("消耗");
  }
  return text;
}

std::string UpgradedId(const std::string& base_id) { return base_id + "+"; }

void Card::Play(BattleContext& ctx, PlayerCharacter& source,
                Combatant* target) const {
  for (const auto& effect : effects_) {
    effect->Apply(ctx, source, target);
  }
}

void CardLibrary::Add(std::unique_ptr<const Card> card) {
  const std::string id = card->id();
  if (!cards_.emplace(id, std::move(card)).second) {
    throw std::invalid_argument("CardLibrary: duplicate card id: " + id);
  }
}

const Card& CardLibrary::Get(const std::string& id) const {
  const auto it = cards_.find(id);
  if (it == cards_.end()) {
    throw std::out_of_range("CardLibrary: unknown card id: " + id);
  }
  return *it->second;
}

bool CardLibrary::Contains(const std::string& id) const {
  return cards_.find(id) != cards_.end();
}

std::vector<const Card*> CardLibrary::Resolve(
    const std::vector<std::string>& ids) const {
  std::vector<const Card*> cards;
  cards.reserve(ids.size());
  for (const auto& id : ids) {
    cards.push_back(&Get(id));
  }
  return cards;
}

}  // namespace deckbuilder
