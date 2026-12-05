// 挑遗物：宝箱（或其它节点）拿出几个遗物，玩家选一个带走。
#ifndef CLASSES_SCENES_RELIC_CHOICE_SCENE_H_
#define CLASSES_SCENES_RELIC_CHOICE_SCENE_H_

#include "cocos2d.h"
#include "scenes/adventure_flow.h"

namespace deckbuilder {

// 出现哪几个遗物由 AdventureRun 决定，这里只负责显示和把玩家的选择交回去。
// 遗物没有坏处，所以没有「不拿」按钮。
class RelicChoiceScene : public cocos2d::Scene {
 public:
  static RelicChoiceScene* Create(const AdventureRunPtr& run);

 private:
  RelicChoiceScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_RELIC_CHOICE_SCENE_H_
