// 冒险地图：一章里的全部节点和它们之间的路线。
#ifndef CLASSES_ADVENTURE_ADVENTURE_MAP_H_
#define CLASSES_ADVENTURE_ADVENTURE_MAP_H_

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "adventure/map_node.h"

namespace deckbuilder {

// 一张有向无环图：从起点出发，沿 next_ids 前进，最后到达唯一的终点（首领）。
// 某个节点有多个后继时，玩家在那里选择路线。
//
// 地图创建后不可修改。构造函数会检查整张图，写错的章节定义在启动时
// 就会被发现，而不是玩到一半才走进死路。
class AdventureMap {
 public:
  // 以下任意一条不满足时抛出 std::invalid_argument：
  //   - 节点 id 非空且互不重复；
  //   - 起点和每个 next_ids 指向的节点都存在；
  //   - 没有环；
  //   - 每个节点都能从起点走到；
  //   - 只有一个终点（没有后继的节点），并且它是首领战；
  //   - 遗物池里没有重复，也不包含开局自带的遗物；
  //   - 遗物池够用：沿任何一条路线走，每到一个给遗物的节点，池子里
  //     还没拿过的遗物都不少于它要拿出来的个数。
  // starting_relic_ids：这一章开局自带的遗物。
  // relic_pool_ids：这一章的遗物池，精英战和宝箱给的遗物从这里随机抽。
  AdventureMap(std::string name, std::vector<std::unique_ptr<MapNode>> nodes,
               std::string start_id,
               std::vector<std::string> starting_relic_ids = {},
               std::vector<std::string> relic_pool_ids = {});

  const std::string& name() const { return name_; }
  const std::string& start_id() const { return start_id_; }
  const std::vector<std::string>& starting_relic_ids() const {
    return starting_relic_ids_;
  }
  const std::vector<std::string>& relic_pool_ids() const {
    return relic_pool_ids_;
  }
  // 按章节定义里的顺序排列。
  const std::vector<std::unique_ptr<MapNode>>& nodes() const { return nodes_; }

  bool Contains(const std::string& id) const;
  // 按 id 查找。id 不存在时抛出 std::out_of_range。
  const MapNode& Get(const std::string& id) const;

  // 从起点到终点的全部路线，每条路线是依次经过的节点 id。
  std::vector<std::vector<std::string>> AllRoutes() const;

 private:
  void Validate() const;
  void ValidateRelicPool() const;

  std::string name_;
  std::vector<std::unique_ptr<MapNode>> nodes_;
  std::string start_id_;
  std::vector<std::string> starting_relic_ids_;
  std::vector<std::string> relic_pool_ids_;
  // 指向 nodes_ 里的对象，只用来按 id 查找。
  std::unordered_map<std::string, const MapNode*> by_id_;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_ADVENTURE_MAP_H_
