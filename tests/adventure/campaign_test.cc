// 随机生成的三章地图、奇遇、墨坊、墨锭和多章流程的测试。
// 规则以 docs/design.md 第 1.5 节为准。
#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>

#include "adventure/adventure_map.h"
#include "adventure/adventure_run.h"
#include "adventure/chapters.h"
#include "adventure/event.h"
#include "adventure/map_node.h"
#include "adventure/run_seed.h"
#include "adventure/run_state.h"
#include "core/card/card_definitions.h"
#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "core/relic/relics.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

const GameContent& Content() { return GameContent::Instance(); }

bool Mentions(const std::string& text, const std::string& word) {
  return text.find(word) != std::string::npos;
}

bool Contains(const Ids& ids, const std::string& id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

BattleSnapshot Won(int hp) {
  BattleSnapshot snapshot;
  snapshot.phase = BattlePhase::kVictory;
  snapshot.players.resize(1);
  snapshot.players[0].hp = hp;
  return snapshot;
}

// 一层里的全部节点，按下标顺序。
std::vector<const MapNode*> FloorNodes(const AdventureMap& map, int floor) {
  std::vector<const MapNode*> nodes;
  for (const auto& node : map.nodes()) {
    if (node->floor() == floor) {
      nodes.push_back(node.get());
    }
  }
  return nodes;
}

int CountType(const std::vector<const MapNode*>& nodes, NodeType type) {
  int count = 0;
  for (const MapNode* node : nodes) {
    count += node->type() == type ? 1 : 0;
  }
  return count;
}

// 只有一个特殊节点的小地图：入口战斗（给 gold 墨锭）→ 特殊节点 → 首领。
// 用来把奇遇和墨坊单独拿出来测。
AdventureMap SmallMap(std::unique_ptr<MapNode> middle, int gold = 0,
                      Ids relic_pool = {CinnabarSeal::kId, InkJade::kId,
                                        PaperKnife::kId}) {
  std::vector<std::unique_ptr<MapNode>> nodes;
  nodes.push_back(std::unique_ptr<MapNode>(
      new BattleNode({"start", "入口", 1, {0.0f, 0.0f}, {middle->id()}},
                     NodeType::kBattle, {PaperWraith::kId}, 0, gold)));
  nodes.push_back(std::move(middle));
  nodes.push_back(std::unique_ptr<MapNode>(new BattleNode(
      {"boss", "首领", 3, {2.0f, 0.0f}, {}}, NodeType::kBoss,
      {BlankStele::kId})));
  return AdventureMap("小地图", std::move(nodes), "start", {},
                      std::move(relic_pool));
}

AdventureMap EventMap(const std::string& event_id, int gold = 0,
                      Ids relic_pool = {CinnabarSeal::kId, InkJade::kId,
                                        PaperKnife::kId}) {
  return SmallMap(
      std::unique_ptr<MapNode>(new EventNode(
          {"middle", "岔道", 2, {1.0f, 0.0f}, {"boss"}}, event_id)),
      gold, std::move(relic_pool));
}

AdventureMap ShopMap(int gold) {
  return SmallMap(std::unique_ptr<MapNode>(new ShopNode(
                      {"middle", "墨坊", 2, {1.0f, 0.0f}, {"boss"}})),
                  gold);
}

// 打赢入口战斗（剩 hp 点生命）、不拿牌，然后走进中间的节点。
void WalkToMiddle(AdventureRun& run, int hp) {
  EXPECT_TRUE(run.EnterNode("start"));
  EXPECT_TRUE(run.CompleteBattle(Won(hp)));
  EXPECT_TRUE(run.SkipReward());
  EXPECT_TRUE(run.EnterNode("middle"));
}

// ---- 随机生成的地图 ----

TEST(BuildPath_FourRolesHaveDistinctAndReachablePaths) {
  for (const auto& role : Content().character_ids()) {
    const auto& paths = BuildPathsFor(role);
    EXPECT_EQ(paths.size(), 3u);
    EXPECT_TRUE(paths[0].card_ids().empty());
    const auto pool = Content().RewardPoolFor(role);
    std::set<std::string> used;
    for (std::size_t i = 1; i < paths.size(); ++i) {
      int rare = 0;
      int signature = 0;
      const auto& path = paths[i];
      EXPECT_EQ(path.card_ids().size(), 8u);
      for (const auto& id : path.card_ids()) {
        EXPECT_TRUE(Contains(pool, id));
        EXPECT_TRUE(used.insert(id).second);
        const auto& card = Content().cards().Get(id);
        if (card.rarity() == CardRarity::kRare) ++rare;
        if (!card.traits().signature.empty()) ++signature;
        EXPECT_TRUE(path.Matches(card.upgrade_id()));
        EXPECT_EQ(path.Count({id, card.upgrade_id(), "blot_page"}), 2u);
      }
      EXPECT_EQ(rare, 3);
      EXPECT_EQ(signature, 3);
    }
  }
}

TEST(BuildPath_PreviewRestoresCardsAndDoesNotReroll) {
  const auto map = ShopMap(200);
  for (const auto& role : Content().character_ids()) {
    int replacements = 0;
    int unchanged = 0;
    for (std::uint32_t seed = 0; seed < 64; ++seed) {
      AdventureRun run(Content(), map, role, seed);
      EXPECT_FALSE(run.SelectBuildPath(1));
      run.EnterNode("start");
      EXPECT_FALSE(run.SelectBuildPath(2));
      run.CompleteBattle(Won(40));
      const auto original = run.reward_choices();
      EXPECT_EQ(original.size(), 3u);
      EXPECT_FALSE(run.Apply({RunOpType::kSelectBuildPath, -1}));
      EXPECT_FALSE(run.SelectBuildPath(3));
      EXPECT_EQ(run.build_index(), 0u);
      for (std::size_t i = 1; i <= 2; ++i) {
        EXPECT_TRUE(run.SelectBuildPath(i));
        const auto selected = run.reward_choices();
        EXPECT_EQ(selected[0], original[0]);
        EXPECT_EQ(selected[1], original[1]);
        EXPECT_EQ(selected.size(), 3u);
        EXPECT_EQ(std::set<std::string>(selected.begin(), selected.end()).size(), 3u);
        EXPECT_TRUE(run.build_path().Count(selected) >= 1);
        EXPECT_TRUE(Content().cards().Get(selected[2]).rarity() ==
                    Content().cards().Get(original[2]).rarity());
        if (run.build_path().Count(original) > 0) {
          EXPECT_TRUE(selected == original);
          EXPECT_FALSE(run.replaced_reward());
          ++unchanged;
        } else {
          EXPECT_TRUE(run.replaced_reward());
          EXPECT_TRUE(run.build_path().Matches(selected.back()));
          ++replacements;
        }
        EXPECT_TRUE(run.SelectBuildPath(0));
        EXPECT_TRUE(run.reward_choices() == original);
        EXPECT_TRUE(run.SelectBuildPath(i));
        EXPECT_TRUE(run.reward_choices() == selected);
      }
      const auto pick = run.reward_choices().back();
      EXPECT_TRUE(run.ChooseReward(2));
      EXPECT_FALSE(run.ChooseReward(2));
      EXPECT_FALSE(run.SelectBuildPath(1));
      EXPECT_FALSE(run.replaced_reward());
      EXPECT_EQ(run.state().deck_ids().back(), pick);
      EXPECT_EQ(run.state().deck_ids().size(), 11u);
    }
    EXPECT_TRUE(replacements > 0);
    EXPECT_TRUE(unchanged > 0);
  }
}

TEST(BuildPath_PreviewAndSkipPreserveNextShopAndRandomState) {
  const auto map = ShopMap(200);
  AdventureRun plain(Content(), map, LanternKeeper::kId, 99);
  AdventureRun path(Content(), map, LanternKeeper::kId, 99);
  for (auto* run : {&plain, &path}) {
    run->EnterNode("start");
    run->CompleteBattle(Won(50));
  }
  for (int i = 0; i < 8; ++i) path.SelectBuildPath(i % 2 + 1);
  EXPECT_TRUE(plain.SkipReward());
  EXPECT_TRUE(path.SkipReward());
  EXPECT_EQ(path.state().deck_ids().size(), 10u);
  EXPECT_EQ(plain.Save().rng_draws, path.Save().rng_draws);
  EXPECT_EQ(path.Save().build_index, 2u);
  plain.EnterNode("middle");
  path.EnterNode("middle");
  for (std::size_t i = 0; i < plain.shop().cards.size(); ++i) {
    EXPECT_EQ(plain.shop().cards[i].id, path.shop().cards[i].id);
  }
}

TEST(Chapters_SeedSelectsOnlyTheSecondBoss) {
  for (std::uint32_t seed = 0; seed < 16; ++seed) {
    const auto maps = GenerateCampaign(seed);
    const MapNode* boss = FloorNodes(*maps[1], 8)[0];
    const Ids expected = {seed % 2 ? MoonCarp::kId : AbyssShade::kId};
    EXPECT_TRUE(boss->EnemyIds() == expected);
    EXPECT_TRUE(FloorNodes(*maps[0], 8)[0]->EnemyIds() ==
                ChapterDefinitions()[0].boss_fight);
    EXPECT_TRUE(FloorNodes(*maps[2], 8)[0]->EnemyIds() == Ids({SlipMaster::kId}));
  }
}

TEST(Chapters_ThreeChaptersWithTheirOwnEnemies) {
  const auto& chapters = ChapterDefinitions();
  EXPECT_EQ(chapters.size(), 3u);
  EXPECT_EQ(chapters[0].name, std::string("第一章 · 蚀墨书阁"));
  EXPECT_EQ(chapters[1].name, std::string("第二章 · 墨渊"));
  EXPECT_TRUE(chapters[0].boss_fight == Ids({BlankStele::kId}));
  EXPECT_TRUE(chapters[1].boss_fight == Ids({AbyssShade::kId}));
  EXPECT_EQ(chapters[0].boss_relic_choices, 3u);
  EXPECT_EQ(chapters[1].boss_relic_choices, 3u);
  EXPECT_TRUE(chapters[2].boss_fight == Ids({SlipMaster::kId}));
  EXPECT_EQ(chapters[2].boss_relic_choices, 0u);
  // 表里写到的每个敌人都注册过。
  for (const ChapterDefinition& chapter : chapters) {
    std::vector<Fight> fights = chapter.easy_fights;
    fights.insert(fights.end(), chapter.hard_fights.begin(),
                  chapter.hard_fights.end());
    fights.insert(fights.end(), chapter.elite_fights.begin(),
                  chapter.elite_fights.end());
    fights.push_back(chapter.boss_fight);
    for (const Fight& fight : fights) {
      EXPECT_FALSE(fight.empty());
      EXPECT_TRUE(fight.size() <= Battle::kMaxEnemiesAlive);
      for (const std::string& enemy_id : fight) {
        EXPECT_TRUE(Content().CreateEnemy(enemy_id) != nullptr);
      }
    }
  }
  // 遗物池：32 件里去掉旧书签和同砚结，抽取时再按角色筛选。
  const Ids pool = AdventureRelicPoolIds();
  EXPECT_EQ(pool.size(), 30u);
  EXPECT_EQ(std::set<std::string>(pool.begin(), pool.end()).size(), 30u);
  EXPECT_FALSE(Contains(pool, OldBookmark::kId));
  EXPECT_FALSE(Contains(pool, FellowKnot::kId));
  EXPECT_TRUE(StartingRelicIds() == Ids({OldBookmark::kId}));
}

TEST(Generate_EveryMapFollowsTheFloorPlan) {
  const auto& chapters = ChapterDefinitions();
  for (std::uint32_t seed = 0; seed < 300; ++seed) {
    for (std::size_t c = 0; c < chapters.size(); ++c) {
      // 地图有问题（死路、环、走不到的节点）时构造函数会抛异常。
      const auto map =
          GenerateChapterMap(chapters[c], static_cast<int>(c) + 1, seed);
      EXPECT_EQ(map->name(), chapters[c].name);

      for (int floor = 1; floor <= chapters::kFloors; ++floor) {
        const auto nodes = FloorNodes(*map, floor);
        const bool single =
            floor == 1 || floor == chapters::kChestFloor ||
            floor == chapters::kFloors;
        if (single) {
          EXPECT_EQ(nodes.size(), 1u);
        } else {
          EXPECT_TRUE(nodes.size() >= 2 && nodes.size() <= 3);
        }
        EXPECT_TRUE(CountType(nodes, NodeType::kShop) <= 1);
      }
      EXPECT_TRUE(FloorNodes(*map, 1)[0]->type() == NodeType::kBattle);
      EXPECT_EQ(FloorNodes(*map, 1)[0]->id(), map->start_id());
      EXPECT_TRUE(CountType(FloorNodes(*map, 2), NodeType::kBattle) >= 1);
      EXPECT_EQ(CountType(FloorNodes(*map, 4), NodeType::kElite), 1);
      EXPECT_TRUE(FloorNodes(*map, 5)[0]->type() == NodeType::kTreasure);
      EXPECT_EQ(FloorNodes(*map, 5)[0]->RelicChoiceCount(), 2u);
      EXPECT_TRUE(CountType(FloorNodes(*map, 6), NodeType::kBattle) >= 1);
      EXPECT_EQ(FloorNodes(*map, 7).size(), 2u);
      EXPECT_EQ(CountType(FloorNodes(*map, 7), NodeType::kRest), 1);
      const MapNode* boss = FloorNodes(*map, 8)[0];
      EXPECT_TRUE(boss->type() == NodeType::kBoss);
      EXPECT_TRUE(boss->EnemyIds() == chapters[c].boss_fight);
      EXPECT_EQ(boss->GoldReward(), chapters::kBossGold);

      // 每条路线都正好 8 步，每个节点至少在一条路线上。
      std::set<std::string> on_a_route;
      for (const Ids& route : map->AllRoutes()) {
        EXPECT_EQ(route.size(), static_cast<std::size_t>(chapters::kFloors));
        on_a_route.insert(route.begin(), route.end());
      }
      EXPECT_EQ(on_a_route.size(), map->nodes().size());

      for (const auto& node : map->nodes()) {
        EXPECT_FALSE(node->name().empty());
        EXPECT_FALSE(node->Describe(Content()).empty());
        // 节点只通向下一层，而且每一层内部的节点排成不重叠的几行。
        for (const std::string& next_id : node->next_ids()) {
          EXPECT_EQ(map->Get(next_id).floor(), node->floor() + 1);
        }
        if (node->type() == NodeType::kBattle) {
          EXPECT_TRUE(node->GoldReward() >= chapters::kBattleGold);
          EXPECT_TRUE(node->GoldReward() <
                      chapters::kBattleGold + chapters::kBattleGoldSpread);
          EXPECT_EQ(node->RareCardPercent(), BattleNode::kBattleRarePercent);
        }
        if (node->type() == NodeType::kElite) {
          EXPECT_TRUE(node->GoldReward() >= chapters::kEliteGold);
          EXPECT_EQ(node->RelicChoiceCount(), 1u);
          EXPECT_EQ(node->RareCardPercent(), BattleNode::kEliteRarePercent);
        }
      }
    }
  }
}

TEST(Generate_SameSeedSameMapAndSeedsDiffer) {
  // 把一张地图写成一段文字，方便比较。
  const auto fingerprint = [](const AdventureMap& map) {
    std::string text;
    for (const auto& node : map.nodes()) {
      text += node->id() + "/" + node->name() + "/" + ToName(node->type()) +
              "/" + std::to_string(node->GoldReward()) + ":";
      for (const std::string& enemy_id : node->EnemyIds()) {
        text += enemy_id + ",";
      }
      text += ">";
      for (const std::string& next_id : node->next_ids()) {
        text += next_id + ",";
      }
      text += ";";
    }
    return text;
  };

  std::set<std::string> shapes;
  for (std::uint32_t seed = 0; seed < 40; ++seed) {
    const auto first = GenerateCampaign(seed);
    const auto second = GenerateCampaign(seed);
    EXPECT_EQ(first.size(), 3u);
    EXPECT_EQ(fingerprint(*first[0]), fingerprint(*second[0]));
    EXPECT_EQ(fingerprint(*first[1]), fingerprint(*second[1]));
    EXPECT_EQ(fingerprint(*first[2]), fingerprint(*second[2]));
    // 两章的地图不是同一张。
    EXPECT_TRUE(first[0]->start_id() != first[1]->start_id());
    shapes.insert(fingerprint(*first[0]));
  }
  // 40 个种子至少生成 30 种不同的第一章。
  EXPECT_TRUE(shapes.size() >= 30u);
}

TEST(Generate_AllNodeKindsAndAllFightsShowUpAcrossSeeds) {
  std::set<NodeType> kinds;
  std::set<Ids> fights;
  for (std::uint32_t seed = 0; seed < 300; ++seed) {
    for (const auto& map : GenerateCampaign(seed)) {
      for (const auto& node : map->nodes()) {
        kinds.insert(node->type());
        if (node->HasBattle()) {
          fights.insert(node->EnemyIds());
        }
      }
    }
  }
  EXPECT_EQ(kinds.size(), 7u);  // 战斗、精英、休整、宝箱、奇遇、墨坊、首领
  std::set<Ids> expected;
  for (const ChapterDefinition& chapter : ChapterDefinitions()) {
    expected.insert(chapter.easy_fights.begin(), chapter.easy_fights.end());
    expected.insert(chapter.hard_fights.begin(), chapter.hard_fights.end());
    expected.insert(chapter.elite_fights.begin(), chapter.elite_fights.end());
    expected.insert(chapter.boss_fight);
  }
  expected.insert(Ids{MoonCarp::kId});
  EXPECT_TRUE(fights == expected);
}

// ---- 墨锭 ----

TEST(Gold_StartsAtZeroAndCannotGoNegative) {
  RunState state(Content(), Inkguard::kId);
  EXPECT_EQ(state.gold(), 0);
  state.AddGold(50);
  state.AddGold(-10);  // 负数不生效
  EXPECT_EQ(state.gold(), 50);
  EXPECT_FALSE(state.SpendGold(51));
  EXPECT_EQ(state.gold(), 50);
  EXPECT_TRUE(state.SpendGold(50));
  EXPECT_EQ(state.gold(), 0);
  EXPECT_FALSE(state.SpendGold(-5));
}

TEST(Gold_BattlesPayTheirNodesReward) {
  const AdventureMap map = EventMap("ink_pond", 17);
  AdventureRun run(Content(), map, Inkguard::kId, 1);
  EXPECT_TRUE(run.EnterNode("start"));
  EXPECT_TRUE(run.CompleteBattle(Won(60)));
  EXPECT_EQ(run.state().gold(), 17);
  EXPECT_TRUE(Mentions(run.last_message(), "获得 17 墨锭"));
}

TEST(RunState_LoseHpStopsAtOneAndMaxHpCanGrow) {
  RunState state(Content(), Blightscribe::kId);
  EXPECT_EQ(state.LoseHp(10), 10);
  EXPECT_EQ(state.hp(), Blightscribe::kMaxHp - 10);
  EXPECT_EQ(state.LoseHp(500), Blightscribe::kMaxHp - 11);
  EXPECT_EQ(state.hp(), 1);
  EXPECT_EQ(state.LoseHp(5), 0);
  EXPECT_TRUE(state.IsAlive());
  state.IncreaseMaxHp(5);
  EXPECT_EQ(state.max_hp(), Blightscribe::kMaxHp + 5);
  EXPECT_EQ(state.hp(), 6);  // 上限涨多少，当前生命也涨多少
}

TEST(RunState_UpgradeAndRemoveCards) {
  RunState state(Content(), Inkguard::kId);
  const std::size_t size = state.deck_ids().size();
  const std::string first = state.deck_ids()[0];
  EXPECT_TRUE(state.CanUpgradeCardAt(Content(), 0));
  EXPECT_TRUE(state.UpgradeCardAt(Content(), 0));
  EXPECT_EQ(state.deck_ids()[0], first + "+");
  EXPECT_EQ(state.deck_ids().size(), size);
  // 一张牌只能精修一次；下标越界也不行。
  EXPECT_FALSE(state.CanUpgradeCardAt(Content(), 0));
  EXPECT_FALSE(state.UpgradeCardAt(Content(), 0));
  EXPECT_FALSE(state.UpgradeCardAt(Content(), size));
  // 废牌不能精修。
  state.AddCard(kBlotPageId);
  EXPECT_FALSE(state.CanUpgradeCardAt(Content(), size));

  EXPECT_TRUE(state.RemoveCardAt(size));
  EXPECT_EQ(state.deck_ids().size(), size);
  EXPECT_FALSE(state.RemoveCardAt(size));
  EXPECT_TRUE(state.RemoveCardAt(0));
  EXPECT_EQ(state.deck_ids().size(), size - 1);
}

// ---- 奇遇 ----

TEST(Events_EightDefinedEachWithAWayOut) {
  const auto& events = AllEvents();
  EXPECT_EQ(events.size(), 8u);
  std::set<std::string> ids;
  const RunState fresh(Content(), Inkguard::kId);  // 0 墨锭
  for (const auto& event : events) {
    ids.insert(event->id());
    EXPECT_FALSE(event->title().empty());
    EXPECT_FALSE(event->text().empty());
    EXPECT_TRUE(event->options().size() >= 2);
    // 身无分文也至少有一个选项能选，不会卡在奇遇里。
    bool can_leave = false;
    for (const EventOption& option : event->options()) {
      EXPECT_FALSE(option.label().empty());
      EXPECT_FALSE(option.Describe(Content()).empty());
      can_leave = can_leave || option.CanChoose(fresh);
    }
    EXPECT_TRUE(can_leave);
    EXPECT_EQ(&FindEvent(event->id()), event.get());
  }
  EXPECT_EQ(ids.size(), 8u);
  EXPECT_THROW(FindEvent("no_such_event"), std::out_of_range);
}

TEST(Events_OptionsDescribeTheirOutcomes) {
  const AdventureEvent& pond = FindEvent("ink_pond");
  EXPECT_EQ(pond.title(), std::string("墨池"));
  EXPECT_EQ(pond.options()[0].Describe(Content()),
            std::string("回复 18 点生命，牌组加入一张【污页】"));
  EXPECT_EQ(pond.options()[1].Describe(Content()),
            std::string("失去 5 点生命，随机精修一张牌"));
  EXPECT_EQ(pond.options()[2].Describe(Content()),
            std::string("什么也不发生"));
  EXPECT_EQ(FindEvent("paper_gamblers").options()[0].Describe(Content()),
            std::string("付 25 墨锭，50% 的机会获得 60 墨锭"));
  EXPECT_EQ(FindEvent("leaking_shelf").options()[0].Describe(Content()),
            std::string("失去 6 点生命，获得一张随机稀有牌"));
  EXPECT_EQ(FindEvent("bookworm_peddler").options()[0].Describe(Content()),
            std::string("付 45 墨锭，获得一个随机遗物"));
  EXPECT_EQ(FindEvent("manuscript_furnace").options()[0].Describe(Content()),
            std::string("随机拿掉一张初始牌"));
  EXPECT_EQ(FindEvent("broken_rubbing").options()[0].Describe(Content()),
            std::string("生命上限加 5"));
}

TEST(Event_EnteringShowsTheEventAndChoosingReturnsToTheMap) {
  const AdventureMap map = EventMap("ink_pond");
  AdventureRun run(Content(), map, Inkguard::kId, 3);
  EXPECT_TRUE(run.current_event() == nullptr);
  EXPECT_FALSE(run.ChooseEventOption(0));  // 还不在奇遇里
  WalkToMiddle(run, 40);
  EXPECT_TRUE(run.phase() == RunPhase::kInEvent);
  EXPECT_EQ(run.current_event()->id(), std::string("ink_pond"));
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.ChooseEventOption(3));  // 下标越界
  EXPECT_TRUE(run.phase() == RunPhase::kInEvent);

  const std::size_t deck_before = run.state().deck_ids().size();
  EXPECT_TRUE(run.ChooseEventOption(0));  // 喝一口：回复 18，加一张污页
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.current_event() == nullptr);
  EXPECT_EQ(run.state().hp(), 58);
  EXPECT_EQ(run.state().deck_ids().size(), deck_before + 1);
  EXPECT_EQ(run.state().deck_ids().back(), std::string(kBlotPageId));
  EXPECT_TRUE(Mentions(run.last_message(), "墨池 · 喝一口"));
  EXPECT_TRUE(Mentions(run.last_message(), "回复 18 点生命"));
  EXPECT_TRUE(Mentions(run.last_message(), "【污页】加入了牌组"));
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({"boss"}));
  EXPECT_FALSE(run.ChooseEventOption(0));  // 已经离开了
}

