// 冒险地图上的节点：战斗、休整、宝箱、奇遇、墨坊。
#ifndef CLASSES_ADVENTURE_MAP_NODE_H_
#define CLASSES_ADVENTURE_MAP_NODE_H_

#include <cstddef>
#include <string>
#include <vector>

namespace deckbuilder {

class GameContent;
class RunState;

// 节点的种类，只用于地图上的图标和文字。节点实际做什么由子类决定。
enum class NodeType {
  kBattle,    // 普通战斗
  kElite,     // 精英战：更难，额外给遗物
  kRest,      // 休整：回复生命
  kTreasure,  // 宝箱：几个遗物里挑一个
  kBoss,      // 首领战：一章的终点
  kEvent,     // 奇遇：一段文字和几个选项，有得有失
  kShop,      // 墨坊：用墨锭买牌、买遗物、删牌
};

// 玩家进入节点之后要做什么。AdventureRun 按它决定进入哪个阶段；
// 每个阶段里具体发生什么仍然由节点自己的虚函数决定。
enum class NodeInteraction {
  kInstant,  // 进入就结算完，例如宝箱（之后可能要挑遗物）
  kBattle,   // 打一场战斗
  kRest,     // 休整：回复生命和精修一张牌二选一
  kEvent,    // 奇遇：选一个选项
  kShop,     // 墨坊：买东西，直到玩家离开
};

// 节点种类的中文名，用于地图界面。
const char* ToName(NodeType type);

// 节点画在地图的什么位置（逻辑坐标，不是像素）。
// column 从 0 开始，越大越靠近首领；lane 为 0 在中线，正数和负数各在一边
// （地图界面把长卷竖过来画：column 往上走，lane 为正的在左边）。
// 可以取小数，例如只有一个节点的岔路可以画在两列中间。
struct MapPosition {
  float column;
  float lane;
};

// 每种节点都有的基本数据。写成结构体是为了让章节定义读起来像数据表。
struct NodeInfo {
  std::string id;
  std::string name;
  // 第几层（从 1 开始）。同一层可以有多个节点，例如缓路的「休整 + 战斗」。
  int floor;
  MapPosition position;
  // 走完这个节点后可以去哪些节点。多于一个就是路线分支；为空表示终点。
  std::vector<std::string> next_ids;
};

// 地图节点的抽象基类。地图是一张有向无环图，节点之间用 next_ids 连接。
//
// 每种节点是一个子类（多态），冒险流程 AdventureRun 只调用这里的接口，
// 不判断节点的具体类型。新增一种节点（例如商店、事件）只需要新增子类，
// 流程代码不用改。
class MapNode {
 public:
  virtual ~MapNode() = default;

  // 节点有唯一身份，由 AdventureMap 持有，不允许拷贝。
  MapNode(const MapNode&) = delete;
  MapNode& operator=(const MapNode&) = delete;

  const std::string& id() const { return info_.id; }
  const std::string& name() const { return info_.name; }
  int floor() const { return info_.floor; }
  const MapPosition& position() const { return info_.position; }
  const std::vector<std::string>& next_ids() const { return info_.next_ids; }
  NodeType type() const { return type_; }

  // 这个节点要打的敌人。为空表示不是战斗节点，进入后立刻结算。
  virtual const std::vector<std::string>& EnemyIds() const;
  bool HasBattle() const { return !EnemyIds().empty(); }

  // 进入之后要做什么。默认：有敌人就是战斗，否则进入就结算完。
  virtual NodeInteraction Interaction() const;
  // 完成这个节点得到多少墨锭。默认没有。
  virtual int GoldReward() const;
  // 完成后给的奖励牌里，每一张是稀有牌的概率（百分比）。默认 0。
  virtual int RareCardPercent() const;
  // 奇遇节点指定的奇遇 id。为空表示由 AdventureRun 随机挑一个没遇到过的。
  virtual const std::string& EventId() const;

  // 节点完成时立刻生效的收益（例如休整选了「回复生命」时的回血）。
  // 宝箱在进入时就算完成，战斗节点在战斗胜利后才算完成。修改 state，
  // 返回一句给玩家看的说明。默认没有收益，返回空字符串。
  virtual std::string Complete(RunState& state,
                               const GameContent& content) const;

