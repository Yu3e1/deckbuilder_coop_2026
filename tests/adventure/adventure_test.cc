// 冒险流程的测试：地图校验、路线分支、战后选牌、遗物池和挑遗物、休整、
// 生命和牌组跨战斗保留。这里用一张固定的小地图，流程的每一步都能写死；
// 随机生成的地图、奇遇、墨坊和多章流程在 campaign_test.cc 里。
#include <algorithm>
#include <set>
#include <stdexcept>

#include "adventure/adventure_map.h"
#include "adventure/adventure_run.h"
#include "adventure/map_node.h"
#include "adventure/run_state.h"
#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "core/relic/relics.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

// 固定的测试地图「旧书阁」的节点 id。
namespace ch1 {
constexpr char kEntrance[] = "f1_entrance";
constexpr char kElite[] = "f2_elite";
constexpr char kRest[] = "f2_rest";
constexpr char kShelf[] = "f2_shelf";
constexpr char kChest[] = "f3_chest";
constexpr char kBoss[] = "f4_boss";
}  // namespace ch1

const GameContent& Content() { return GameContent::Instance(); }

// ---- 搭地图的小工具（测试地图校验时用）----

std::unique_ptr<MapNode> Fight(const std::string& id, Ids next,
                               NodeType type = NodeType::kBattle) {
  return std::unique_ptr<MapNode>(new BattleNode(
      {id, id, 1, {0.0f, 0.0f}, std::move(next)}, type, {PaperWraith::kId}));
}

std::unique_ptr<MapNode> Boss(const std::string& id) {
  return Fight(id, {}, NodeType::kBoss);
}

// 用一组节点创建地图。std::initializer_list 里的元素不能移动，
// 所以用可变参数模板逐个放进 vector。
template <typename... Nodes>
AdventureMap MakeMap(const std::string& start, Nodes... nodes) {
  std::vector<std::unique_ptr<MapNode>> list;
  // 展开参数包：依次执行 list.push_back(std::move(node))。
  const int expand[] = {0, (list.push_back(std::move(nodes)), 0)...};
  static_cast<void>(expand);
  return AdventureMap("测试地图", std::move(list), start);
}

// 带遗物池的测试地图：精英战（给 elite_relics 个遗物）→ 宝箱（给
// chest_relics 个）→ 首领。
AdventureMap RelicMap(std::size_t elite_relics, std::size_t chest_relics,
                      Ids pool, Ids starting = {}) {
  std::vector<std::unique_ptr<MapNode>> list;
  list.push_back(std::unique_ptr<MapNode>(
      new BattleNode({"elite", "精英", 1, {0.0f, 0.0f}, {"chest"}},
                     NodeType::kElite, {PaperWraith::kId}, elite_relics)));
  list.push_back(std::unique_ptr<MapNode>(new TreasureNode(
      {"chest", "宝箱", 2, {1.0f, 0.0f}, {"boss"}}, chest_relics)));
  list.push_back(Boss("boss"));
  return AdventureMap("遗物测试地图", std::move(list), "elite",
                      std::move(starting), std::move(pool));
}

// 固定的测试地图，四层，第 2 层有一次路线分支：
//
//   第 1 层  残页回廊（战斗：纸魅）
//              ├─ 险路 ─ 第 2 层  蠹蚀暗阁（精英：纸魅 + 墨蠹，随机得一个遗物）
//              └─ 缓路 ─ 第 2 层  静墨斋（休整）→ 虫蛀书架（战斗：墨蠹）
//   第 3 层  封存书匣（宝箱：两个遗物选一个）   ← 两条路在这里汇合
//   第 4 层  阁底碑室（首领：无字碑）
//
// 开局自带旧书签，遗物池里有七个遗物。战斗不给墨锭。
const AdventureMap& ChapterOne() {
  static const AdventureMap map = [] {
    std::vector<std::unique_ptr<MapNode>> nodes;
    nodes.push_back(std::unique_ptr<MapNode>(new BattleNode(
        {ch1::kEntrance, "残页回廊", 1, {0.0f, 0.0f}, {ch1::kElite, ch1::kRest}},
        NodeType::kBattle, {PaperWraith::kId})));
    nodes.push_back(std::unique_ptr<MapNode>(
        new BattleNode({ch1::kElite, "蠹蚀暗阁", 2, {1.5f, 1.0f}, {ch1::kChest}},
                       NodeType::kElite, {PaperWraith::kId, InkMoth::kId}, 1)));
    nodes.push_back(std::unique_ptr<MapNode>(new RestNode(
        {ch1::kRest, "静墨斋", 2, {1.0f, -1.0f}, {ch1::kShelf}}, 30)));
    nodes.push_back(std::unique_ptr<MapNode>(
        new BattleNode({ch1::kShelf, "虫蛀书架", 2, {2.0f, -1.0f}, {ch1::kChest}},
                       NodeType::kBattle, {InkMoth::kId})));
    nodes.push_back(std::unique_ptr<MapNode>(new TreasureNode(
        {ch1::kChest, "封存书匣", 3, {3.0f, 0.0f}, {ch1::kBoss}}, 2)));
    nodes.push_back(std::unique_ptr<MapNode>(
        new BattleNode({ch1::kBoss, "阁底碑室", 4, {4.0f, 0.0f}, {}},
                       NodeType::kBoss, {BlankStele::kId})));
    return AdventureMap(
        "旧书阁", std::move(nodes), ch1::kEntrance, {OldBookmark::kId},
        {CinnabarSeal::kId, PaperweightStone::kId, InkDregsVial::kId,
         BrokenBrush::kId, WormeatenPage::kId, EverLamp::kId, BookJacket::kId});
  }();
  return map;
}

// 测试地图遗物池里的遗物（不含开局自带的旧书签）。
const Ids& ChapterPool() { return ChapterOne().relic_pool_ids(); }

// ---- 伪造战斗结果 ----
// 流程测试不需要真的打一场，只需要一份「战斗已经结束」的快照。

