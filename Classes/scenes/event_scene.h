// 奇遇：一段文字加几个选项，选完回到地图。
#ifndef CLASSES_SCENES_EVENT_SCENE_H_
#define CLASSES_SCENES_EVENT_SCENE_H_

#include "cocos2d.h"
#include "scenes/adventure_flow.h"

namespace deckbuilder {

// 是哪个奇遇、每个选项现在能不能选都由 AdventureRun 决定，这里只负责
// 显示，并把玩家点的选项交回去。结果写在回到地图后的那行说明里。
class EventScene : public cocos2d::Scene {
 public:
  static EventScene* Create(const AdventureRunPtr& run);

 private:
  EventScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_EVENT_SCENE_H_
