// 全部卡牌的定义（数据）。
#ifndef CLASSES_CORE_CARD_CARD_DEFINITIONS_H_
#define CLASSES_CORE_CARD_CARD_DEFINITIONS_H_

#include <string>
#include <vector>

#include "core/card/card.h"

namespace deckbuilder {

// 两种废牌的 id：敌人会在战斗中把它们塞进玩家的弃牌堆。
constexpr char kBlotPageId[] = "blot_page";  // 污页：不能打出
constexpr char kInkStainId[] = "ink_stain";  // 墨渍：留在手里会掉生命

// 把全部 49 种牌加入牌库：砚卫 18 种、蚀师 18 种、通用 11 种、废牌 2 种。
// 除废牌外每种牌另有一份精修版（id 加 "+"），数值与 docs/design.md 1.2 一致。
// 新增一张用现有效果的牌：在 card_definitions.cc 里加一条定义，
// 再把它的 id 加进某个角色的初始牌组、奖励牌池或通用牌池。
void RegisterAllCards(CardLibrary& library);

// 两名角色都能拿到的通用奖励牌。
std::vector<std::string> NeutralRewardCardIds();

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CARD_CARD_DEFINITIONS_H_
