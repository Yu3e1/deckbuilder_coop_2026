#include "ui/glossary.h"

#include <cstddef>

namespace deckbuilder {

namespace {

struct Keyword {
  const char* word;
  const char* note;
};

// 按这个顺序找，也按这个顺序显示。
const Keyword kKeywords[] = {
    {"护盾", "护盾：挡住攻击伤害，自己的回合开始时清零"},
    {"中毒",
     "中毒：自己的回合开始时受到等于层数的伤害（护盾挡不住），然后减 1 层"},
    {"蓄力", "蓄力：每层让每次攻击的伤害加 1，这场战斗里不会减少"},
    {"晕墨", "晕墨：造成的攻击伤害变成 75%，自己的回合结束时减 1 层"},
    {"纸裂", "纸裂：受到的攻击伤害变成 150%，自己的回合开始时减 1 层"},
    {"队友", "队友：单人时，或者队友已经倒下，改为作用在自己身上"},
    {"污页", "污页：废牌，不能打出，白占一个手牌位置"},
    {"墨渍", "墨渍：废牌，回合结束时还在手里就失去 2 点生命"},
};

// text 是不是以 suffix 结尾。
bool EndsWith(const std::string& text, const std::string& suffix) {
  return text.size() >= suffix.size() &&
         text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

void AppendLine(std::string& text, const std::string& line) {
  if (!text.empty()) {
    text += "\n";
  }
  text += line;
}

}  // namespace

std::string KeywordNotes(const std::string& description) {
  std::string notes;
  for (const Keyword& keyword : kKeywords) {
    if (description.find(keyword.word) != std::string::npos) {
      AppendLine(notes, keyword.note);
    }
  }
  // 「消耗」作为牌的特性总是写在牌面的最后；写在前面的「消耗目标的中毒」
  // 是另一个意思，不解释。
  if (EndsWith(description, "消耗") || EndsWith(description, "消耗。")) {
    AppendLine(notes, "消耗：打出后这场战斗里不再回到牌堆，下一场照常可用");
  }
  return notes;
}

std::string StatusNotes(int block, int poison, int strength, int daze,
                        int fracture) {
  std::string notes;
  if (block > 0) {
    AppendLine(notes, "护盾 " + std::to_string(block) + "：挡住接下来 " +
                          std::to_string(block) + " 点攻击伤害");
  }
  if (poison > 0) {
    AppendLine(notes, "中毒 " + std::to_string(poison) + "：回合开始时受到 " +
                          std::to_string(poison) + " 点伤害，然后减 1 层");
  }
  if (strength > 0) {
    AppendLine(notes, "蓄力 " + std::to_string(strength) +
                          "：每次攻击的伤害加 " + std::to_string(strength));
  }
  if (daze > 0) {
    AppendLine(notes, "晕墨 " + std::to_string(daze) +
                          "：造成的攻击伤害变成 75%，回合结束时减 1 层");
  }
  if (fracture > 0) {
    AppendLine(notes, "纸裂 " + std::to_string(fracture) +
                          "：受到的攻击伤害变成 150%，回合开始时减 1 层");
  }
  return notes;
}

std::string StrokeNote(Stroke stroke, bool wanted) {
  if (stroke == Stroke::kNone) {
    return "";
  }
  const std::string name = ToName(stroke);
  if (wanted) {
    return "笔画「" + name +
           "」：正好是字帖现在要写的一笔，打出这张牌字就多写一笔";
  }
  return "笔画「" + name + "」：字帖写到这一笔时打出，字就多写一笔";
}

}  // namespace deckbuilder