  // 节点完成后从这一章的遗物池里拿出几个遗物，让玩家挑一个。
  // 0 表示不给遗物；1 表示只有一个，直接获得，不用挑。
  // 具体是哪几个由 AdventureRun 随机决定，已经有的遗物不会再出现。
  virtual std::size_t RelicChoiceCount() const;

  // 地图上显示的说明，例如「敌人：纸魅、墨蠹」。名字按 id 从内容表里查，
  // 所以改了敌人或遗物的名字，这里不会对不上。
  virtual std::string Describe(const GameContent& content) const = 0;

  // 写在地图节点方块里的一小行字，比 Describe 短得多：战斗是敌人的名字
  // （「书蠹 ×3、封条」），其它节点是几个字的提示。
  virtual std::string ShortLabel(const GameContent& content) const = 0;

 protected:
  MapNode(NodeInfo info, NodeType type);

 private:
  NodeInfo info_;
  NodeType type_;
};

// 战斗节点：普通战斗、精英战、首领战都是它，区别只在敌人和奖励。
class BattleNode : public MapNode {
 public:
  // type 只能是 kBattle、kElite、kBoss，enemy_ids 不能为空，
  // 否则抛出 std::invalid_argument。
  // relic_choices：胜利后额外从遗物池里给几个遗物供挑选（见
  // RelicChoiceCount），默认不给。gold_reward：胜利后得到的墨锭。
  BattleNode(NodeInfo info, NodeType type, std::vector<std::string> enemy_ids,
             std::size_t relic_choices = 0, int gold_reward = 0);

  // 奖励牌里出现稀有牌的概率：普通战斗低，精英战高，首领战一定是稀有牌。
  static constexpr int kBattleRarePercent = 12;
  static constexpr int kEliteRarePercent = 35;
  static constexpr int kBossRarePercent = 100;

  const std::vector<std::string>& EnemyIds() const override;
  std::size_t RelicChoiceCount() const override;
  int GoldReward() const override;
  int RareCardPercent() const override;
  std::string Describe(const GameContent& content) const override;
  std::string ShortLabel(const GameContent& content) const override;

 private:
  std::vector<std::string> enemy_ids_;
  std::size_t relic_choices_;
  int gold_reward_;
};

// 休整节点：玩家二选一——回复生命上限的一定比例（向下取整，不超过上限），
// 或者精修牌组里的一张牌。Complete() 是「回复生命」那个选项的结算；
// 精修由 AdventureRun::RestUpgrade 处理。
class RestNode : public MapNode {
 public:
  // heal_percent 必须在 1 到 100 之间，否则抛出 std::invalid_argument。
  RestNode(NodeInfo info, int heal_percent);

  NodeInteraction Interaction() const override;
  std::string Complete(RunState& state,
                       const GameContent& content) const override;
  std::string Describe(const GameContent& content) const override;
  std::string ShortLabel(const GameContent& content) const override;

 private:
  int heal_percent_;
};

// 宝箱节点：从遗物池里拿出几个遗物，玩家挑一个带走。
class TreasureNode : public MapNode {
 public:
  // relic_choices 不能为 0，否则抛出 std::invalid_argument。
  TreasureNode(NodeInfo info, std::size_t relic_choices);

  std::size_t RelicChoiceCount() const override;
  std::string Describe(const GameContent& content) const override;
  std::string ShortLabel(const GameContent& content) const override;

 private:
  std::size_t relic_choices_;
};

// 奇遇节点：进入后出现一段文字和几个选项（见 adventure/event.h）。
class EventNode : public MapNode {
 public:
  // event_id 留空表示随机；测试里可以指定一个固定的奇遇。
  explicit EventNode(NodeInfo info, std::string event_id = "");

  NodeInteraction Interaction() const override;
  const std::string& EventId() const override;
  std::string Describe(const GameContent& content) const override;
  std::string ShortLabel(const GameContent& content) const override;

 private:
  std::string event_id_;
};

// 墨坊节点：卖几张牌、几个遗物，还可以花墨锭从牌组里删掉一张牌。
// 卖什么由 AdventureRun 在进入时随机决定。
class ShopNode : public MapNode {
 public:
  explicit ShopNode(NodeInfo info);

  NodeInteraction Interaction() const override;
  std::string Describe(const GameContent& content) const override;
  std::string ShortLabel(const GameContent& content) const override;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_MAP_NODE_H_
