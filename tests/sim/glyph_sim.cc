// 「成字」玩法的数值模拟：让一个固定的简单打法用初始牌组打很多场战斗，
// 统计每场平均写成几个字、每个字的写成率、搁笔换字的次数。
//
// 用来调数值，不是单元测试：不判断对错，只打印统计表。种子是固定的，
// 同一份代码每次运行结果完全一样，所以改数值前后可以直接对比。
//
//   cmake --build build-tests --config Debug --target glyph_sim
//   build-tests/glyph_sim          （Windows 上是
//   build-tests\Debug\glyph_sim.exe） build-tests/glyph_sim 1000 （每种配置打
//   1000 场，默认 300）
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/battle/battle.h"
#include "core/content/game_content.h"
#include "core/glyph/glyph.h"

namespace {

using namespace deckbuilder;  // NOLINT: 只在这个小工具里使用。

// 第一章会遇到的三场普通战斗，按种子轮流打。
const std::vector<std::vector<std::string>>& Fights() {
  static const std::vector<std::vector<std::string>> fights = {
      {"paper_wraith"},
      {"paper_wraith", "ink_moth"},
      {"bookworm", "bookworm", "bookworm"},
  };
  return fights;
}

struct GlyphStats {
  int appeared = 0;   // 轮到这个字的次数
  int completed = 0;  // 写成的次数
};

struct Stats {
  int battles = 0;
  int wins = 0;
  long turns = 0;
  long completed = 0;  // 写成的字的总数
  long skipped = 0;    // 搁笔换字的总次数
  std::map<std::string, GlyphStats> glyphs;
};

// 血最少（算上护盾）的存活敌人，没有时返回 kNoTarget。
int WeakestEnemy(const BattleSnapshot& snapshot) {
  int target = kNoTarget;
  int lowest = 0;
  for (std::size_t i = 0; i < snapshot.enemies.size(); ++i) {
    const EnemySnapshot& enemy = snapshot.enemies[i];
    if (!enemy.alive) {
      continue;
    }
    const int toughness = enemy.hp + enemy.block;
    if (target == kNoTarget || toughness < lowest) {
      target = static_cast<int>(i);
      lowest = toughness;
    }
  }
  return target;
}

// 简单打法：手里有带着「下一笔」的牌就先出它，否则出最左边一张能出的牌。
// 返回是否出了牌。
bool PlayOneCard(Battle& battle, PlayerIndex player) {
  const BattleSnapshot snapshot = battle.Snapshot();
  const PlayerSnapshot& me = snapshot.players[static_cast<std::size_t>(player)];
  if (!me.alive || me.ended_turn) {
    return false;
  }
  Stroke wanted = Stroke::kNone;
  const CopybookSnapshot& book = snapshot.copybook;
  if (book.active &&
      static_cast<std::size_t>(book.progress) < book.current.strokes.size()) {
    wanted = book.current.strokes[static_cast<std::size_t>(book.progress)];
  }
  const int target = WeakestEnemy(snapshot);
  int pick = -1;
  for (std::size_t i = 0; i < me.hand.size(); ++i) {
    const Command command =
        Command::PlayCard(player, static_cast<int>(i), target);
    if (battle.Validate(command) != RejectReason::kNone) {
      continue;
    }
    if (pick < 0) {
      pick = static_cast<int>(i);
    }
    if (wanted != Stroke::kNone && me.hand[i].stroke == wanted) {
      pick = static_cast<int>(i);
      break;
    }
  }
  if (pick < 0) {
    return false;
  }
  battle.Execute(Command::PlayCard(player, pick, target));
  return true;
}

void PlayBattle(Battle& battle, Stats* stats) {
  battle.Start();
  const std::size_t player_count = battle.Snapshot().players.size();
  // 上限只是为了保证一定会结束。
  for (int step = 0; step < 5000 && !battle.IsOver(); ++step) {
    bool played = false;
    for (std::size_t i = 0; i < player_count && !battle.IsOver(); ++i) {
      played = PlayOneCard(battle, static_cast<PlayerIndex>(i)) || played;
    }
    if (played) {
      continue;
    }
    for (std::size_t i = 0; i < player_count && !battle.IsOver(); ++i) {
      battle.Execute(Command::EndTurn(static_cast<PlayerIndex>(i)));
    }
  }

  const BattleSnapshot end = battle.Snapshot();
  ++stats->battles;
  stats->wins += end.phase == BattlePhase::kVictory ? 1 : 0;
  stats->turns += end.turn_number;
  for (const BattleEvent& event : battle.log().events()) {
    if (event.type == EventType::kGlyphChanged && !event.detail.empty()) {
      ++stats->glyphs[event.detail].appeared;
      stats->skipped += event.value == 1 ? 1 : 0;
    } else if (event.type == EventType::kGlyphCompleted) {
      ++stats->glyphs[event.detail].completed;
      ++stats->completed;
    }
  }
}

Stats Simulate(const std::vector<std::string>& character_ids, int battles) {
  const GameContent& content = GameContent::Instance();
  std::vector<PlayerSetup> players;
  for (const std::string& id : character_ids) {
    PlayerSetup setup;
    setup.character_id = id;  // 牌组留空：用初始牌组，不带遗物
    players.push_back(setup);
  }
  Stats stats;
  for (int i = 0; i < battles; ++i) {
    const std::uint32_t seed = static_cast<std::uint32_t>(i + 1);
    const auto& fight = Fights()[static_cast<std::size_t>(i) % Fights().size()];
    std::unique_ptr<Battle> battle = content.CreateBattle(players, fight, seed);
    PlayBattle(*battle, &stats);
  }
  return stats;
}

double Average(long total, int count) {
  return count == 0 ? 0.0 : static_cast<double>(total) / count;
}

void Print(const std::string& title, const Stats& stats) {
  std::cout << std::fixed << std::setprecision(2);
  std::cout << "== " << title << " ==\n"
            << "  场数 " << stats.battles << "，胜率 "
            << stats.wins * 100 / stats.battles << "%，平均 "
            << Average(stats.turns, stats.battles) << " 回合\n"
            << "  每场写成 " << Average(stats.completed, stats.battles)
            << " 个字，搁笔换字 " << Average(stats.skipped, stats.battles)
            << " 次\n";
  // 按字表的顺序列出每个字：轮到几次、写成几次、写成率。
  for (const auto& glyph : AllGlyphs()) {
    const auto found = stats.glyphs.find(glyph->name());
    if (found == stats.glyphs.end()) {
      continue;  // 初始牌组写不出来的字不会出现
    }
    const GlyphStats& one = found->second;
    std::cout << "    " << glyph->name() << "（" << glyph->StrokeText()
              << "）  轮到 " << one.appeared << "  写成 " << one.completed
              << "  写成率 " << one.completed * 100 / one.appeared << "%\n";
  }
}

}  // namespace

int main(int argc, char** argv) {
  const int battles = argc > 1 ? std::atoi(argv[1]) : 300;
  if (battles <= 0) {
    std::cerr << "用法：glyph_sim [每种配置的场数]\n";
    return 1;
  }
  Print("单人 砚卫", Simulate({"inkguard"}, battles));
  Print("单人 蚀师", Simulate({"blightscribe"}, battles));
  Print("双人 砚卫 + 蚀师", Simulate({"inkguard", "blightscribe"}, battles));
  return 0;
}