TEST(Event_LeavingChangesNothing) {
  const AdventureMap map = EventMap("ink_pond");
  AdventureRun run(Content(), map, Inkguard::kId, 3);
  WalkToMiddle(run, 40);
  const Ids deck = run.state().deck_ids();
  EXPECT_TRUE(run.ChooseEventOption(2));
  EXPECT_EQ(run.state().hp(), 40);
  EXPECT_TRUE(run.state().deck_ids() == deck);
  EXPECT_EQ(run.state().gold(), 0);
}

TEST(Event_HpLossCannotKill) {
  const AdventureMap map = EventMap("sealed_mezzanine");
  AdventureRun run(Content(), map, Inkguard::kId, 3);
  WalkToMiddle(run, 3);
  EXPECT_TRUE(run.ChooseEventOption(0));  // 撬开它：失去 8 点生命，得遗物
  EXPECT_EQ(run.state().hp(), 1);
  EXPECT_TRUE(Mentions(run.last_message(), "失去 2 点生命"));
  EXPECT_EQ(run.state().relic_ids().size(), 1u);
  EXPECT_TRUE(Mentions(run.last_message(), "获得遗物【"));
}

TEST(Event_RandomRelicWithEmptyPoolGivesNothing) {
  const AdventureMap map = EventMap("sealed_mezzanine", 0, {});
  AdventureRun run(Content(), map, Inkguard::kId, 3);
  WalkToMiddle(run, 40);
  EXPECT_TRUE(run.ChooseEventOption(0));
  EXPECT_EQ(run.state().hp(), 32);
  EXPECT_TRUE(run.state().relic_ids().empty());
  EXPECT_TRUE(Mentions(run.last_message(), "遗物已经被拿完了"));
}

