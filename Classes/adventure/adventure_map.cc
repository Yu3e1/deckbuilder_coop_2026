#include "adventure/adventure_map.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace deckbuilder {

namespace {

// 深度优先遍历时每个节点的状态，用来找环。
enum class Visit { kNotSeen, kOnCurrentPath, kDone };

using VisitMap = std::unordered_map<std::string, Visit>;

// 从 node 出发往下走。走回当前路径上的节点说明有环，抛出异常。
void Walk(const AdventureMap& map, const MapNode& node, VisitMap& visits) {
  visits[node.id()] = Visit::kOnCurrentPath;
  for (const std::string& next_id : node.next_ids()) {
    const Visit state = visits[next_id];
    if (state == Visit::kOnCurrentPath) {
      throw std::invalid_argument("AdventureMap: cycle through: " + next_id);
    }
    if (state == Visit::kNotSeen) {
      Walk(map, map.Get(next_id), visits);
    }
  }
  visits[node.id()] = Visit::kDone;
}

// 把从 node 到终点的每条路线追加到 routes。path 是走到 node 之前的部分。
void CollectRoutes(const AdventureMap& map, const MapNode& node,
                   std::vector<std::string>& path,
                   std::vector<std::vector<std::string>>& routes) {
  path.push_back(node.id());
  if (node.next_ids().empty()) {
    routes.push_back(path);
  }
  for (const std::string& next_id : node.next_ids()) {
    CollectRoutes(map, map.Get(next_id), path, routes);
  }
  path.pop_back();
}

}  // namespace

AdventureMap::AdventureMap(std::string name,
                           std::vector<std::unique_ptr<MapNode>> nodes,
                           std::string start_id,
                           std::vector<std::string> starting_relic_ids,
                           std::vector<std::string> relic_pool_ids)
    : name_(std::move(name)),
      nodes_(std::move(nodes)),
      start_id_(std::move(start_id)),
      starting_relic_ids_(std::move(starting_relic_ids)),
      relic_pool_ids_(std::move(relic_pool_ids)) {
  for (const std::unique_ptr<MapNode>& node : nodes_) {
    if (node == nullptr || node->id().empty()) {
      throw std::invalid_argument("AdventureMap: node without id");
    }
    if (!by_id_.emplace(node->id(), node.get()).second) {
      throw std::invalid_argument("AdventureMap: duplicate id: " + node->id());
    }
  }
  Validate();
  ValidateRelicPool();
}

bool AdventureMap::Contains(const std::string& id) const {
  return by_id_.find(id) != by_id_.end();
}

const MapNode& AdventureMap::Get(const std::string& id) const {
  const auto it = by_id_.find(id);
  if (it == by_id_.end()) {
    throw std::out_of_range("AdventureMap: unknown node: " + id);
  }
  return *it->second;
}

std::vector<std::vector<std::string>> AdventureMap::AllRoutes() const {
  std::vector<std::vector<std::string>> routes;
  std::vector<std::string> path;
  CollectRoutes(*this, Get(start_id_), path, routes);
  return routes;
}

void AdventureMap::Validate() const {
  if (!Contains(start_id_)) {
    throw std::invalid_argument("AdventureMap: unknown start: " + start_id_);
  }
  std::size_t end_count = 0;
  for (const std::unique_ptr<MapNode>& node : nodes_) {
    for (const std::string& next_id : node->next_ids()) {
      if (!Contains(next_id)) {
        throw std::invalid_argument("AdventureMap: " + node->id() +
                                    " leads to unknown node: " + next_id);
      }
    }
    if (node->next_ids().empty()) {
      ++end_count;
      if (node->type() != NodeType::kBoss || !node->HasBattle()) {
        throw std::invalid_argument(
            "AdventureMap: route ends without a boss at: " + node->id());
      }
    }
  }
  // 有环的图里可能一个终点都没有，所以先查环，再数终点。
  VisitMap visits;
  Walk(*this, Get(start_id_), visits);
  for (const std::unique_ptr<MapNode>& node : nodes_) {
    if (visits[node->id()] != Visit::kDone) {
      throw std::invalid_argument("AdventureMap: unreachable node: " +
                                  node->id());
    }
  }
  if (end_count != 1) {
    throw std::invalid_argument("AdventureMap: needs exactly one boss node");
  }
}

void AdventureMap::ValidateRelicPool() const {
  for (std::size_t i = 0; i < relic_pool_ids_.size(); ++i) {
    const std::string& relic_id = relic_pool_ids_[i];
    if (std::count(relic_pool_ids_.begin(), relic_pool_ids_.end(), relic_id) !=
        1) {
      throw std::invalid_argument("AdventureMap: relic twice in pool: " +
                                  relic_id);
    }
    if (std::find(starting_relic_ids_.begin(), starting_relic_ids_.end(),
                  relic_id) != starting_relic_ids_.end()) {
      throw std::invalid_argument(
          "AdventureMap: starting relic is also in pool: " + relic_id);
    }
  }
  // 玩家在每个给遗物的节点正好拿走一个，所以走到一条路线上第 k 个这样的
  // 节点时，池子里还剩 (总数 - k) 个没拿过的。
  for (const std::vector<std::string>& route : AllRoutes()) {
    std::size_t remaining = relic_pool_ids_.size();
    for (const std::string& node_id : route) {
      const std::size_t wanted = Get(node_id).RelicChoiceCount();
      if (wanted == 0) {
        continue;
      }
      if (wanted > remaining) {
        throw std::invalid_argument("AdventureMap: relic pool too small at: " +
                                    node_id);
      }
      --remaining;
    }
  }
}

}  // namespace deckbuilder
