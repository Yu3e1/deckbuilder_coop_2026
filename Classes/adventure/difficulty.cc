#include "adventure/difficulty.h"

#include <algorithm>

namespace deckbuilder {

namespace {

// 每一级新加的规则用到的数值。
constexpr int kHardEnemyHpPercent = 115;
constexpr int kHardBattleGoldPercent = 75;
constexpr int kHardChapterHealPercent = 20;
constexpr int kHardEliteStrength = 2;
constexpr int kHardBlotPages = 1;

}  // namespace

int ClampDifficulty(int difficulty) {
  return std::max(0, std::min(difficulty, kMaxDifficulty));
}

DifficultyRules RulesFor(int difficulty) {
  const int level = ClampDifficulty(difficulty);
  DifficultyRules rules;
  if (level >= 1) {
    rules.enemy_hp_percent = kHardEnemyHpPercent;
  }
  if (level >= 2) {
    rules.battle_gold_percent = kHardBattleGoldPercent;
  }
  if (level >= 3) {
    rules.chapter_heal_percent = kHardChapterHealPercent;
  }
  if (level >= 4) {
    rules.elite_strength = kHardEliteStrength;
  }
  if (level >= 5) {
    rules.starting_blot_pages = kHardBlotPages;
  }
  return rules;
}

std::string DifficultyName(int difficulty) {
  return "墨重 " + std::to_string(ClampDifficulty(difficulty));
}

std::string DifficultyRuleText(int level) {
  switch (level) {
    case 1:
      return "敌人的生命多 " + std::to_string(kHardEnemyHpPercent - 100) + "%";
    case 2:
      return "战斗给的墨锭少 " + std::to_string(100 - kHardBattleGoldPercent) +
             "%";
    case 3:
      return "进入下一章时只回复 " + std::to_string(kHardChapterHealPercent) +
             "% 生命";
    case 4:
      return "精英和首领开场带 " + std::to_string(kHardEliteStrength) +
             " 层蓄力";
    case 5:
      return "开局牌组里多 " + std::to_string(kHardBlotPages) + " 张污页";
    default:
      return "";
  }
}

std::vector<std::string> DifficultyRuleTexts(int difficulty) {
  std::vector<std::string> texts;
  for (int level = 1; level <= ClampDifficulty(difficulty); ++level) {
    texts.push_back(DifficultyRuleText(level));
  }
  return texts;
}

}  // namespace deckbuilder