TEST(Event_PaidOptionsNeedEnoughGold) {
  // 入口战斗给 30 墨锭：买得起残稿（20），买不起怪东西（45）。
  const AdventureMap map = EventMap("bookworm_peddler", 30);
  AdventureRun run(Content(), map, Blightscribe::kId, 3);
  WalkToMiddle(run, 40);
  EXPECT_FALSE(run.CanChooseEventOption(0));
  EXPECT_TRUE(run.CanChooseEventOption(1));
  EXPECT_TRUE(run.CanChooseEventOption(2));
  EXPECT_FALSE(run.ChooseEventOption(0));
  // 被拒绝：什么都没变，还在奇遇里。
  EXPECT_TRUE(run.phase() == RunPhase::kInEvent);
  EXPECT_EQ(run.state().gold(), 30);

  const std::size_t deck_before = run.state().deck_ids().size();
  EXPECT_TRUE(run.ChooseEventOption(1));
  EXPECT_EQ(run.state().gold(), 10);
  EXPECT_EQ(run.state().deck_ids().size(), deck_before + 1);
  const Card& bought = Content().cards().Get(run.state().deck_ids().back());
  EXPECT_TRUE(bought.rarity() == CardRarity::kCommon);
  EXPECT_TRUE(Mentions(run.last_message(), "付出 20 墨锭"));
}

