// 词语解释：牌面和状态里出现的「护盾」「中毒」「晕墨」这些词是什么意思。
// 鼠标移到牌、敌人、角色身上时弹出的说明用它。规则以 docs/design.md
// 3.2 节为准，这里只是把规则写成玩家看的一句话。
#ifndef CLASSES_UI_GLOSSARY_H_
#define CLASSES_UI_GLOSSARY_H_

#include <string>

#include "core/common/types.h"

namespace deckbuilder {

// 一段牌面文字里出现的词的解释，每个词一行，例如
// 「纸裂：受到的攻击伤害变成 150%，自己的回合开始时减 1 层」。
// 一个词都没有时返回空字符串。
std::string KeywordNotes(const std::string& description);

// 一个单位身上现有状态的解释，每种一行，带上现在的层数。
// 一种都没有时返回空字符串。
std::string StatusNotes(int block, int poison, int strength, int daze,
                        int fracture);

// 牌上的笔画小方块的解释。wanted：这一笔正好是字帖现在要写的。
// 牌不带笔画时返回空字符串。
std::string StrokeNote(Stroke stroke, bool wanted);

}  // namespace deckbuilder

#endif  // CLASSES_UI_GLOSSARY_H_
