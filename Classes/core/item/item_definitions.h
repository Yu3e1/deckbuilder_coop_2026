// 一次性道具「墨丸」的定义（数据）。
#ifndef CLASSES_CORE_ITEM_ITEM_DEFINITIONS_H_
#define CLASSES_CORE_ITEM_ITEM_DEFINITIONS_H_

#include <cstddef>
#include <string>
#include <vector>

#include "core/card/card.h"

namespace deckbuilder {

// 一名玩家身上最多带几颗墨丸。
constexpr std::size_t kMaxItems = 3;

// 墨丸在规则上是一张「不在牌堆里的牌」：用的是和卡牌一样的效果类，
// 所以定义也用 Card，只是放在单独的一个库里，不会被抽到，也不会出现
// 在奖励牌里。它和牌的区别都写在 Battle::UseItem 里：不花能量、不算
// 出牌、不带笔画、不触发遗物，用掉就没有了。
//
// 把全部 9 种墨丸加入 library。
void RegisterAllItems(CardLibrary& library);

// 全部墨丸的 id，按图鉴顺序。
std::vector<std::string> AllItemIds();

}  // namespace deckbuilder

#endif  // CLASSES_CORE_ITEM_ITEM_DEFINITIONS_H_