BattleSnapshot Won(int hp) {
  BattleSnapshot snapshot;
  snapshot.phase = BattlePhase::kVictory;
  snapshot.players.resize(1);
  snapshot.players[0].hp = hp;
  return snapshot;
}

BattleSnapshot Lost() {
  BattleSnapshot snapshot;
  snapshot.phase = BattlePhase::kDefeat;
  snapshot.players.resize(1);
  return snapshot;
}

// 进入一个战斗节点并打赢，剩 hp 点生命。停在选牌阶段（首领战除外）。
void WinNode(AdventureRun& run, const std::string& node_id, int hp) {
  EXPECT_TRUE(run.EnterNode(node_id));
  EXPECT_TRUE(run.CompleteBattle(Won(hp)));
}

// 在休整节点选「回复生命」。
void RestAt(AdventureRun& run, const std::string& node_id) {
  EXPECT_TRUE(run.EnterNode(node_id));
  EXPECT_TRUE(run.phase() == RunPhase::kResting);
  EXPECT_TRUE(run.RestHeal());
}

// 打开测试地图的宝箱并拿走第 index 个遗物，返回拿到的遗物 id。
std::string OpenChest(AdventureRun& run, std::size_t index = 0) {
  EXPECT_TRUE(run.EnterNode(ch1::kChest));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingRelic);
  const std::string relic_id = run.relic_choices().at(index);
  EXPECT_TRUE(run.ChooseRelic(index));
  return relic_id;
}

// 一场战斗里玩家的牌总数：手牌 + 抽牌堆 + 弃牌堆。
std::size_t CardCount(const PlayerSnapshot& player) {
  return player.hand.size() + static_cast<std::size_t>(player.draw_pile_size) +
         static_cast<std::size_t>(player.discard_pile_size);
}

