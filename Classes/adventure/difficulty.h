// 冒险的难度阶梯「墨重」：0 到 5 级，每升一级在前一级的基础上多一条规则。
#ifndef CLASSES_ADVENTURE_DIFFICULTY_H_
#define CLASSES_ADVENTURE_DIFFICULTY_H_

#include <string>
#include <vector>

namespace deckbuilder {

constexpr int kMaxDifficulty = 5;

// 某一级难度下生效的全部数值。每一项的默认值是 0 级（不加难度）时的值。
struct DifficultyRules {
  // 1 级起：敌人的生命变成这个百分比。
  int enemy_hp_percent = 100;
  // 2 级起：战斗给的墨锭变成这个百分比（向下取整）。
  int battle_gold_percent = 100;
  // 3 级起：进入下一章时回复的生命（占上限的百分比）。
  int chapter_heal_percent = 40;
  // 4 级起：精英和首领开场自带的蓄力层数。
  int elite_strength = 0;
  // 5 级：开局牌组里多几张废牌「污页」。
  int starting_blot_pages = 0;
};

// 把难度截到 0 ~ kMaxDifficulty 之间。
int ClampDifficulty(int difficulty);

// 某一级难度的规则。超出范围的难度先截到范围内。
DifficultyRules RulesFor(int difficulty);

// 显示用的名字：「墨重 0」到「墨重 5」。
std::string DifficultyName(int difficulty);

// 第 level 级（1 ~ kMaxDifficulty）新加的那一条规则，一句话。
std::string DifficultyRuleText(int level);

// 某一级难度下生效的全部规则，每条一句话；0 级时为空。
std::vector<std::string> DifficultyRuleTexts(int difficulty);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_DIFFICULTY_H_
