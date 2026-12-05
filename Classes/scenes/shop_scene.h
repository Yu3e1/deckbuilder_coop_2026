// 墨坊：用墨锭买牌、买遗物，或者花钱从牌组里删掉一张牌。
#ifndef CLASSES_SCENES_SHOP_SCENE_H_
#define CLASSES_SCENES_SHOP_SCENE_H_

#include <functional>

#include "cocos2d.h"
#include "scenes/adventure_flow.h"
#include "ui/hover_tips.h"

namespace deckbuilder {

// 卖什么、多少钱、买不买得起都由 AdventureRun 决定；这里每次点击只调用
// 一次 BuyCard / BuyRelic / BuyRemoval / LeaveShop，然后按最新状态重画。
class ShopScene : public cocos2d::Scene {
 public:
  static ShopScene* Create(const AdventureRunPtr& run);

  void update(float delta) override;

 private:
  ShopScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
  void Refresh();
  void DrawGoods();
  // 盖在上面的一层：从牌组里挑一张牌删掉。
  void DrawRemovalPicker();
  // 点击回调里只把要做的事记下来，下一帧的 update 再执行并重画，
  // 避免在按钮自己的回调里把按钮删掉。
  void Queue(std::function<void()> action);

  AdventureRunPtr run_;
  std::function<void()> pending_action_;
  bool choosing_removal_ = false;
  bool leaving_ = false;

  // 由场景节点树持有。
  cocos2d::Node* dynamic_layer_ = nullptr;
  // 鼠标移到牌上时解释牌面里的词。
  HoverTips* tips_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_SHOP_SCENE_H_