bool Contains(const Ids& ids, const std::string& id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

bool Mentions(const std::string& text, const std::string& word) {
  return text.find(word) != std::string::npos;
}

// 很笨的打法：能出就出手里第一张能出的牌，打第一个活着的敌人。
// 返回战斗结束时的快照。
BattleSnapshot PlayOut(Battle& battle) {
  battle.Start();
  int commands = 0;
  while (!battle.IsOver() && commands < 5000) {
    const BattleSnapshot s = battle.Snapshot();
    int target = 0;
    for (std::size_t i = 0; i < s.enemies.size(); ++i) {
      if (s.enemies[i].alive) {
        target = static_cast<int>(i);
        break;
      }
    }
    bool played = false;
    for (std::size_t i = 0; i < s.players[0].hand.size(); ++i) {
      const Command command = Command::PlayCard(0, static_cast<int>(i), target);
      if (battle.Validate(command) == RejectReason::kNone) {
        battle.Execute(command);
        played = true;
        break;
      }
    }
    if (!played) {
      battle.Execute(Command::EndTurn(0));
    }
    ++commands;
  }
  return battle.Snapshot();
}

// ---- 固定的测试地图 ----

TEST(TestMap_HasTwoRoutesThatBothEndAtTheBoss) {
  const AdventureMap& map = ChapterOne();
  EXPECT_EQ(map.nodes().size(), 6u);
  EXPECT_EQ(map.start_id(), std::string(ch1::kEntrance));

  const auto routes = map.AllRoutes();
  EXPECT_EQ(routes.size(), 2u);
  // 险路：精英战；缓路：休整后再打一场。
  EXPECT_TRUE(routes[0] ==
              Ids({ch1::kEntrance, ch1::kElite, ch1::kChest, ch1::kBoss}));
  EXPECT_TRUE(routes[1] == Ids({ch1::kEntrance, ch1::kRest, ch1::kShelf,
                                ch1::kChest, ch1::kBoss}));
  for (const Ids& route : routes) {
    EXPECT_TRUE(map.Get(route.back()).type() == NodeType::kBoss);
  }
}

TEST(TestMap_NodesDescribeThemselves) {
  const AdventureMap& map = ChapterOne();

  const MapNode& entrance = map.Get(ch1::kEntrance);
  EXPECT_TRUE(entrance.type() == NodeType::kBattle);
  EXPECT_EQ(entrance.floor(), 1);
  EXPECT_TRUE(entrance.EnemyIds() == Ids({PaperWraith::kId}));
  EXPECT_TRUE(entrance.Interaction() == NodeInteraction::kBattle);
  EXPECT_EQ(entrance.RareCardPercent(), BattleNode::kBattleRarePercent);
  EXPECT_EQ(entrance.GoldReward(), 0);
  EXPECT_EQ(entrance.next_ids().size(), 2u);  // 路线在这里分支

  const MapNode& elite = map.Get(ch1::kElite);
  EXPECT_TRUE(elite.type() == NodeType::kElite);
  EXPECT_EQ(elite.floor(), 2);
  EXPECT_TRUE(elite.EnemyIds() == Ids({PaperWraith::kId, InkMoth::kId}));
  EXPECT_EQ(elite.RelicChoiceCount(), 1u);
  EXPECT_EQ(elite.RareCardPercent(), BattleNode::kEliteRarePercent);
  EXPECT_EQ(elite.Describe(Content()),
            std::string("敌人：纸魅、墨蠹\n奖励：随机一个遗物"));

  const MapNode& rest = map.Get(ch1::kRest);
  EXPECT_TRUE(rest.type() == NodeType::kRest);
  EXPECT_FALSE(rest.HasBattle());
  EXPECT_TRUE(rest.Interaction() == NodeInteraction::kRest);
  EXPECT_EQ(rest.Describe(Content()),
            std::string("回复 30% 生命，或精修一张牌"));

  const MapNode& shelf = map.Get(ch1::kShelf);
  EXPECT_EQ(shelf.floor(), 2);
  EXPECT_TRUE(shelf.EnemyIds() == Ids({InkMoth::kId}));
  EXPECT_EQ(shelf.RelicChoiceCount(), 0u);
  EXPECT_EQ(shelf.Describe(Content()), std::string("敌人：墨蠹"));

  const MapNode& chest = map.Get(ch1::kChest);
  EXPECT_TRUE(chest.type() == NodeType::kTreasure);
  EXPECT_EQ(chest.floor(), 3);
  EXPECT_FALSE(chest.HasBattle());
  EXPECT_TRUE(chest.Interaction() == NodeInteraction::kInstant);
  EXPECT_EQ(chest.RelicChoiceCount(), 2u);
  EXPECT_EQ(chest.Describe(Content()), std::string("2 个遗物选一个"));

  const MapNode& boss = map.Get(ch1::kBoss);
  EXPECT_EQ(boss.floor(), 4);
  EXPECT_TRUE(boss.EnemyIds() == Ids({BlankStele::kId}));
  EXPECT_TRUE(boss.next_ids().empty());
  EXPECT_EQ(boss.RareCardPercent(), BattleNode::kBossRarePercent);

  EXPECT_TRUE(map.starting_relic_ids() == Ids({OldBookmark::kId}));
  EXPECT_EQ(std::string(ToName(NodeType::kElite)), std::string("精英"));
}

// ---- 地图校验 ----

TEST(Map_AcceptsABranchThatMergesAgain) {
  const AdventureMap map =
      MakeMap("a", Fight("a", {"b", "c"}), Fight("b", {"d"}), Fight("c", {"d"}),
              Boss("d"));
  EXPECT_EQ(map.AllRoutes().size(), 2u);
  EXPECT_TRUE(map.Contains("c"));
  EXPECT_FALSE(map.Contains("z"));
  EXPECT_THROW(map.Get("z"), std::out_of_range);
}

TEST(Map_RejectsBrokenDefinitions) {
  // id 重复
  EXPECT_THROW(MakeMap("a", Fight("a", {"b"}), Fight("a", {"b"}), Boss("b")),
               std::invalid_argument);
  // id 为空
  EXPECT_THROW(MakeMap("a", Fight("a", {"b"}), Fight("", {"b"}), Boss("b")),
               std::invalid_argument);
  // 起点不存在
  EXPECT_THROW(MakeMap("start", Fight("a", {"b"}), Boss("b")),
               std::invalid_argument);
  // 后继节点不存在
  EXPECT_THROW(MakeMap("a", Fight("a", {"nowhere"}), Boss("b")),
               std::invalid_argument);
  // 有环：a → b → a
  EXPECT_THROW(
      MakeMap("a", Fight("a", {"b"}), Fight("b", {"a", "c"}), Boss("c")),
      std::invalid_argument);
  // 有走不到的节点
  EXPECT_THROW(MakeMap("a", Fight("a", {"c"}), Fight("b", {"c"}), Boss("c")),
               std::invalid_argument);
  // 两个终点
  EXPECT_THROW(MakeMap("a", Fight("a", {"b", "c"}), Boss("b"), Boss("c")),
               std::invalid_argument);
  // 终点不是首领战
  EXPECT_THROW(MakeMap("a", Fight("a", {"b"}), Fight("b", {})),
               std::invalid_argument);
}

TEST(Map_ChecksTheRelicPool) {
  const Ids three = {CinnabarSeal::kId, PaperweightStone::kId,
                     BrokenBrush::kId};
  // 精英给 1 个、宝箱 2 选 1：到宝箱时池里还剩 2 个，刚好够。
  EXPECT_EQ(RelicMap(1, 2, three).relic_pool_ids().size(), 3u);
  // 到宝箱时只剩 2 个，拿不出 3 个。
  EXPECT_THROW(RelicMap(1, 3, three), std::invalid_argument);
  // 节点要给遗物，但池子是空的。
  EXPECT_THROW(RelicMap(1, 1, {}), std::invalid_argument);
  // 池子里有重复。
  EXPECT_THROW(RelicMap(1, 1, {CinnabarSeal::kId, CinnabarSeal::kId}),
               std::invalid_argument);
  // 开局自带的遗物不能又放进池子。
  EXPECT_THROW(RelicMap(1, 1, three, {BrokenBrush::kId}),
               std::invalid_argument);
  // 不给遗物的地图可以没有遗物池。
  EXPECT_TRUE(
      MakeMap("a", Fight("a", {"b"}), Boss("b")).relic_pool_ids().empty());
}

TEST(Node_RejectsBadArguments) {
  const NodeInfo info = {"n", "节点", 1, {0.0f, 0.0f}, {}};
  EXPECT_THROW(BattleNode(info, NodeType::kRest, {PaperWraith::kId}),
               std::invalid_argument);
  EXPECT_THROW(BattleNode(info, NodeType::kBattle, {}), std::invalid_argument);
  EXPECT_THROW(RestNode(info, 0), std::invalid_argument);
  EXPECT_THROW(RestNode(info, 101), std::invalid_argument);
  EXPECT_THROW(TreasureNode(info, 0), std::invalid_argument);
}

TEST(Node_SameEnemiesAreGroupedInTheDescription) {
  const BattleNode swarm({"n", "节点", 1, {0.0f, 0.0f}, {}}, NodeType::kBattle,
                         {Bookworm::kId, Bookworm::kId, SealStrip::kId,
                          Bookworm::kId},
                         0, 15);
  EXPECT_EQ(swarm.Describe(Content()), std::string("敌人：书蠹 ×3、封条"));
  EXPECT_EQ(swarm.GoldReward(), 15);
  // 地图方块里的那一小行字。
  EXPECT_EQ(swarm.ShortLabel(Content()), std::string("书蠹 ×3、封条"));
  const TreasureNode chest({"c", "宝箱", 1, {0.0f, 0.0f}, {}}, 2);
  EXPECT_EQ(chest.ShortLabel(Content()), std::string("遗物 2 选 1"));
  const RestNode rest({"r", "休整", 1, {0.0f, 0.0f}, {}}, 30);
  EXPECT_EQ(rest.ShortLabel(Content()), std::string("回血或精修"));
  EXPECT_FALSE(EventNode({"e", "岔道", 1, {0.0f, 0.0f}, {}})
                   .ShortLabel(Content())
                   .empty());
  EXPECT_FALSE(
      ShopNode({"s", "墨坊", 1, {0.0f, 0.0f}, {}}).ShortLabel(Content()).empty());
}

// ---- 跨战斗保留的状态 ----

TEST(RunState_StartsWithStarterDeckAndFullHp) {
  const RunState state(Content(), Inkguard::kId);
  EXPECT_EQ(state.character_id(), std::string(Inkguard::kId));
  EXPECT_EQ(state.character_name(), std::string("砚卫"));
  EXPECT_EQ(state.hp(), Inkguard::kMaxHp);
  EXPECT_EQ(state.max_hp(), Inkguard::kMaxHp);
  EXPECT_TRUE(state.deck_ids() == Inkguard().StarterDeckIds());
  EXPECT_TRUE(state.relic_ids().empty());
  EXPECT_THROW(RunState(Content(), "nobody"), std::out_of_range);
}

TEST(RunState_HpStaysBetweenZeroAndMax) {
  RunState state(Content(), Blightscribe::kId);
  state.set_hp(40);
  EXPECT_EQ(state.Heal(10), 10);
  EXPECT_EQ(state.hp(), 50);
  EXPECT_EQ(state.Heal(100), Blightscribe::kMaxHp - 50);  // 只回到上限
  EXPECT_EQ(state.hp(), Blightscribe::kMaxHp);
  EXPECT_EQ(state.Heal(-5), 0);
  EXPECT_EQ(state.hp(), Blightscribe::kMaxHp);
  state.set_hp(999);
  EXPECT_EQ(state.hp(), Blightscribe::kMaxHp);
  state.set_hp(-3);
  EXPECT_EQ(state.hp(), 0);
  EXPECT_FALSE(state.IsAlive());
}

TEST(RunState_RelicsAreNotDuplicatedAndKeepTheirOrder) {
  RunState state(Content(), Inkguard::kId);
  EXPECT_TRUE(state.AddRelic(PaperweightStone::kId));
  EXPECT_TRUE(state.AddRelic(OldBookmark::kId));
  EXPECT_FALSE(state.AddRelic(PaperweightStone::kId));
  EXPECT_TRUE(state.relic_ids() ==
              Ids({PaperweightStone::kId, OldBookmark::kId}));
  EXPECT_TRUE(state.HasRelic(OldBookmark::kId));
  EXPECT_FALSE(state.HasRelic(CinnabarSeal::kId));

  state.AddCard("sweep");
  state.set_hp(33);
  const PlayerSetup setup = state.ToPlayerSetup();
  EXPECT_EQ(setup.character_id, std::string(Inkguard::kId));
  EXPECT_EQ(setup.hp, 33);
  EXPECT_EQ(setup.deck_ids.size(), 11u);
  EXPECT_EQ(setup.deck_ids.back(), std::string("sweep"));
  EXPECT_TRUE(setup.relic_ids == state.relic_ids());
}

// ---- 冒险流程 ----

TEST(Run_StartsOnTheMapWithOnlyTheEntranceAvailable) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_FALSE(run.IsOver());
  EXPECT_TRUE(run.current_node() == nullptr);
  EXPECT_TRUE(run.path().empty());
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({ch1::kEntrance}));
  EXPECT_TRUE(run.reward_choices().empty());
  EXPECT_EQ(run.battles_won(), 0);
  // 开局自带旧书签。
  EXPECT_TRUE(run.state().relic_ids() == Ids({OldBookmark::kId}));
  EXPECT_EQ(run.state().deck_ids().size(), 10u);

  EXPECT_THROW(AdventureRun(Content(), ChapterOne(), "nobody", 1),
               std::out_of_range);
}

