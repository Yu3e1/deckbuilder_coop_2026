// 休整：回复生命，或者挑一张牌精修，二选一。
#ifndef CLASSES_SCENES_REST_SCENE_H_
#define CLASSES_SCENES_REST_SCENE_H_

#include <cstddef>

#include "cocos2d.h"
#include "scenes/adventure_flow.h"
#include "ui/deck_picker.h"

namespace deckbuilder {

// 画面上半部分是整个牌组，能精修的牌可以点；点一张后下面显示精修前后
// 的对比，再点「精修这张牌」才真正生效。哪些牌能精修、精修成什么由
// AdventureRun 和牌库决定，这里只负责显示。
class RestScene : public cocos2d::Scene {
 public:
  static RestScene* Create(const AdventureRunPtr& run);

 private:
  RestScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
  // 玩家在牌组里点了第 deck_index 张牌：显示精修前后的对比。
  void ShowPreview(std::size_t deck_index);

  AdventureRunPtr run_;
  std::size_t selected_ = DeckPicker::kNoSelection;
  bool leaving_ = false;

  // 由场景节点树持有。
  DeckPicker* picker_ = nullptr;
  cocos2d::Node* preview_layer_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_REST_SCENE_H_