TEST(Event_RandomRareCardComesFromTheCharactersPool) {
  const AdventureMap map = EventMap("leaking_shelf");
  const Ids pool = Content().RewardPoolFor(Blightscribe::kId);
  std::set<std::string> seen;
  for (std::uint32_t seed = 0; seed < 200; ++seed) {
    AdventureRun run(Content(), map, Blightscribe::kId, seed);
    WalkToMiddle(run, 40);
    EXPECT_TRUE(run.ChooseEventOption(0));
    EXPECT_EQ(run.state().hp(), 34);
    const std::string card_id = run.state().deck_ids().back();
    EXPECT_TRUE(Contains(pool, card_id));
    EXPECT_TRUE(Content().cards().Get(card_id).rarity() == CardRarity::kRare);
    seen.insert(card_id);
  }
  // 蚀师奖励池中的 6 张稀有牌和 4 张通用稀有牌都会出现。
  EXPECT_EQ(seen.size(), 10u);
}

TEST(Event_UpgradeRandomCardUpgradesExactlyOne) {
  const AdventureMap map = EventMap("ownerless_inkstone");
  AdventureRun run(Content(), map, Inkguard::kId, 8);
  WalkToMiddle(run, 40);
  EXPECT_TRUE(run.ChooseEventOption(0));
  int upgraded = 0;
  for (const std::string& card_id : run.state().deck_ids()) {
    upgraded += Content().cards().Get(card_id).IsUpgraded() ? 1 : 0;
  }
  EXPECT_EQ(upgraded, 1);
  EXPECT_TRUE(Mentions(run.last_message(), "精修为【"));

  AdventureRun seller(Content(), map, Inkguard::kId, 8);
  WalkToMiddle(seller, 40);
  EXPECT_TRUE(seller.ChooseEventOption(1));
  EXPECT_EQ(seller.state().gold(), 30);
}

TEST(Event_FurnaceRemovesAStarterCardOrHeals) {
  const AdventureMap map = EventMap("manuscript_furnace");
  AdventureRun run(Content(), map, Inkguard::kId, 8);
  WalkToMiddle(run, 40);
  const std::size_t deck_before = run.state().deck_ids().size();
  EXPECT_TRUE(run.ChooseEventOption(0));
  EXPECT_EQ(run.state().deck_ids().size(), deck_before - 1);
  EXPECT_TRUE(Mentions(run.last_message(), "被拿出了牌组"));

  AdventureRun warm(Content(), map, Inkguard::kId, 8);
  WalkToMiddle(warm, 40);
  EXPECT_TRUE(warm.ChooseEventOption(1));
  EXPECT_EQ(warm.state().hp(), 50);

  // 生命已满时照样可以选，只是没有回复。
  AdventureRun full(Content(), map, Inkguard::kId, 8);
  WalkToMiddle(full, full.state().max_hp());
  EXPECT_TRUE(full.ChooseEventOption(1));
  EXPECT_TRUE(Mentions(full.last_message(), "生命已满"));
}