TEST(Run_RejectsNodesThatAreNotNext) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  // 不能跳过前面的节点直接打首领，也不能去不存在的节点。
  EXPECT_FALSE(run.EnterNode(ch1::kBoss));
  EXPECT_FALSE(run.EnterNode(ch1::kElite));
  EXPECT_FALSE(run.EnterNode("no_such_node"));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.path().empty());

  EXPECT_TRUE(run.EnterNode(ch1::kEntrance));
  EXPECT_TRUE(run.phase() == RunPhase::kInBattle);
  EXPECT_EQ(run.current_node()->id(), std::string(ch1::kEntrance));
  // 战斗中不能再选节点。
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode(ch1::kElite));
  EXPECT_FALSE(run.EnterNode(ch1::kEntrance));
  EXPECT_TRUE(run.path() == Ids({ch1::kEntrance}));
}

TEST(Run_BattleUsesCurrentDeckRelicsAndHp) {
  AdventureRun run(Content(), ChapterOne(), Blightscribe::kId, 3);
  run.EnterNode(ch1::kEntrance);
  auto battle = run.CreateBattle();
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players.size(), 1u);
  EXPECT_EQ(s.players[0].character_id, std::string(Blightscribe::kId));
  EXPECT_EQ(s.players[0].hp, Blightscribe::kMaxHp);
  EXPECT_EQ(CardCount(s.players[0]), 10u);
  EXPECT_EQ(s.players[0].relics.size(), 1u);
  EXPECT_EQ(s.players[0].relics[0].id, std::string(OldBookmark::kId));
  EXPECT_EQ(s.players[0].hand.size(), 7u);  // 5 张 + 旧书签多抽的 2 张
  EXPECT_EQ(s.enemies.size(), 1u);
  EXPECT_EQ(s.enemies[0].id, std::string(PaperWraith::kId));
  EXPECT_EQ(s.enemies[0].max_hp, PaperWraith::kMaxHp);  // 单人，不放大
}

