// 战后选牌：从几张奖励牌里选一张加入牌组，也可以不拿。
#ifndef CLASSES_SCENES_REWARD_SCENE_H_
#define CLASSES_SCENES_REWARD_SCENE_H_

#include "cocos2d.h"
#include "scenes/adventure_flow.h"

namespace deckbuilder {

class HoverTips;

// 出现哪几张牌由 AdventureRun 决定，这里只负责显示和把玩家的选择交回去。
class RewardScene : public cocos2d::Scene {
 public:
  static RewardScene* Create(const AdventureRunPtr& run);

 private:
  RewardScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
  void update(float delta) override;
  void Refresh();

  AdventureRunPtr run_;
  cocos2d::Node* choices_ = nullptr;
  HoverTips* tips_ = nullptr;
  int pending_path_ = -1;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_REWARD_SCENE_H_