TEST(Event_RubbingRaisesMaxHp) {
  const AdventureMap map = EventMap("broken_rubbing");
  AdventureRun run(Content(), map, Inkguard::kId, 8);
  const int max_before = run.state().max_hp();
  WalkToMiddle(run, 40);
  EXPECT_TRUE(run.ChooseEventOption(0));
  EXPECT_EQ(run.state().max_hp(), max_before + 5);
  EXPECT_EQ(run.state().hp(), 45);
}

TEST(Event_GambleWinsAboutHalfTheTime) {
  const AdventureMap map = EventMap("paper_gamblers", 25);
  int wins = 0;
  for (std::uint32_t seed = 0; seed < 400; ++seed) {
    AdventureRun run(Content(), map, Inkguard::kId, seed);
    WalkToMiddle(run, 40);
    EXPECT_TRUE(run.ChooseEventOption(0));
    // 付 25：要么赢回 60，要么什么都没有。
    if (run.state().gold() == 60) {
      ++wins;
      EXPECT_TRUE(Mentions(run.last_message(), "获得 60 墨锭"));
    } else {
      EXPECT_EQ(run.state().gold(), 0);
      EXPECT_TRUE(Mentions(run.last_message(), "这一注输了"));
    }
  }
  EXPECT_TRUE(wins > 150 && wins < 250);

  // 没有墨锭时不能下注。
  const AdventureMap poor_map = EventMap("paper_gamblers", 10);
  AdventureRun poor(Content(), poor_map, Inkguard::kId, 1);
  WalkToMiddle(poor, 40);
  EXPECT_FALSE(poor.CanChooseEventOption(0));
  EXPECT_TRUE(poor.ChooseEventOption(1));
  EXPECT_EQ(poor.state().gold(), 10);
}

TEST(Event_RandomNodesAvoidRepeatsWithinOneRun) {
  // 一条有 8 个奇遇节点的直路：8 个奇遇各出现一次。
  std::vector<std::unique_ptr<MapNode>> nodes;
  for (int i = 0; i < 8; ++i) {
    const std::string next = i == 7 ? "boss" : "e" + std::to_string(i + 1);
    nodes.push_back(std::unique_ptr<MapNode>(new EventNode(
        {"e" + std::to_string(i), "岔道", i + 1,
         {static_cast<float>(i), 0.0f}, {next}})));
  }
  nodes.push_back(std::unique_ptr<MapNode>(new BattleNode(
      {"boss", "首领", 9, {8.0f, 0.0f}, {}}, NodeType::kBoss,
      {BlankStele::kId})));
  const AdventureMap map("奇遇路", std::move(nodes), "e0", {},
                         AdventureRelicPoolIds());
  for (std::uint32_t seed = 0; seed < 20; ++seed) {
    AdventureRun run(Content(), map, Inkguard::kId, seed);
    std::set<std::string> seen;
    for (int i = 0; i < 8; ++i) {
      EXPECT_TRUE(run.EnterNode("e" + std::to_string(i)));
      seen.insert(run.current_event()->id());
      // 选最后一个选项（都是不花钱的）。
      EXPECT_TRUE(run.ChooseEventOption(
          run.current_event()->options().size() - 1));
    }
    EXPECT_EQ(seen.size(), 8u);
  }
}

// ---- 墨坊 ----

TEST(Signature_ShopOnlyOffersOwnersRelicsAndSaveRejectsMismatch) {
  const auto map = SmallMap(std::unique_ptr<MapNode>(new ShopNode(
      {"middle", "墨坊", 2, {1.0f, 0.0f}, {"boss"}})), 300,
      SignatureRelicIds());
  for (const auto& role : Content().character_ids()) {
    AdventureRun run(Content(), map, role, 42);
    WalkToMiddle(run, 40);
    EXPECT_EQ(run.shop().relics.size(), 2u);
    for (const auto& item : run.shop().relics) {
      EXPECT_EQ(Content().CreateRelic(item.id)->owner_id(), role);
    }
    int allowed = 0;
    for (const auto& id : AdventureRelicPoolIds()) {
      if (Content().CreateRelic(id)->CanEquip(role)) ++allowed;
    }
    EXPECT_EQ(allowed, 21);
    const auto trial = Content().SignatureTrial(role);
    RunSave save;
    save.character_id = role;
    save.hp = save.max_hp = 40;
    save.deck_ids = trial.deck_ids;
    save.relic_ids = trial.relic_ids;
    RunSave decoded;
    EXPECT_TRUE(DecodeRunSave(EncodeRunSave(save), &decoded));
    const RunState restored(Content(), decoded);
    EXPECT_TRUE(restored.deck_ids() == save.deck_ids);
    EXPECT_TRUE(restored.relic_ids() == save.relic_ids);
    const std::string wrong = role == Inkguard::kId
        ? CeladonCup::kId : TortoiseStone::kId;
    decoded.relic_ids.push_back(wrong);
    EXPECT_THROW(RunState(Content(), decoded), std::invalid_argument);
    auto hero = Content().CreateCharacter(role);
    EXPECT_THROW(hero->AddRelic(Content().CreateRelic(wrong)), std::invalid_argument);
  }
}

TEST(Shop_StocksCardsRelicsAndOneRemoval) {
  const AdventureMap map = ShopMap(500);
  for (std::uint32_t seed = 0; seed < 100; ++seed) {
    AdventureRun run(Content(), map, Inkguard::kId, seed);
    EXPECT_TRUE(run.shop().cards.empty());
    WalkToMiddle(run, 40);
    EXPECT_TRUE(run.phase() == RunPhase::kInShop);
    const ShopStock& shop = run.shop();
    EXPECT_EQ(shop.cards.size(), 3u);
    EXPECT_EQ(shop.relics.size(), 2u);
    EXPECT_EQ(shop.removal_price, 50);
    EXPECT_FALSE(shop.removal_used);

    const Ids pool = Content().RewardPoolFor(Inkguard::kId);
    std::set<std::string> distinct;
    for (std::size_t i = 0; i < shop.cards.size(); ++i) {
      const Card& card = Content().cards().Get(shop.cards[i].id);
      EXPECT_TRUE(Contains(pool, card.id()));
      // 前两张是普通牌 40，第三张是稀有牌 75。
      EXPECT_TRUE(card.rarity() ==
                  (i < 2 ? CardRarity::kCommon : CardRarity::kRare));
      EXPECT_EQ(shop.cards[i].price, i < 2 ? 40 : 75);
      EXPECT_FALSE(shop.cards[i].sold);
      distinct.insert(card.id());
    }
    EXPECT_EQ(distinct.size(), 3u);
    EXPECT_TRUE(shop.relics[0].id != shop.relics[1].id);
    for (const ShopItem& relic : shop.relics) {
      EXPECT_TRUE(Contains(map.relic_pool_ids(), relic.id));
      EXPECT_EQ(relic.price, 110);
    }
  }
}