TEST(Run_CreateBattleOutsideABattleThrows) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  EXPECT_THROW(run.CreateBattle(), std::logic_error);
  WinNode(run, ch1::kEntrance, 60);
  EXPECT_THROW(run.CreateBattle(), std::logic_error);  // 选牌阶段
}

TEST(Run_CompleteBattleNeedsAFinishedBattle) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  // 还没进入战斗。
  EXPECT_FALSE(run.CompleteBattle(Won(50)));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);

  run.EnterNode(ch1::kEntrance);
  // 战斗还在进行中的快照不算数。
  auto battle = run.CreateBattle();
  battle->Start();
  EXPECT_FALSE(run.CompleteBattle(battle->Snapshot()));
  EXPECT_FALSE(run.CompleteBattle(BattleSnapshot()));
  EXPECT_TRUE(run.phase() == RunPhase::kInBattle);
  EXPECT_EQ(run.state().hp(), Inkguard::kMaxHp);
  EXPECT_EQ(run.battles_won(), 0);
}

TEST(Run_VictoryKeepsHpAndOffersThreeDistinctCards) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 7);
  WinNode(run, ch1::kEntrance, 52);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingReward);
  EXPECT_EQ(run.state().hp(), 52);
  EXPECT_EQ(run.battles_won(), 1);
  // 选牌之前不能继续走。
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode(ch1::kElite));

  const Ids choices = run.reward_choices();
  EXPECT_EQ(choices.size(), AdventureRun::kRewardChoices);
  // 奖励牌来自这名角色的专属牌和通用牌，不会出现初始牌和废牌。
  const Ids pool = Content().RewardPoolFor(Inkguard::kId);
  for (const std::string& card_id : choices) {
    EXPECT_TRUE(Contains(pool, card_id));
    const CardRarity rarity = Content().cards().Get(card_id).rarity();
    EXPECT_TRUE(rarity == CardRarity::kCommon || rarity == CardRarity::kRare);
  }
  EXPECT_EQ(std::set<std::string>(choices.begin(), choices.end()).size(), 3u);
}

TEST(Run_ChosenCardJoinsTheDeckForLaterBattles) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 7);
  WinNode(run, ch1::kEntrance, 52);
  const std::string chosen = run.reward_choices()[1];
  EXPECT_TRUE(run.ChooseReward(1));

  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.reward_choices().empty());
  EXPECT_EQ(run.state().deck_ids().size(), 11u);
  EXPECT_EQ(run.state().deck_ids().back(), chosen);
  EXPECT_TRUE(
      Mentions(run.last_message(), Content().cards().Get(chosen).name()));
  // 同一份奖励不能领两次。
  EXPECT_FALSE(run.ChooseReward(0));
  EXPECT_EQ(run.state().deck_ids().size(), 11u);

  // 下一场战斗：牌组多了一张，生命是上一场剩下的。
  EXPECT_TRUE(run.EnterNode(ch1::kElite));
  auto battle = run.CreateBattle();
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(CardCount(s.players[0]), 11u);
  EXPECT_EQ(s.players[0].hp, 52);
  EXPECT_EQ(s.players[0].max_hp, Inkguard::kMaxHp);
  EXPECT_EQ(s.enemies.size(), 2u);
}

TEST(Run_RewardRejectsBadIndexAndWrongPhase) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 7);
  // 还没有奖励可选。
  EXPECT_FALSE(run.ChooseReward(0));
  EXPECT_FALSE(run.SkipReward());

  WinNode(run, ch1::kEntrance, 52);
  EXPECT_FALSE(run.ChooseReward(3));
  EXPECT_FALSE(run.ChooseReward(99));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingReward);
  EXPECT_EQ(run.reward_choices().size(), 3u);
  EXPECT_EQ(run.state().deck_ids().size(), 10u);
}

TEST(Run_SkipRewardLeavesTheDeckUnchanged) {
  AdventureRun run(Content(), ChapterOne(), Blightscribe::kId, 7);
  WinNode(run, ch1::kEntrance, 30);
  EXPECT_TRUE(run.SkipReward());
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.reward_choices().empty());
  EXPECT_TRUE(run.state().deck_ids() == Blightscribe().StarterDeckIds());
  EXPECT_FALSE(run.SkipReward());
}

TEST(Run_BranchOffersBothRoutesAndLocksOutTheOther) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  WinNode(run, ch1::kEntrance, 60);
  run.SkipReward();
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({ch1::kElite, ch1::kRest}));
  EXPECT_TRUE(run.CanEnter(ch1::kElite));
  EXPECT_TRUE(run.CanEnter(ch1::kRest));

  // 选了险路，缓路上的节点就不能再去了。
  WinNode(run, ch1::kElite, 40);
  run.SkipReward();
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({ch1::kChest}));
  EXPECT_FALSE(run.EnterNode(ch1::kRest));
  EXPECT_FALSE(run.EnterNode(ch1::kShelf));
  EXPECT_TRUE(run.HasVisited(ch1::kElite));
  EXPECT_FALSE(run.HasVisited(ch1::kRest));
}

TEST(Run_RestHealsThirtyPercentRoundedDown) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  WinNode(run, ch1::kEntrance, 40);
  run.SkipReward();

  // 休整：进入后先等玩家选，选了「回复生命」才生效，然后回到地图。
  EXPECT_TRUE(run.EnterNode(ch1::kRest));
  EXPECT_TRUE(run.phase() == RunPhase::kResting);
  EXPECT_EQ(run.state().hp(), 40);
  EXPECT_TRUE(run.AvailableNodeIds().empty());  // 没选之前不能往前走
  EXPECT_TRUE(run.RestHeal());
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_EQ(run.state().hp(), 62);  // 75 × 30% = 22.5，向下取整回 22
  EXPECT_TRUE(Mentions(run.last_message(), "22"));
  EXPECT_EQ(run.battles_won(), 1);
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({ch1::kShelf}));
  // 不能反复休整。
  EXPECT_FALSE(run.RestHeal());
  EXPECT_FALSE(run.EnterNode(ch1::kRest));
  EXPECT_EQ(run.state().hp(), 62);
}

