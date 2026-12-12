#include "adventure/event.h"

#include <stdexcept>
#include <utility>

#include "adventure/run_state.h"
#include "core/content/game_content.h"

namespace deckbuilder {

bool EventOutcome::CanApply(const RunState& /*state*/) const { return true; }

EventOption::EventOption(std::string label,
                         std::vector<std::unique_ptr<EventOutcome>> outcomes)
    : label_(std::move(label)), outcomes_(std::move(outcomes)) {}

bool EventOption::CanChoose(const RunState& state) const {
  for (const auto& outcome : outcomes_) {
    if (!outcome->CanApply(state)) {
      return false;
    }
  }
  return true;
}

void EventOption::Apply(EventContext& ctx) const {
  for (const auto& outcome : outcomes_) {
    outcome->Apply(ctx);
  }
}

std::string EventOption::Describe(const GameContent& content) const {
  std::string text;
  for (const auto& outcome : outcomes_) {
    if (!text.empty()) {
      text += "，";
    }
    text += outcome->Describe(content);
  }
  return text.empty() ? "什么也不发生" : text;
}

AdventureEvent::AdventureEvent(std::string id, std::string title,
                               std::string text,
                               std::vector<EventOption> options)
    : id_(std::move(id)),
      title_(std::move(title)),
      text_(std::move(text)),
      options_(std::move(options)) {
  if (options_.empty()) {
    throw std::invalid_argument("AdventureEvent: no options: " + id_);
  }
}

// ---- 具体的结果 ----

GainGoldOutcome::GainGoldOutcome(int amount) : amount_(amount) {}

void GainGoldOutcome::Apply(EventContext& ctx) const { ctx.GainGold(amount_); }

std::string GainGoldOutcome::Describe(const GameContent& /*content*/) const {
  return "获得 " + std::to_string(amount_) + " 墨锭";
}

PayGoldOutcome::PayGoldOutcome(int amount) : amount_(amount) {}

bool PayGoldOutcome::CanApply(const RunState& state) const {
  return state.gold() >= amount_;
}

void PayGoldOutcome::Apply(EventContext& ctx) const { ctx.PayGold(amount_); }

std::string PayGoldOutcome::Describe(const GameContent& /*content*/) const {
  return "付 " + std::to_string(amount_) + " 墨锭";
}

LoseHpOutcome::LoseHpOutcome(int amount) : amount_(amount) {}

void LoseHpOutcome::Apply(EventContext& ctx) const { ctx.LoseHp(amount_); }

std::string LoseHpOutcome::Describe(const GameContent& /*content*/) const {
  return "失去 " + std::to_string(amount_) + " 点生命";
}

HealOutcome::HealOutcome(int amount) : amount_(amount) {}

void HealOutcome::Apply(EventContext& ctx) const { ctx.Heal(amount_); }

std::string HealOutcome::Describe(const GameContent& /*content*/) const {
  return "回复 " + std::to_string(amount_) + " 点生命";
}

GainMaxHpOutcome::GainMaxHpOutcome(int amount) : amount_(amount) {}

void GainMaxHpOutcome::Apply(EventContext& ctx) const {
  ctx.GainMaxHp(amount_);
}

std::string GainMaxHpOutcome::Describe(const GameContent& /*content*/) const {
  return "生命上限加 " + std::to_string(amount_);
}

AddCardOutcome::AddCardOutcome(std::string card_id)
    : card_id_(std::move(card_id)) {}

void AddCardOutcome::Apply(EventContext& ctx) const { ctx.AddCard(card_id_); }

std::string AddCardOutcome::Describe(const GameContent& content) const {
  return "牌组加入一张【" + content.cards().Get(card_id_).name() + "】";
}

RandomCardOutcome::RandomCardOutcome(CardRarity rarity) : rarity_(rarity) {}

void RandomCardOutcome::Apply(EventContext& ctx) const {
  ctx.AddRandomCard(rarity_);
}

std::string RandomCardOutcome::Describe(const GameContent& /*content*/) const {
  return std::string("获得一张随机") + ToName(rarity_) + "牌";
}

void RandomRelicOutcome::Apply(EventContext& ctx) const {
  ctx.GainRandomRelic();
}

std::string RandomRelicOutcome::Describe(const GameContent& /*content*/) const {
  return "获得一个随机遗物";
}

void UpgradeRandomCardOutcome::Apply(EventContext& ctx) const {
  ctx.UpgradeRandomCard();
}

std::string UpgradeRandomCardOutcome::Describe(
    const GameContent& /*content*/) const {
  return "随机精修一张牌";
}

void RemoveStarterCardOutcome::Apply(EventContext& ctx) const {
  ctx.RemoveRandomStarterCard();
}

std::string RemoveStarterCardOutcome::Describe(
    const GameContent& /*content*/) const {
  return "随机拿掉一张初始牌";
}

GambleOutcome::GambleOutcome(int win_percent, int prize)
    : win_percent_(win_percent), prize_(prize) {}

void GambleOutcome::Apply(EventContext& ctx) const {
  if (ctx.Chance(win_percent_)) {
    ctx.GainGold(prize_);
  } else {
    ctx.Note("这一注输了，什么都没有得到");
  }
}

std::string GambleOutcome::Describe(const GameContent& /*content*/) const {
  return std::to_string(win_percent_) + "% 的机会获得 " +
         std::to_string(prize_) + " 墨锭";
}

const AdventureEvent& FindEvent(const std::string& id) {
  for (const auto& event : AllEvents()) {
    if (event->id() == id) {
      return *event;
    }
  }
  throw std::out_of_range("FindEvent: unknown event: " + id);
}

}  // namespace deckbuilder
