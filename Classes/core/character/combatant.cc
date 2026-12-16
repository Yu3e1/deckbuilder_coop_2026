#include "core/character/combatant.h"

#include <algorithm>
#include <utility>

namespace deckbuilder {

void Combatant::OnTeamGlyph(BattleContext&, int) {}

Combatant::Combatant(std::string name, int max_hp)
    : name_(std::move(name)), max_hp_(max_hp), hp_(max_hp) {}

int Combatant::GetStatus(StatusType type) const {
  const auto it = statuses_.find(type);
  return it == statuses_.end() ? 0 : it->second;
}

int Combatant::TakeDamage(int amount) {
  if (amount <= 0) {
    return 0;
  }
  // 规则：伤害先扣护盾，溢出部分再扣生命。
  const int blocked = std::min(block_, amount);
  block_ -= blocked;
  return LoseHp(amount - blocked);
}

int Combatant::LoseHp(int amount) {
  if (amount <= 0) {
    return 0;
  }
  const int lost = std::min(hp_, amount);
  hp_ -= lost;
  return lost;
}

void Combatant::GainBlock(int amount) {
  if (amount > 0) {
    block_ += amount;
  }
}

int Combatant::Heal(int amount) {
  if (amount <= 0 || !IsAlive()) {
    return 0;
  }
  const int healed = std::min(max_hp_ - hp_, amount);
  hp_ += healed;
  return healed;
}

void Combatant::set_name(std::string name) { name_ = std::move(name); }

void Combatant::set_hp(int hp) { hp_ = std::max(0, std::min(hp, max_hp_)); }

void Combatant::ResetMaxHp(int max_hp) {
  max_hp_ = std::max(1, max_hp);
  hp_ = max_hp_;
}

void Combatant::AddStatus(StatusType type, int stacks) {
  if (stacks > 0) {
    statuses_[type] += stacks;
  }
}

int Combatant::RemoveStatus(StatusType type, int max_stacks) {
  const auto it = statuses_.find(type);
  if (it == statuses_.end() || max_stacks <= 0) {
    return 0;
  }
  const int removed = std::min(it->second, max_stacks);
  it->second -= removed;
  if (it->second == 0) {
    statuses_.erase(it);
  }
  return removed;
}

int Combatant::ClearBlockAtTurnStart() {
  const int retain_stacks = GetStatus(StatusType::kRetainBlock);
  if (retain_stacks > 0) {
    // 「墨守」：本次全部保留，状态用掉后移除。
    RemoveStatus(StatusType::kRetainBlock, retain_stacks);
    return block_;
  }
  // 子类返回的保留量不能超过现有护盾，也不能为负。
  block_ = std::max(0, std::min(block_, BlockRetainedAtTurnStart()));
  return block_;
}

int Combatant::BlockRetainedAtTurnStart() const { return 0; }

}  // namespace deckbuilder