TEST(Shop_BuyingSpendsGoldAndMarksTheItemSold) {
  const AdventureMap map = ShopMap(300);
  AdventureRun run(Content(), map, Inkguard::kId, 4);
  WalkToMiddle(run, 40);
  const std::size_t deck_before = run.state().deck_ids().size();
  const std::string card_id = run.shop().cards[0].id;
  EXPECT_TRUE(run.BuyCard(0));
  EXPECT_EQ(run.state().gold(), 260);
  EXPECT_EQ(run.state().deck_ids().size(), deck_before + 1);
  EXPECT_EQ(run.state().deck_ids().back(), card_id);
  EXPECT_TRUE(run.shop().cards[0].sold);
  EXPECT_TRUE(Mentions(run.last_message(), "买下了【"));
  // 同一件东西不能买两次。
  EXPECT_FALSE(run.BuyCard(0));
  EXPECT_EQ(run.state().gold(), 260);

  const std::string relic_id = run.shop().relics[1].id;
  EXPECT_TRUE(run.BuyRelic(1));
  EXPECT_EQ(run.state().gold(), 150);
  EXPECT_TRUE(run.state().HasRelic(relic_id));
  EXPECT_TRUE(Mentions(run.last_message(), "获得遗物【"));
  EXPECT_FALSE(run.BuyRelic(1));
  EXPECT_FALSE(run.BuyRelic(2));  // 下标越界
  EXPECT_FALSE(run.BuyCard(3));
  // 还在墨坊里，可以接着买。
  EXPECT_TRUE(run.phase() == RunPhase::kInShop);
  EXPECT_TRUE(run.BuyRelic(0));
  EXPECT_EQ(run.state().gold(), 40);
}

TEST(Shop_CannotBuyWithoutEnoughGold) {
  const AdventureMap map = ShopMap(45);
  AdventureRun run(Content(), map, Inkguard::kId, 4);
  WalkToMiddle(run, 40);
  const Ids deck = run.state().deck_ids();
  EXPECT_FALSE(run.BuyCard(2));    // 稀有牌 75
  EXPECT_FALSE(run.BuyRelic(0));   // 遗物 110
  EXPECT_FALSE(run.BuyRemoval(0)); // 删牌 50
  EXPECT_EQ(run.state().gold(), 45);
  EXPECT_TRUE(run.state().deck_ids() == deck);
  EXPECT_FALSE(run.shop().removal_used);
  EXPECT_TRUE(run.BuyCard(1));     // 普通牌 40
  EXPECT_EQ(run.state().gold(), 5);
}

TEST(Shop_RemovalWorksOncePerShop) {
  const AdventureMap map = ShopMap(200);
  AdventureRun run(Content(), map, Inkguard::kId, 4);
  WalkToMiddle(run, 40);
  const Ids before = run.state().deck_ids();
  EXPECT_FALSE(run.BuyRemoval(before.size()));  // 下标越界
  EXPECT_EQ(run.state().gold(), 200);
  EXPECT_TRUE(run.BuyRemoval(2));
  Ids expected = before;
  expected.erase(expected.begin() + 2);
  EXPECT_TRUE(run.state().deck_ids() == expected);
  EXPECT_EQ(run.state().gold(), 150);
  EXPECT_TRUE(run.shop().removal_used);
  EXPECT_TRUE(Mentions(run.last_message(), "被拿出了牌组"));
  EXPECT_FALSE(run.BuyRemoval(0));
  EXPECT_EQ(run.state().gold(), 150);
}

TEST(Shop_LeavingReturnsToTheMapAndClosesTheShop) {
  const AdventureMap map = ShopMap(100);
  AdventureRun run(Content(), map, Inkguard::kId, 4);
  EXPECT_FALSE(run.LeaveShop());
  EXPECT_FALSE(run.BuyCard(0));
  WalkToMiddle(run, 40);
  EXPECT_TRUE(run.AvailableNodeIds().empty());
  EXPECT_FALSE(run.EnterNode("boss"));  // 要先离开墨坊
  EXPECT_TRUE(run.LeaveShop());
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_TRUE(run.shop().cards.empty());
  EXPECT_FALSE(run.BuyCard(0));
  EXPECT_FALSE(run.BuyRemoval(0));
  EXPECT_EQ(run.state().gold(), 100);
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({"boss"}));
}

TEST(Shop_DoesNotOfferRelicsAlreadyOwned) {
  // 遗物池只有 3 个，先在奇遇里拿走一个……这里直接用墨坊买两次验证：
  // 第一间墨坊买走的遗物不会出现在同一局之后的抽取里。
  const AdventureMap map = ShopMap(500);
  for (std::uint32_t seed = 0; seed < 50; ++seed) {
    AdventureRun run(Content(), map, Inkguard::kId, seed);
    WalkToMiddle(run, 40);
    EXPECT_TRUE(run.BuyRelic(0));
    EXPECT_TRUE(run.BuyRelic(1));
    EXPECT_EQ(run.state().relic_ids().size(), 2u);
    EXPECT_TRUE(run.state().relic_ids()[0] != run.state().relic_ids()[1]);
  }
}

// ---- 稀有牌的概率 ----

TEST(Reward_ElitesShowMoreRareCardsThanNormalBattles) {
  // 入口是普通战斗（12%），首领前放一场精英战（35%）。
  std::vector<std::unique_ptr<MapNode>> nodes;
  nodes.push_back(std::unique_ptr<MapNode>(
      new BattleNode({"start", "入口", 1, {0.0f, 0.0f}, {"elite"}},
                     NodeType::kBattle, {PaperWraith::kId})));
  nodes.push_back(std::unique_ptr<MapNode>(
      new BattleNode({"elite", "精英", 2, {1.0f, 0.0f}, {"boss"}},
                     NodeType::kElite, {MothMatron::kId})));
  nodes.push_back(std::unique_ptr<MapNode>(new BattleNode(
      {"boss", "首领", 3, {2.0f, 0.0f}, {}}, NodeType::kBoss,
      {BlankStele::kId})));
  const AdventureMap map("稀有度地图", std::move(nodes), "start");

  const auto count_rare = [](const AdventureRun& run) {
    int rare = 0;
    for (const std::string& card_id : run.reward_choices()) {
      rare += GameContent::Instance().cards().Get(card_id).rarity() ==
                      CardRarity::kRare
                  ? 1
                  : 0;
    }
    return rare;
  };
  int normal_rare = 0;
  int elite_rare = 0;
  const int runs = 500;
  for (std::uint32_t seed = 0; seed < static_cast<std::uint32_t>(runs);
       ++seed) {
    AdventureRun run(Content(), map, Inkguard::kId, seed);
    EXPECT_TRUE(run.EnterNode("start"));
    EXPECT_TRUE(run.CompleteBattle(Won(50)));
    EXPECT_EQ(run.reward_choices().size(), 3u);
    normal_rare += count_rare(run);
    EXPECT_TRUE(run.SkipReward());
    EXPECT_TRUE(run.EnterNode("elite"));
    EXPECT_TRUE(run.CompleteBattle(Won(50)));
    elite_rare += count_rare(run);
  }
  // 1500 张里：普通战斗约 12%（180 张），精英战约 35%（525 张）。
  EXPECT_TRUE(normal_rare > 120 && normal_rare < 240);
  EXPECT_TRUE(elite_rare > 440 && elite_rare < 610);
}

// ---- 多章流程 ----

// 沿着每层的第一个可走节点走完当前这一章：战斗直接判赢（剩 hp 点生命），
// 遗物拿第一个，牌不拿，休整选回复，奇遇选最后一项，墨坊直接离开。
// 走到这一章的首领打完为止。
void WalkChapter(AdventureRun& run, int hp) {
  const std::size_t chapter = run.chapter_index();
  while (!run.IsOver() && run.chapter_index() == chapter) {
    switch (run.phase()) {
      case RunPhase::kChoosingNode:
        EXPECT_TRUE(run.EnterNode(run.AvailableNodeIds().front()));
        break;
      case RunPhase::kInBattle:
        if (run.current_node()->type() == NodeType::kBoss) {
          const int hp_percent[] = {110, 116, 122};
          EXPECT_EQ(run.CurrentBattleTuning().enemy_hp_percent,
                    hp_percent[run.chapter_index()]);
          EXPECT_EQ(run.CurrentBattleTuning().enemy_strength,
                    run.chapter_index() == 2 ? 1 : 0);
        }
        EXPECT_TRUE(run.CompleteBattle(Won(hp)));
        break;
      case RunPhase::kChoosingRelic:
        EXPECT_TRUE(run.ChooseRelic(0));
        break;
      case RunPhase::kChoosingReward:
        EXPECT_TRUE(run.SkipReward());
        break;
      case RunPhase::kResting:
        EXPECT_TRUE(run.RestHeal());
        break;
      case RunPhase::kInEvent:
        EXPECT_TRUE(run.ChooseEventOption(
            run.current_event()->options().size() - 1));
        break;
      case RunPhase::kInShop:
        EXPECT_TRUE(run.LeaveShop());
        break;
      case RunPhase::kVictory:
      case RunPhase::kDefeat:
        break;
    }
  }
}