TEST(Run_RestCanUpgradeACardInstead) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  // 不在休整节点时不能精修。
  EXPECT_FALSE(run.RestUpgrade(0));
  WinNode(run, ch1::kEntrance, 40);
  run.SkipReward();
  EXPECT_TRUE(run.EnterNode(ch1::kRest));
  // 初始牌组的 10 张牌都能精修。
  EXPECT_EQ(run.UpgradableCardIndices().size(), 10u);
  EXPECT_FALSE(run.RestUpgrade(10));  // 下标越界
  EXPECT_TRUE(run.phase() == RunPhase::kResting);

  EXPECT_EQ(run.state().deck_ids()[0], std::string("brushstroke"));
  EXPECT_TRUE(run.RestUpgrade(0));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_EQ(run.state().deck_ids()[0], std::string("brushstroke+"));
  EXPECT_EQ(run.state().deck_ids().size(), 10u);
  EXPECT_EQ(run.state().hp(), 40);  // 选了精修就不回血
  EXPECT_TRUE(Mentions(run.last_message(), "挥毫+"));
  // 精修过的牌不能再精修；一次休整只能做一件事。
  EXPECT_EQ(run.UpgradableCardIndices().size(), 9u);
  EXPECT_FALSE(run.RestUpgrade(1));
  EXPECT_FALSE(run.RestHeal());

  // 下一场战斗里这张牌是精修版：伤害 7。
  EXPECT_TRUE(run.EnterNode(ch1::kShelf));
  auto battle = run.CreateBattle();
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  int upgraded_in_hand = 0;
  for (const CardSnapshot& card : s.players[0].hand) {
    if (card.id == "brushstroke+") {
      ++upgraded_in_hand;
      EXPECT_TRUE(card.upgraded);
      EXPECT_EQ(card.name, std::string("挥毫+"));
      EXPECT_EQ(card.description, std::string("造成 7 点伤害"));
    }
  }
  EXPECT_TRUE(upgraded_in_hand <= 1);
  EXPECT_EQ(CardCount(s.players[0]), 10u);
}

TEST(Run_RestDoesNotHealAboveMax) {
  AdventureRun run(Content(), ChapterOne(), Blightscribe::kId, 1);
  WinNode(run, ch1::kEntrance, 60);
  run.SkipReward();
  RestAt(run, ch1::kRest);
  EXPECT_EQ(run.state().hp(), Blightscribe::kMaxHp);  // 60 + 21 超过 72

  AdventureRun full(Content(), ChapterOne(), Blightscribe::kId, 1);
  WinNode(full, ch1::kEntrance, Blightscribe::kMaxHp);
  full.SkipReward();
  RestAt(full, ch1::kRest);
  EXPECT_EQ(full.state().hp(), Blightscribe::kMaxHp);
  EXPECT_TRUE(Mentions(full.last_message(), "生命已满"));
}

TEST(Run_DangerousRouteCollectsThreeRelics) {
  AdventureRun run(Content(), ChapterOne(), Blightscribe::kId, 1);
  WinNode(run, ch1::kEntrance, 50);
  EXPECT_TRUE(run.last_message().empty());  // 普通战斗没有额外奖励
  run.SkipReward();

  // 精英战胜利：先随机拿到一个遗物（不用挑），然后照常选牌。
  WinNode(run, ch1::kElite, 35);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingReward);
  EXPECT_TRUE(run.relic_choices().empty());
  EXPECT_EQ(run.state().relic_ids().size(), 2u);
  const std::string elite_relic = run.state().relic_ids()[1];
  EXPECT_TRUE(Contains(ChapterPool(), elite_relic));
  EXPECT_TRUE(
      Mentions(run.last_message(), Content().CreateRelic(elite_relic)->name()));
  run.ChooseReward(0);

  // 宝箱：拿出两个还没有的遗物，挑一个。
  EXPECT_TRUE(run.EnterNode(ch1::kChest));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingRelic);
  const Ids offered = run.relic_choices();
  EXPECT_EQ(offered.size(), 2u);
  EXPECT_TRUE(offered[0] != offered[1]);
  for (const std::string& relic_id : offered) {
    EXPECT_TRUE(Contains(ChapterPool(), relic_id));
    EXPECT_FALSE(run.state().HasRelic(relic_id));  // 不会给已经有的
  }
  // 没挑之前不能往前走。
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode(ch1::kBoss));
  EXPECT_TRUE(run.ChooseRelic(1));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.relic_choices().empty());
  EXPECT_TRUE(
      Mentions(run.last_message(), Content().CreateRelic(offered[1])->name()));
  // 遗物按获得顺序排列，这也是战斗中的触发顺序。没挑的那个没有拿到。
  EXPECT_TRUE(run.state().relic_ids() ==
              Ids({OldBookmark::kId, elite_relic, offered[1]}));
  EXPECT_FALSE(run.state().HasRelic(offered[0]));

  // 首领战带着三个遗物和 11 张牌。
  EXPECT_TRUE(run.EnterNode(ch1::kBoss));
  auto battle = run.CreateBattle();
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].relics.size(), 3u);
  EXPECT_EQ(s.players[0].relics[2].id, offered[1]);
  EXPECT_EQ(s.players[0].hp, 35);
  EXPECT_EQ(CardCount(s.players[0]), 11u);
  EXPECT_EQ(s.enemies[0].id, std::string(BlankStele::kId));
}

