// 画一张牌：宣纸色的牌面，四周是按类型上色的边框，费用是一枚朱红的印。
// 大牌面（选牌、墨坊）、手牌（战斗）和小牌面（牌组一览）都在这里，
// 三处用的是同一套画法，只是尺寸不同。
#ifndef CLASSES_UI_CARD_VIEW_H_
#define CLASSES_UI_CARD_VIEW_H_

#include <string>

#include "cocos2d.h"
#include "core/battle/battle_snapshot.h"
#include "core/card/card.h"
#include "core/common/types.h"
#include "ui/CocosGUI.h"

namespace deckbuilder {

// 画一张牌需要的全部内容。战斗里的手牌来自快照（CardSnapshot），其它界面
// 来自卡牌定义（Card），先转成这个结构体，画的代码就只需要写一份。
struct CardFace {
  std::string id;
  int cost = 0;
  std::string name;
  std::string description;
  CardType type = CardType::kAttack;
  CardRarity rarity = CardRarity::kStarter;
  TargetType target_type = TargetType::kNone;
  Stroke stroke = Stroke::kNone;
  // 这张牌的笔画正好是字帖要写的下一笔：笔画小方块画成金色。
  bool stroke_wanted = false;
  // 现在打不出（能量不够，或者是不能打的废牌）：整张牌发灰。
  bool dimmed = false;
  // 被选中：边框换成金色。
  bool selected = false;
};

CardFace FaceOf(const Card& card);
CardFace FaceOf(const CardSnapshot& card);

// 牌的边框颜色：攻击牌朱红，技能牌靛蓝，废牌暗紫。
cocos2d::Color3B CardColor(const CardFace& face);

// 大牌面：费用、名字、「攻击 · 稀有」一行、效果说明、目标说明，
// 右上角是这张牌带的笔画。各处的大小随 size 的宽度按比例缩放
// （以 300 宽为基准）。最下面留出一条边框色的窄带，调用方可以自己加
// 「点击选这张」「45 墨锭」之类。dimmed 为 true 时整张牌发灰（卖掉了）。
cocos2d::ui::Layout* MakeCardPanel(const Card& card, const cocos2d::Size& size,
                                   bool dimmed = false);

// 战斗里的手牌：内容和大牌面一样，排得更紧。
cocos2d::ui::Layout* MakeHandCard(const CardFace& face,
                                  const cocos2d::Size& size);

// 小牌面：只有费用、名字、笔画和效果说明，用在牌组一览里。
// frame 是边框颜色，调用方用它表示选中、不可选。
cocos2d::ui::Layout* MakeSmallCard(const Card& card, const cocos2d::Size& size,
                                   const cocos2d::Color3B& frame);

// 打开或关掉一张牌四周的金色光晕（鼠标指着它时用）。card_panel 是上面
// 几个 Make 函数返回的牌面；不是牌面时什么也不做。
void SetCardGlow(cocos2d::Node* card_panel, bool on);

}  // namespace deckbuilder

#endif  // CLASSES_UI_CARD_VIEW_H_