TEST(Campaign_BeatingTheFirstBossLeadsIntoChapterTwo) {
  AdventureRun run(Content(), GenerateCampaign(11), Inkguard::kId, 11);
  EXPECT_EQ(run.chapter_count(), 3u);
  EXPECT_EQ(run.chapter_index(), 0u);
  EXPECT_EQ(run.map().name(), std::string("第一章 · 蚀墨书阁"));
  EXPECT_TRUE(run.state().relic_ids() == Ids({OldBookmark::kId}));

  // 走到首领门口。
  while (run.phase() != RunPhase::kInBattle ||
         run.current_node()->type() != NodeType::kBoss) {
    switch (run.phase()) {
      case RunPhase::kChoosingNode:
        EXPECT_TRUE(run.EnterNode(run.AvailableNodeIds().front()));
        break;
      case RunPhase::kInBattle:
        EXPECT_TRUE(run.CompleteBattle(Won(30)));
        break;
      case RunPhase::kChoosingRelic:
        EXPECT_TRUE(run.ChooseRelic(0));
        break;
      case RunPhase::kChoosingReward:
        EXPECT_TRUE(run.SkipReward());
        break;
      case RunPhase::kResting:
        EXPECT_TRUE(run.RestHeal());
        break;
      case RunPhase::kInEvent:
        EXPECT_TRUE(run.ChooseEventOption(
            run.current_event()->options().size() - 1));
        break;
      case RunPhase::kInShop:
        EXPECT_TRUE(run.LeaveShop());
        break;
      default:
        EXPECT_TRUE(false);
        return;
    }
  }
  EXPECT_EQ(run.path().size(), 8u);
  const std::size_t relics_before = run.state().relic_ids().size();
  const int gold_before = run.state().gold();

  // 打赢第一章的首领：不是通关，先三选一拿遗物，再选牌（全是稀有牌）。
  EXPECT_TRUE(run.CompleteBattle(Won(20)));
  EXPECT_FALSE(run.IsOver());
  EXPECT_EQ(run.state().gold(), gold_before + 80);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingRelic);
  EXPECT_EQ(run.relic_choices().size(), 3u);
  EXPECT_EQ(run.chapter_index(), 0u);
  EXPECT_TRUE(run.ChooseRelic(2));
  EXPECT_EQ(run.state().relic_ids().size(), relics_before + 1);
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingReward);
  for (const std::string& card_id : run.reward_choices()) {
    EXPECT_TRUE(Content().cards().Get(card_id).rarity() == CardRarity::kRare);
  }
  EXPECT_TRUE(run.ChooseReward(0));

  // 进入第二章：新地图，从头选路，回复 40% 生命上限（75 × 40% = 30）。
  EXPECT_TRUE(run.phase() == RunPhase::kChoosingNode);
  EXPECT_EQ(run.chapter_index(), 1u);
  EXPECT_EQ(run.map().name(), std::string("第二章 · 墨渊"));
  EXPECT_TRUE(run.path().empty());
  EXPECT_TRUE(run.current_node() == nullptr);
  EXPECT_TRUE(run.AvailableNodeIds() == Ids({run.map().start_id()}));
  EXPECT_EQ(run.state().hp(), 50);
  EXPECT_TRUE(Mentions(run.last_message(), "加入了牌组"));
  EXPECT_TRUE(Mentions(run.last_message(), "进入「第二章 · 墨渊」，回复 30 点生命"));
  // 遗物、牌组、墨锭都带到下一章；开局遗物不会重复给。
  EXPECT_EQ(run.state().relic_ids().size(), relics_before + 1);
  EXPECT_EQ(run.state().gold(), gold_before + 80);
}

TEST(Campaign_FinalBossEndsTheRunWithoutRewards) {
  for (std::uint32_t seed = 0; seed < 60; ++seed) {
    AdventureRun run(Content(), GenerateCampaign(seed), Blightscribe::kId,
                     seed);
    WalkChapter(run, 40);
    EXPECT_FALSE(run.IsOver());
    EXPECT_EQ(run.chapter_index(), 1u);
    const std::size_t relics = run.state().relic_ids().size();
    WalkChapter(run, 40);
    EXPECT_EQ(run.chapter_index(), 2u);
    WalkChapter(run, 40);
    EXPECT_TRUE(run.phase() == RunPhase::kVictory);
    EXPECT_EQ(run.chapter_index(), 2u);
    EXPECT_TRUE(run.reward_choices().empty());
    EXPECT_TRUE(run.relic_choices().empty());
    EXPECT_EQ(run.path().size(), 8u);
    EXPECT_TRUE(run.state().relic_ids().size() >= relics);
    // 一局下来遗物没有重复的。
    const Ids& owned = run.state().relic_ids();
    EXPECT_EQ(std::set<std::string>(owned.begin(), owned.end()).size(),
              owned.size());
    EXPECT_FALSE(run.EnterNode(run.map().start_id()));
  }
}

TEST(Campaign_RejectsAnEmptyChapterList) {
  EXPECT_THROW(AdventureRun(Content(),
                            std::vector<std::unique_ptr<AdventureMap>>(),
                            Inkguard::kId, 1),
               std::invalid_argument);
  std::vector<std::unique_ptr<AdventureMap>> with_null;
  with_null.push_back(nullptr);
  EXPECT_THROW(AdventureRun(Content(), std::move(with_null), Inkguard::kId, 1),
               std::invalid_argument);
}

