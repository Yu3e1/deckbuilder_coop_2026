#include "adventure/map_node.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "adventure/run_state.h"
#include "core/content/game_content.h"

namespace deckbuilder {

namespace {

// 「给遗物」这件事在地图上怎么说。count 是 RelicChoiceCount()。
std::string DescribeRelicOffer(std::size_t count) {
  if (count == 1) {
    return "随机一个遗物";
  }
  return std::to_string(count) + " 个遗物选一个";
}

}  // namespace

const char* ToName(NodeType type) {
  switch (type) {
    case NodeType::kBattle:
      return "战斗";
    case NodeType::kElite:
      return "精英";
    case NodeType::kRest:
      return "休整";
    case NodeType::kTreasure:
      return "宝箱";
    case NodeType::kBoss:
      return "首领";
    case NodeType::kEvent:
      return "奇遇";
    case NodeType::kShop:
      return "墨坊";
  }
  return "";
}

MapNode::MapNode(NodeInfo info, NodeType type)
    : info_(std::move(info)), type_(type) {}

const std::vector<std::string>& MapNode::EnemyIds() const {
  static const std::vector<std::string> no_enemies;
  return no_enemies;
}

std::string MapNode::Complete(RunState& /*state*/,
                              const GameContent& /*content*/) const {
  return "";
}

std::size_t MapNode::RelicChoiceCount() const { return 0; }

NodeInteraction MapNode::Interaction() const {
  return HasBattle() ? NodeInteraction::kBattle : NodeInteraction::kInstant;
}

int MapNode::GoldReward() const { return 0; }

int MapNode::RareCardPercent() const { return 0; }

const std::string& MapNode::EventId() const {
  static const std::string no_event;
  return no_event;
}

// ---- 战斗 ----

constexpr int BattleNode::kBattleRarePercent;
constexpr int BattleNode::kEliteRarePercent;
constexpr int BattleNode::kBossRarePercent;

BattleNode::BattleNode(NodeInfo info, NodeType type,
                       std::vector<std::string> enemy_ids,
                       std::size_t relic_choices, int gold_reward)
    : MapNode(std::move(info), type),
      enemy_ids_(std::move(enemy_ids)),
      relic_choices_(relic_choices),
      gold_reward_(gold_reward) {
  if (type != NodeType::kBattle && type != NodeType::kElite &&
      type != NodeType::kBoss) {
    throw std::invalid_argument("BattleNode: not a battle type: " + id());
  }
  if (enemy_ids_.empty()) {
    throw std::invalid_argument("BattleNode: no enemies: " + id());
  }
}

const std::vector<std::string>& BattleNode::EnemyIds() const {
  return enemy_ids_;
}

std::size_t BattleNode::RelicChoiceCount() const { return relic_choices_; }

int BattleNode::GoldReward() const { return gold_reward_; }

int BattleNode::RareCardPercent() const {
  switch (type()) {
    case NodeType::kElite:
      return kEliteRarePercent;
    case NodeType::kBoss:
      return kBossRarePercent;
    default:
      return kBattleRarePercent;
  }
}

std::string BattleNode::ShortLabel(const GameContent& content) const {
  // 同一种敌人出现多个时合并成「书蠹 ×3」，按第一次出现的顺序排列。
  std::vector<std::string> unique_ids;
  std::vector<int> counts;
  for (const std::string& enemy_id : enemy_ids_) {
    std::size_t index = 0;
    while (index < unique_ids.size() && unique_ids[index] != enemy_id) {
      ++index;
    }
    if (index == unique_ids.size()) {
      unique_ids.push_back(enemy_id);
      counts.push_back(0);
    }
    ++counts[index];
  }
  std::string text;
  for (std::size_t i = 0; i < unique_ids.size(); ++i) {
    if (i > 0) {
      text += "、";
    }
    text += content.CreateEnemy(unique_ids[i])->name();
    if (counts[i] > 1) {
      text += " ×" + std::to_string(counts[i]);
    }
  }
  return text;
}

std::string BattleNode::Describe(const GameContent& content) const {
  std::string text = "敌人：" + ShortLabel(content);
  if (relic_choices_ > 0) {
    text += "\n奖励：" + DescribeRelicOffer(relic_choices_);
  }
  return text;
}

// ---- 休整 ----

RestNode::RestNode(NodeInfo info, int heal_percent)
    : MapNode(std::move(info), NodeType::kRest), heal_percent_(heal_percent) {
  if (heal_percent_ < 1 || heal_percent_ > 100) {
    throw std::invalid_argument("RestNode: bad heal percent: " + id());
  }
}

NodeInteraction RestNode::Interaction() const {
  return NodeInteraction::kRest;
}

std::string RestNode::Complete(RunState& state,
                               const GameContent& /*content*/) const {
  const int before = state.hp();
  // 按生命上限计算，向下取整；Heal 负责不超过上限。
  const int healed = state.Heal(state.max_hp() * heal_percent_ / 100);
  if (healed == 0) {
    return "休整：生命已满，没有回复";
  }
  return "休整：回复 " + std::to_string(healed) + " 点生命（" +
         std::to_string(before) + " → " + std::to_string(state.hp()) + "）";
}

std::string RestNode::Describe(const GameContent& /*content*/) const {
  return "回复 " + std::to_string(heal_percent_) + "% 生命，或精修一张牌";
}

std::string RestNode::ShortLabel(const GameContent& /*content*/) const {
  return "回血或精修";
}

// ---- 宝箱 ----

TreasureNode::TreasureNode(NodeInfo info, std::size_t relic_choices)
    : MapNode(std::move(info), NodeType::kTreasure),
      relic_choices_(relic_choices) {
  if (relic_choices_ == 0) {
    throw std::invalid_argument("TreasureNode: no relic to offer: " + id());
  }
}

std::size_t TreasureNode::RelicChoiceCount() const { return relic_choices_; }

std::string TreasureNode::Describe(const GameContent& /*content*/) const {
  return DescribeRelicOffer(relic_choices_);
}

std::string TreasureNode::ShortLabel(const GameContent& /*content*/) const {
  return "遗物 " + std::to_string(relic_choices_) + " 选 1";
}

// ---- 奇遇 ----

EventNode::EventNode(NodeInfo info, std::string event_id)
    : MapNode(std::move(info), NodeType::kEvent),
      event_id_(std::move(event_id)) {}

NodeInteraction EventNode::Interaction() const {
  return NodeInteraction::kEvent;
}

const std::string& EventNode::EventId() const { return event_id_; }

std::string EventNode::Describe(const GameContent& /*content*/) const {
  return "会遇到什么，进去才知道";
}

std::string EventNode::ShortLabel(const GameContent& /*content*/) const {
  return "未知";
}

// ---- 墨坊 ----

ShopNode::ShopNode(NodeInfo info) : MapNode(std::move(info), NodeType::kShop) {}

NodeInteraction ShopNode::Interaction() const { return NodeInteraction::kShop; }

std::string ShopNode::Describe(const GameContent& /*content*/) const {
  return "用墨锭买牌、买遗物、删牌";
}

std::string ShopNode::ShortLabel(const GameContent& /*content*/) const {
  return "买牌 · 遗物 · 删牌";
}

}  // namespace deckbuilder
