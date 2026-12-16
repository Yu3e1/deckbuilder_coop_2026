#include "adventure/run_state.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

namespace deckbuilder {

RunState::RunState(const GameContent& content,
                   const std::string& character_id) {
  // 临时创建一个角色对象，读取名字、生命上限和初始牌组。
  const std::unique_ptr<PlayerCharacter> character =
      content.CreateCharacter(character_id);
  character_id_ = character->id();
  character_name_ = character->name();
  max_hp_ = character->max_hp();
  hp_ = max_hp_;
  deck_ids_ = character->StarterDeckIds();
}

RunState::RunState(const GameContent& content, const RunSave& save) {
  const std::unique_ptr<PlayerCharacter> character =
      content.CreateCharacter(save.character_id);
  character_id_ = character->id();
  character_name_ = character->name();
  if (save.max_hp <= 0 || save.hp <= 0 || save.hp > save.max_hp ||
      save.gold < 0 || save.deck_ids.empty() ||
      save.item_ids.size() > kMaxItems) {
    throw std::invalid_argument("RunState: bad save values");
  }
  max_hp_ = save.max_hp;
  hp_ = save.hp;
  gold_ = save.gold;
  // Get / CreateRelic 在 id 不存在时抛出 std::out_of_range。
  for (const std::string& card_id : save.deck_ids) {
    content.cards().Get(card_id);
  }
  deck_ids_ = save.deck_ids;
  for (const std::string& relic_id : save.relic_ids) {
    if (!content.CreateRelic(relic_id)->CanEquip(character_id_)) {
      throw std::invalid_argument("RunState: incompatible relic in save");
    }
    if (!AddRelic(relic_id)) {
      throw std::invalid_argument("RunState: duplicate relic in save");
    }
  }
  for (const std::string& item_id : save.item_ids) {
    content.items().Get(item_id);
  }
  item_ids_ = save.item_ids;
}

bool RunState::HasRelic(const std::string& relic_id) const {
  return std::find(relic_ids_.begin(), relic_ids_.end(), relic_id) !=
         relic_ids_.end();
}

int RunState::Heal(int amount) {
  if (amount <= 0) {
    return 0;
  }
  const int healed = std::min(amount, max_hp_ - hp_);
  hp_ += healed;
  return healed;
}

void RunState::set_hp(int hp) { hp_ = std::max(0, std::min(hp, max_hp_)); }

int RunState::LoseHp(int amount) {
  if (amount <= 0) {
    return 0;
  }
  const int lost = std::min(amount, hp_ - 1);
  hp_ -= lost;
  return lost;
}

void RunState::IncreaseMaxHp(int amount) {
  if (amount > 0) {
    max_hp_ += amount;
    hp_ += amount;
  }
}

void RunState::AddGold(int amount) {
  if (amount > 0) {
    gold_ += amount;
  }
}

bool RunState::SpendGold(int amount) {
  if (amount < 0 || amount > gold_) {
    return false;
  }
  gold_ -= amount;
  return true;
}

void RunState::AddCard(const std::string& card_id) {
  deck_ids_.push_back(card_id);
}

bool RunState::RemoveCardAt(std::size_t index) {
  if (index >= deck_ids_.size() || deck_ids_.size() <= 1) {
    return false;
  }
  deck_ids_.erase(deck_ids_.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

bool RunState::CanUpgradeCardAt(const GameContent& content,
                                std::size_t index) const {
  return index < deck_ids_.size() &&
         content.cards().Get(deck_ids_[index]).CanUpgrade();
}

bool RunState::UpgradeCardAt(const GameContent& content, std::size_t index) {
  if (!CanUpgradeCardAt(content, index)) {
    return false;
  }
  // 牌组里只存 id：精修就是换成精修版的 id。
  deck_ids_[index] = content.cards().Get(deck_ids_[index]).upgrade_id();
  return true;
}

bool RunState::AddRelic(const std::string& relic_id) {
  if (HasRelic(relic_id)) {
    return false;
  }
  relic_ids_.push_back(relic_id);
  return true;
}

bool RunState::AddItem(const std::string& item_id) {
  if (ItemsFull()) {
    return false;
  }
  item_ids_.push_back(item_id);
  return true;
}

void RunState::set_item_ids(std::vector<std::string> item_ids) {
  if (item_ids.size() > kMaxItems) {
    item_ids.resize(kMaxItems);
  }
  item_ids_ = std::move(item_ids);
}

PlayerSetup RunState::ToPlayerSetup() const {
  PlayerSetup setup;
  setup.character_id = character_id_;
  setup.deck_ids = deck_ids_;
  setup.relic_ids = relic_ids_;
  setup.item_ids = item_ids_;
  // PlayerSetup 里 0 表示满血，所以这里只在活着时调用（见头文件）。
  setup.hp = hp_;
  setup.max_hp = max_hp_;
  return setup;
}

}  // namespace deckbuilder