TEST(Run_GentleRouteEndsWithTwoRelics) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  WinNode(run, ch1::kEntrance, 50);
  run.SkipReward();
  RestAt(run, ch1::kRest);
  WinNode(run, ch1::kShelf, 66);
  EXPECT_TRUE(run.last_message().empty());  // 缓路的战斗不给遗物
  run.SkipReward();
  EXPECT_EQ(run.state().relic_ids().size(), 1u);
  const std::string chest_relic = OpenChest(run);
  EXPECT_TRUE(run.state().relic_ids() == Ids({OldBookmark::kId, chest_relic}));
  EXPECT_TRUE(run.path() ==
              Ids({ch1::kEntrance, ch1::kRest, ch1::kShelf, ch1::kChest}));
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({ch1::kBoss}));
}

TEST(Run_RelicChoiceRejectsBadIndexAndWrongPhase) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 5);
  EXPECT_FALSE(run.ChooseRelic(0));  // 还在地图上
  WinNode(run, ch1::kEntrance, 50);
  EXPECT_FALSE(run.ChooseRelic(0));  // 在选牌
  run.SkipReward();
  WinNode(run, ch1::kElite, 40);
  run.SkipReward();

  EXPECT_TRUE(run.EnterNode(ch1::kChest));
  const Ids relics_before = run.state().relic_ids();
  EXPECT_FALSE(run.ChooseRelic(2));
  EXPECT_FALSE(run.ChooseReward(0));  // 宝箱不给牌
  EXPECT_FALSE(run.SkipReward());     // 遗物不能不拿
  EXPECT_THROW(run.CreateBattle(), std::logic_error);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingRelic);
  EXPECT_TRUE(run.state().relic_ids() == relics_before);

  EXPECT_TRUE(run.ChooseRelic(0));
  EXPECT_FALSE(run.ChooseRelic(0));  // 只能拿一个
  EXPECT_EQ(run.state().relic_ids().size(), relics_before.size() + 1);
  // 宝箱不是战斗：挑完直接回到地图，不选牌。
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.reward_choices().empty());
}

TEST(Run_BattleThatOffersSeveralRelicsAsksBeforeTheCardReward) {
  // 第一章没有这种节点，用测试地图：精英战给 2 个遗物挑。
  const AdventureMap map = RelicMap(
      2, 1, {CinnabarSeal::kId, PaperweightStone::kId, BrokenBrush::kId});
  AdventureRun run(Content(), map, Inkguard::kId, 3);
  WinNode(run, "elite", 50);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingRelic);
  EXPECT_EQ(run.relic_choices().size(), 2u);
  EXPECT_TRUE(run.reward_choices().empty());
  const std::string picked = run.relic_choices()[0];
  EXPECT_TRUE(run.ChooseRelic(0));
  // 战斗节点：挑完遗物接着选牌。
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingReward);
  EXPECT_EQ(run.reward_choices().size(), 3u);
  EXPECT_TRUE(run.SkipReward());

  // 宝箱只给 1 个：直接获得，不用挑，而且不是已经有的那个。
  EXPECT_TRUE(run.EnterNode("chest"));
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_EQ(run.state().relic_ids().size(), 2u);
  EXPECT_TRUE(run.state().relic_ids()[0] == picked);
  EXPECT_TRUE(run.state().relic_ids()[1] != picked);
  EXPECT_TRUE(Mentions(run.last_message(), "获得遗物"));
}

TEST(Run_BossVictoryEndsTheRunWithoutAReward) {
  AdventureRun run(Content(), ChapterOne(), Inkguard::kId, 1);
  WinNode(run, ch1::kEntrance, 60);
  run.ChooseReward(0);
  WinNode(run, ch1::kElite, 45);
  run.ChooseReward(0);
  OpenChest(run);
  WinNode(run, ch1::kBoss, 12);

  EXPECT_TRUE(run.phase() == RunPhase::kVictory);
  EXPECT_TRUE(run.IsOver());
  EXPECT_TRUE(run.reward_choices().empty());
  EXPECT_TRUE(run.relic_choices().empty());
  EXPECT_EQ(run.state().relic_ids().size(), 3u);
  EXPECT_EQ(run.state().hp(), 12);
  EXPECT_EQ(run.battles_won(), 3);
  EXPECT_EQ(run.state().deck_ids().size(), 12u);
  EXPECT_TRUE(run.path() == ChapterOne().AllRoutes()[0]);
  // 结束之后什么都不能做。
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode(ch1::kBoss));
  EXPECT_FALSE(run.ChooseReward(0));
  EXPECT_FALSE(run.ChooseRelic(0));
  EXPECT_FALSE(run.CompleteBattle(Won(70)));
  EXPECT_EQ(run.state().hp(), 12);
}

TEST(Run_DefeatEndsTheRun) {
  AdventureRun run(Content(), ChapterOne(), Blightscribe::kId, 1);
  WinNode(run, ch1::kEntrance, 20);
  run.SkipReward();
  EXPECT_TRUE(run.EnterNode(ch1::kElite));
  EXPECT_TRUE(run.CompleteBattle(Lost()));

  EXPECT_TRUE(run.phase() == RunPhase::kDefeat);
  EXPECT_TRUE(run.IsOver());
  EXPECT_EQ(run.state().hp(), 0);
  EXPECT_EQ(run.battles_won(), 1);
  // 输掉的精英战不给遗物，也不给牌。
  EXPECT_TRUE(run.state().relic_ids() == Ids({OldBookmark::kId}));
  EXPECT_TRUE(run.reward_choices().empty());
  EXPECT_TRUE(Mentions(run.last_message(), "蠹蚀暗阁"));
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode(ch1::kChest));
  EXPECT_FALSE(run.SkipReward());
  EXPECT_THROW(run.CreateBattle(), std::logic_error);
}

// ---- 随机性 ----

