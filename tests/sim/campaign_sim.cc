// 默认难度单人模拟。参数和 CSV 字段见 tests/README.md。
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>

#include "adventure/adventure_run.h"
#include "adventure/chapters.h"
#include "adventure/run_save.h"
#include "card_stats.h"

namespace {
using namespace deckbuilder;
using simulation::CardStats;
using simulation::PlayStrategy;

int Rank(const std::string& id) {
  static const std::map<std::string,int> scores = {
    {"guard_iron", 11}, {"guard_armor", 11}, {"guard_rebound", 12},
    {"guard_ridge", 11}, {"guard_mountain", 12}, {"guard_cliff", 9},
    {"blight_heart", 12}, {"blight_dew", 11}, {"blight_fang", 13},
    {"blight_mist", 8}, {"blight_hundred", 12}, {"blight_abyss", 14},
    {"seal_stamp", 11}, {"seal_border", 12}, {"seal_cut", 11},
    {"seal_mirror", 9}, {"seal_copy", 12}, {"seal_weight", 12},
    {"lamp_kindle", 12}, {"lamp_ember", 11}, {"lamp_veil", 11},
    {"lamp_wick", 10}, {"lamp_city", 12}, {"lamp_oil", 13},
    {"bronze_wall",10},{"lamp_spark",11},{"refill_ink",18},{"trace_copy",16},{"unroll",14},{"twin_needle",13},
    {"swift_script",14},{"pause_stroke",12},{"return_stroke",11},
    {"through_paper",10},{"press_strike",11},{"final_touch",12},
    {"gather_force",10},{"veil",10},{"venom_edge",13},{"bone_rot",12},
    {"siphon",6},{"seep",4},{"suffuse",10},{"catalyze",12},
    {"miasma",14},{"deep_rot",11},{"flying_white",12},{"ink_screen",10},
    {"guard_strike",15},{"grind_ink",11},{"corrode",13},{"shield_ally",8}};
  auto it = scores.find(id);
  return it == scores.end() ? 0 : it->second;
}

struct Result {
  int finished = 0;  // 通过的章节数，3 表示通关
  int loss_floor = 0;
  int entry_hp = 0;
  int third_hp = 0;
  int third_max = 0;
  int charges = 0;
  int breaks = 0;
  std::string boss;
};

BattleSnapshot Fight(Battle& battle, Result& result, CardStats* stats) {
  battle.Start();
  if (stats) stats->BeginBattle();
  for (int step = 0; !battle.IsOver(); ++step) {
    const auto s = battle.Snapshot();
    const auto& player = s.players.front();
    if (step > 3000) {
      std::cerr << player.character_id << " turn " << s.turn_number << " vs "
                << s.enemies.front().id << " hand:";
      for (const auto& card : player.hand) std::cerr << " " << card.id;
      std::cerr << " draw:";
      for (const auto& id : player.draw_pile_ids) std::cerr << " " << id;
      std::cerr << " discard:";
      for (const auto& id : player.discard_pile_ids) std::cerr << " " << id;
      std::cerr << "\n";
      throw std::runtime_error("battle stalled");
    }
    if (stats) stats->Observe(player);
    const auto cmd = PlayStrategy(s).Choose(battle);
    const auto first = battle.log().events().size();
    if (!battle.Execute(cmd).ok()) throw std::runtime_error("invalid command");
    if (stats && cmd.type == CommandType::kPlayCard) {
      stats->Record(player.hand[cmd.hand_index], player.name, battle.log(), first);
    }
    if (cmd.type == CommandType::kEndTurn &&
        s.enemies.front().id == MoonCarp::kId) {
      // 只统计实际出手的衔月，回合开始前被毒杀不记作打断。
      const auto& events = battle.log().events();
      for (std::size_t i = first; i < events.size(); ++i) {
        if (events[i].type == EventType::kEnemyAction && events[i].detail == "衔月") {
          ++result.charges;
          if (player.cards_played >= MoonCarp::kBreakAt) ++result.breaks;
        }
      }
    }
  }
  return battle.Snapshot();
}

Result Run(AdventureRun& r, CardStats* stats, RunSave* before_boss, bool sample,
           std::size_t build_index = 0) {
  Result result;
  int reward_number = 0;
  for (int step = 0; !r.IsOver(); ++step) {
    if (step > 500) throw std::runtime_error("map stalled");
    switch (r.phase()) {
      case RunPhase::kChoosingNode: {
        auto nodes = r.AvailableNodeIds();
        auto value = [&](const std::string& id) {
          switch (r.map().Get(id).type()) {
            case NodeType::kRest: return 5;
            case NodeType::kShop: return r.state().gold() >= 80 ? 4 : 0;
            case NodeType::kEvent: return 3;
            case NodeType::kElite: return 1;
            default: return 2;
          }
        };
        auto next = nodes.front();
        for (auto& id : nodes) if (value(id) > value(next)) next = id;
        const auto& node = r.map().Get(next);
        if (r.chapter_index() == 1 && node.type() == NodeType::kBoss) {
          if (before_boss) *before_boss = r.Save();
          result.boss = node.EnemyIds().front();
          result.entry_hp = r.state().hp();
        }
        if (r.chapter_index() == 2 && result.third_max == 0) {
          result.third_hp = r.state().hp();
          result.third_max = r.state().max_hp();
        }
        r.EnterNode(next);
        break;
      }
      case RunPhase::kInBattle: {
        auto b = r.CreateBattle();
        const auto final_state = Fight(*b, result, stats);
        if (final_state.phase == BattlePhase::kDefeat)
          result.loss_floor = r.current_node()->floor();
        if (!r.CompleteBattle(final_state)) throw std::runtime_error("bad battle result");
        break;
      }
      case RunPhase::kChoosingReward: {
        if (build_index != 0 && r.build_index() != build_index &&
            !r.SelectBuildPath(build_index)) {
          throw std::runtime_error("invalid build path");
        }
        const auto& ids = r.reward_choices();
        // 补充样本轮流拿不同位置的奖励，覆盖常规策略总会跳过的牌。
        if (sample && !ids.empty()) {
          r.ChooseReward((r.seed() + reward_number++) % ids.size());
          break;
        }
        std::size_t best = 0;
        for (std::size_t i=1;i<ids.size();++i)
          if (Rank(ids[i]) > Rank(ids[best])) best = i;
        if (Rank(ids[best]) >= 10) r.ChooseReward(best);
        else r.SkipReward();
        break;
      }
      case RunPhase::kChoosingRelic: r.ChooseRelic(0); break;
      case RunPhase::kResting: {
        auto ids = r.UpgradableCardIndices();
        if (ids.empty() || r.state().hp()*4 < r.state().max_hp()*3) r.RestHeal();
        else {
          auto best = ids.front();
          for (auto i : ids)
            if (Rank(r.state().deck_ids()[i]) > Rank(r.state().deck_ids()[best])) best = i;
          r.RestUpgrade(best);
        }
        break;
      }
      case RunPhase::kInEvent: {
        std::size_t i = 0;
        while (!r.CanChooseEventOption(i)) ++i;
        r.ChooseEventOption(i);
        break;
      }
      case RunPhase::kInShop:
        for (std::size_t i=0;i<r.shop().relics.size();++i) r.BuyRelic(i);
        r.BuyRemoval(0);
        r.LeaveShop();
        break;
      default: throw std::runtime_error("unexpected phase");
    }
  }
  result.finished = r.phase() == RunPhase::kVictory ? 3 : static_cast<int>(r.chapter_index());
  return result;
}

// 只在模拟器中更换第二章的首领，沿用正式版的章节种子。
// 两条路线从同一份首领门前的存档出发，包括随机数位置。
Result Replay(const RunSave& save, const std::string& original) {
  auto maps = GenerateCampaign(save.seed);
  auto chapter = ChapterDefinitions().at(1);
  if (original == AbyssShade::kId) chapter.boss_fight = {MoonCarp::kId};
  std::mt19937 seeds(save.seed);
  seeds.discard(1);  // 第一章
  maps[1] = GenerateChapterMap(chapter, 2, seeds());
  auto replay = AdventureRun::Restore(GameContent::Instance(), std::move(maps), save);
  if (!replay || EncodeRunSave(replay->Save()) != EncodeRunSave(save))
    throw std::runtime_error("replay differs at boss entrance");
  Result alt = Run(*replay, nullptr, nullptr, false);
  if (alt.boss.empty() || alt.boss == original || alt.entry_hp != save.hp)
    throw std::runtime_error("wrong boss or entry hp");
  return alt;
}

void WriteRow(std::ostream& out, const std::string& role, unsigned seed,
              const std::string& route, const Result& result) {
  out << role << ',' << seed << ',' << route << ',' << result.finished << ','
      << result.loss_floor << ',' << result.boss << ',' << result.entry_hp
      << ',' << result.third_hp << ',' << result.third_max << ','
      << result.charges << ',' << result.breaks << '\n';
}

int Simulate(int argc, char** argv) {
  const int count = argc > 1 ? std::stoi(argv[1]) : 100;
  const unsigned start = argc > 2 ? static_cast<unsigned>(std::stoul(argv[2])) : 0;
  const int step = argc > 3 ? std::stoi(argv[3]) : 1;
  const std::string mode = argc > 4 ? argv[4] : "normal";
  const std::string prefix = argc > 5 ? argv[5] : "";
  // 只换战后候选，沿用相同的选牌与出牌策略，便于比较不同流派。
  const std::size_t build_index = mode == "path1" ? 1 : (mode == "path2" ? 2 : 0);
  if (count <= 0 || step <= 0 || argc > 6 ||
      (mode != "normal" && mode != "paired" && mode != "sample" && build_index == 0) ||
      (prefix.empty() && (mode == "paired" || mode == "sample")))
    throw std::invalid_argument("count start step [normal|paired|sample|path1|path2] [csv_prefix]");

  const bool report = !prefix.empty();
  CardStats stats;
  std::ofstream runs;
  if (report) {
    runs.exceptions(std::ios::badbit | std::ios::failbit);
    runs.open(prefix + "-runs.csv");
    runs << "role,seed,route,completed,loss_floor,boss,entry_hp,third_hp,"
            "third_max,charges,breaks\n";
  }

  const auto& content = GameContent::Instance();
  for (const auto& role : content.character_ids()) {
    int results[4] = {};
    for (int i = 0; i < count; ++i) {
      const unsigned seed = start + static_cast<unsigned>(i) * step;
      AdventureRun run(content, GenerateCampaign(seed), role, seed);
      RunSave save;
      const Result result = Run(run, report ? &stats : nullptr,
                                mode == "paired" ? &save : nullptr, mode == "sample",
                                build_index);
      ++results[result.finished];
      if (report) WriteRow(runs, role, seed, "main", result);
      if (mode == "paired" && !result.boss.empty())
        WriteRow(runs, role, seed, "replay", Replay(save, result.boss));
    }
    std::cout << role << " losses " << results[0] << "/" << results[1] << "/"
              << results[2] << " wins " << results[3] << "/" << count << std::endl;
  }
  if (report) {
    runs.close();
    std::ofstream cards;
    cards.exceptions(std::ios::badbit | std::ios::failbit);
    cards.open(prefix + "-cards.csv");
    stats.Write(cards);
    cards.close();
  }
  return 0;
}
}  // namespace

int main(int argc, char** argv) {
  try {
    return Simulate(argc, argv);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