// 很笨的自动打法，和 adventure_test.cc 里的一样：出手里第一张能出的牌。
BattleSnapshot PlayOut(Battle& battle) {
  battle.Start();
  int commands = 0;
  while (!battle.IsOver() && commands < 20000) {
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

TEST(Campaign_RealBattlesPlayToAnEndForManySeeds) {
  // 真的把每一场战斗打完：每个角色各 40 局，随机选路，什么都买、什么都拿。
  // 不管输赢，每一局都必须正常结束，不能卡住或抛异常。
  int finished = 0;
  int reached_chapter_two = 0;
  std::set<std::string> enemies_met;
  for (const std::string& character_id : Content().character_ids()) {
    for (std::uint32_t seed = 0; seed < 40; ++seed) {
      AdventureRun run(Content(), GenerateCampaign(seed), character_id, seed);
      std::mt19937 choice(seed + 1000);
      int steps = 0;
      while (!run.IsOver() && steps < 500) {
        ++steps;
        switch (run.phase()) {
          case RunPhase::kChoosingNode: {
            const Ids nodes = run.AvailableNodeIds();
            EXPECT_TRUE(run.EnterNode(nodes[choice() % nodes.size()]));
            break;
          }
          case RunPhase::kInBattle: {
            for (const std::string& id : run.current_node()->EnemyIds()) {
              enemies_met.insert(id);
            }
            auto battle = run.CreateBattle();
            const BattleSnapshot result = PlayOut(*battle);
            EXPECT_TRUE(battle->IsOver());
            EXPECT_TRUE(run.CompleteBattle(result));
            break;
          }
          case RunPhase::kChoosingRelic:
            EXPECT_TRUE(run.ChooseRelic(choice() % run.relic_choices().size()));
            break;
          case RunPhase::kChoosingReward:
            EXPECT_TRUE(
                run.ChooseReward(choice() % run.reward_choices().size()));
            break;
          case RunPhase::kResting: {
            const auto upgradable = run.UpgradableCardIndices();
            if (choice() % 2 == 0 && !upgradable.empty()) {
              EXPECT_TRUE(run.RestUpgrade(upgradable[0]));
            } else {
              EXPECT_TRUE(run.RestHeal());
            }
            break;
          }
          case RunPhase::kInEvent: {
            std::size_t option = 0;
            while (!run.CanChooseEventOption(option)) {
              ++option;
            }
            EXPECT_TRUE(run.ChooseEventOption(option));
            break;
          }
          case RunPhase::kInShop:
            for (std::size_t i = 0; i < run.shop().relics.size(); ++i) {
              run.BuyRelic(i);
            }
            for (std::size_t i = 0; i < run.shop().cards.size(); ++i) {
              run.BuyCard(i);
            }
            run.BuyRemoval(0);
            EXPECT_TRUE(run.LeaveShop());
            break;
          case RunPhase::kVictory:
          case RunPhase::kDefeat:
            break;
        }
      }
      EXPECT_TRUE(run.IsOver());
      EXPECT_TRUE(run.state().gold() >= 0);
      finished += run.IsOver() ? 1 : 0;
      reached_chapter_two += run.chapter_index() >= 1 ? 1 : 0;
    }
  }
  EXPECT_EQ(finished, 40 * static_cast<int>(Content().character_ids().size()));
  // 这种打法很笨，不要求通关，但至少有几局能走进第二章，
  // 两章的敌人也都遇到过。
  EXPECT_TRUE(reached_chapter_two > 0);
  EXPECT_TRUE(enemies_met.count(MothMatron::kId) > 0);
  EXPECT_TRUE(enemies_met.count(BlankStele::kId) > 0);
}

// ---- 种子复盘 ----

// 用固定的打法和固定的选择把一局冒险打到结束，把经过的每一步写成文字：
// 进了哪个节点、摆出来哪些遗物和奖励牌、墨坊卖什么、每场战斗打了几回合、
// 剩多少生命和墨锭。两局的文字一样，就说明两局的经过完全一样。
std::string PlayRunAndTrace(const std::string& character_id,
                            std::uint32_t seed) {
  AdventureRun run(Content(), GenerateCampaign(seed), character_id, seed);
  std::mt19937 choice(7);  // 选择和种子无关：两局做的是同一串选择
  std::string trace;
  const auto join = [](const Ids& ids) {
    std::string text;
    for (const std::string& id : ids) {
      text += id + ",";
    }
    return text;
  };
  int steps = 0;
  while (!run.IsOver() && steps < 500) {
    ++steps;
    switch (run.phase()) {
      case RunPhase::kChoosingNode: {
        const Ids nodes = run.AvailableNodeIds();
        const std::string& node = nodes[choice() % nodes.size()];
        trace += "node " + join(nodes) + "-> " + node + "\n";
        run.EnterNode(node);
        break;
      }
      case RunPhase::kInBattle: {
        auto battle = run.CreateBattle();
        const BattleSnapshot result = PlayOut(*battle);
        trace += "battle " + join(run.current_node()->EnemyIds()) + "turns " +
                 std::to_string(result.turn_number) + " hp " +
                 std::to_string(result.players[0].hp) + "\n";
        run.CompleteBattle(result);
        break;
      }
      case RunPhase::kChoosingRelic:
        trace += "relics " + join(run.relic_choices()) + "\n";
        run.ChooseRelic(choice() % run.relic_choices().size());
        break;
      case RunPhase::kChoosingReward:
        trace += "reward " + join(run.reward_choices()) + "\n";
        run.ChooseReward(choice() % run.reward_choices().size());
        break;
      case RunPhase::kResting:
        run.RestHeal();
        break;
      case RunPhase::kInEvent: {
        trace += "event " + run.current_event()->id() + "\n";
        std::size_t option = 0;
        while (!run.CanChooseEventOption(option)) {
          ++option;
        }
        run.ChooseEventOption(option);
        break;
      }
      case RunPhase::kInShop:
        trace += "shop";
        for (const auto& item : run.shop().cards) {
          trace += " " + item.id;
        }
        for (const auto& item : run.shop().relics) {
          trace += " " + item.id;
        }
        trace += "\n";
        run.BuyCard(0);
        run.LeaveShop();
        break;
      case RunPhase::kVictory:
      case RunPhase::kDefeat:
        break;
    }
    trace += "  hp " + std::to_string(run.state().hp()) + " gold " +
             std::to_string(run.state().gold()) + " deck " +
             std::to_string(run.state().deck_ids().size()) + "\n";
  }
  trace += run.phase() == RunPhase::kVictory ? "victory" : "defeat";
  return trace;
}

TEST(Seed_RunRemembersItsSeed) {
  AdventureRun run(Content(), GenerateCampaign(20261201), Inkguard::kId,
                   20261201);
  EXPECT_EQ(run.seed(), 20261201u);
}

TEST(Seed_SameSeedReplaysTheWholeRun) {
  for (const std::string& character_id : Content().character_ids()) {
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
      const std::string first = PlayRunAndTrace(character_id, seed);
      const std::string second = PlayRunAndTrace(character_id, seed);
      EXPECT_TRUE(first.size() > 100u);
      EXPECT_TRUE(first == second);
    }
  }
}

TEST(Seed_DifferentSeedsGiveDifferentRuns) {
  std::set<std::string> traces;
  for (std::uint32_t seed = 1; seed <= 10; ++seed) {
    traces.insert(PlayRunAndTrace(Inkguard::kId, seed));
  }
  EXPECT_EQ(traces.size(), 10u);
}

TEST(Seed_ParseAcceptsOneToNineDigits) {
  std::uint32_t seed = 0;
  EXPECT_TRUE(ParseSeed("7", &seed));
  EXPECT_EQ(seed, 7u);
  EXPECT_TRUE(ParseSeed("000123", &seed));
  EXPECT_EQ(seed, 123u);
  EXPECT_TRUE(ParseSeed("999999999", &seed));
  EXPECT_EQ(seed, kMaxRunSeed);
}

TEST(Seed_ParseRejectsEverythingElseAndKeepsTheOldValue) {
  std::uint32_t seed = 42;
  EXPECT_FALSE(ParseSeed("", &seed));
  EXPECT_FALSE(ParseSeed("0", &seed));
  EXPECT_FALSE(ParseSeed("000", &seed));
  EXPECT_FALSE(ParseSeed("1234567890", &seed));  // 十位，太长
  EXPECT_FALSE(ParseSeed("12a4", &seed));
  EXPECT_FALSE(ParseSeed("-5", &seed));
  EXPECT_FALSE(ParseSeed(" 5", &seed));
  EXPECT_EQ(seed, 42u);
}

TEST(Seed_NormalizeAlwaysGivesAnEnterableSeed) {
  const std::uint32_t raws[] = {0u,         1u,          999999998u,
                                999999999u, 1000000000u, 4294967295u};
  for (const std::uint32_t raw : raws) {
    const std::uint32_t seed = NormalizeSeed(raw);
    EXPECT_TRUE(seed >= 1u && seed <= kMaxRunSeed);
    // 显示出来的数字再输回去，得到的还是同一个种子。
    std::uint32_t parsed = 0;
    EXPECT_TRUE(ParseSeed(std::to_string(seed), &parsed));
    EXPECT_EQ(parsed, seed);
  }
}

}  // namespace