TEST(Run_SameSeedGivesSameRewardsAndSameBattles) {
  AdventureRun first(Content(), ChapterOne(), Inkguard::kId, 2024);
  AdventureRun second(Content(), ChapterOne(), Inkguard::kId, 2024);
  for (AdventureRun* run : {&first, &second}) {
    run->EnterNode(ch1::kEntrance);
  }
  auto battle_a = first.CreateBattle();
  auto battle_b = second.CreateBattle();
  const BattleSnapshot end_a = PlayOut(*battle_a);
  const BattleSnapshot end_b = PlayOut(*battle_b);
  EXPECT_EQ(LogText(*battle_a), LogText(*battle_b));
  EXPECT_EQ(end_a.players[0].hp, end_b.players[0].hp);

  first.CompleteBattle(Won(50));
  second.CompleteBattle(Won(50));
  EXPECT_TRUE(first.reward_choices() == second.reward_choices());
  first.ChooseReward(0);
  second.ChooseReward(0);
  WinNode(first, ch1::kElite, 30);
  WinNode(second, ch1::kElite, 30);
  EXPECT_TRUE(first.reward_choices() == second.reward_choices());
  // 遗物也一样：精英战给的同一个，宝箱拿出的同样两个。
  EXPECT_TRUE(first.state().relic_ids() == second.state().relic_ids());
  first.SkipReward();
  second.SkipReward();
  first.EnterNode(ch1::kChest);
  second.EnterNode(ch1::kChest);
  EXPECT_EQ(first.relic_choices().size(), 2u);
  EXPECT_TRUE(first.relic_choices() == second.relic_choices());
}

TEST(Run_RewardsVaryWithSeedAndCoverTheWholePool) {
  for (const std::string& character_id : Content().character_ids()) {
    const Ids pool = Content().RewardPoolFor(character_id);
    EXPECT_EQ(pool.size(), 28u);  // 17 张角色奖励牌 + 11 张通用牌
    std::set<std::string> seen_cards;
    std::set<Ids> seen_offers;
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
      AdventureRun run(Content(), ChapterOne(), character_id, seed);
      WinNode(run, ch1::kEntrance, 40);
      const Ids choices = run.reward_choices();
      EXPECT_EQ(choices.size(), 3u);
      EXPECT_EQ(std::set<std::string>(choices.begin(), choices.end()).size(),
                3u);
      for (const std::string& card_id : choices) {
        EXPECT_TRUE(Contains(pool, card_id));
        seen_cards.insert(card_id);
      }
      seen_offers.insert(choices);
    }
    // 牌池里每张牌都有机会出现，而且不是每次都给同样的三张。
    EXPECT_EQ(seen_cards.size(), pool.size());
    EXPECT_TRUE(seen_offers.size() > 10u);
  }
}

TEST(Run_RelicsVaryWithSeedAndCoverTheWholePool) {
  std::set<std::string> from_elite;
  std::set<std::string> from_chest;
  std::set<Ids> chest_offers;
  for (std::uint32_t seed = 1; seed <= 200; ++seed) {
    AdventureRun run(Content(), ChapterOne(), Inkguard::kId, seed);
    WinNode(run, ch1::kEntrance, 60);
    run.SkipReward();
    WinNode(run, ch1::kElite, 40);
    run.SkipReward();
    const std::string elite_relic = run.state().relic_ids().back();
    from_elite.insert(elite_relic);

    run.EnterNode(ch1::kChest);
    const Ids offered = run.relic_choices();
    EXPECT_EQ(offered.size(), 2u);
    EXPECT_TRUE(offered[0] != offered[1]);
    for (const std::string& relic_id : offered) {
      // 宝箱不会拿出旧书签，也不会拿出精英战刚给的那个。
      EXPECT_TRUE(Contains(ChapterPool(), relic_id));
      EXPECT_TRUE(relic_id != elite_relic);
      from_chest.insert(relic_id);
    }
    chest_offers.insert(offered);
  }
  // 池子里的每个遗物在两个地方都有机会出现，组合也不是固定的。
  EXPECT_EQ(from_elite.size(), ChapterPool().size());
  EXPECT_EQ(from_chest.size(), ChapterPool().size());
  EXPECT_TRUE(chest_offers.size() > 10u);
}

// ---- 整章 ----

// 用笨打法真的把整张测试地图打一遍：两名角色各走两条路线。目的不是测强度，而是
// 保证地图、选牌和正式战斗接在一起不会卡死，并且生命确实跨战斗保留。
TEST(Run_WholeChapterPlaysToAnEndOnBothRoutes) {
  const auto routes = ChapterOne().AllRoutes();
  for (const std::string& character_id : Content().character_ids()) {
    for (const Ids& route : routes) {
      AdventureRun run(Content(), ChapterOne(), character_id, 77);
      for (const std::string& node_id : route) {
        if (run.IsOver()) {
          break;
        }
        const int hp_before = run.state().hp();
        EXPECT_TRUE(run.EnterNode(node_id));
        if (run.phase() == RunPhase::kChoosingRelic) {
          EXPECT_TRUE(run.ChooseRelic(0));
        }
        if (run.phase() == RunPhase::kResting) {
          EXPECT_TRUE(run.RestHeal());
        }
        if (run.phase() != RunPhase::kInBattle) {
          EXPECT_TRUE(run.state().hp() >= hp_before);  // 休整、宝箱不掉血
          continue;
        }
        auto battle = run.CreateBattle();
        EXPECT_EQ(battle->Snapshot().players[0].hp, hp_before);
        const BattleSnapshot end = PlayOut(*battle);
        EXPECT_TRUE(battle->IsOver());
        EXPECT_TRUE(run.CompleteBattle(end));
        if (end.phase == BattlePhase::kVictory) {
          EXPECT_EQ(run.state().hp(), end.players[0].hp);
        }
        if (run.phase() == RunPhase::kChoosingReward) {
          EXPECT_TRUE(run.ChooseReward(0));
        }
      }
      EXPECT_TRUE(run.IsOver());
      if (run.phase() == RunPhase::kVictory) {
        EXPECT_TRUE(run.path() == route);
        EXPECT_TRUE(run.state().IsAlive());
      } else {
        EXPECT_EQ(run.state().hp(), 0);
      }
    }
  }
}

}  // namespace
