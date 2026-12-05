// 冒险结算：打败首领或中途倒下后，显示这一局的路线、牌组和遗物。
// 联机冒险的结算多一行队伍，不记战绩；按钮换成「返回房间」和「离开」。
#ifndef CLASSES_SCENES_ADVENTURE_RESULT_SCENE_H_
#define CLASSES_SCENES_ADVENTURE_RESULT_SCENE_H_

#include "cocos2d.h"
#include "scenes/adventure_flow.h"
#include "scenes/online_context.h"

namespace deckbuilder {

class AdventureResultScene : public cocos2d::Scene {
 public:
  // unlocked_difficulty：这一局通关后新解锁的难度；没有新解锁时传 -1。
  static AdventureResultScene* Create(const AdventureRunPtr& run,
                                      int unlocked_difficulty);

 private:
  AdventureResultScene() = default;

  // 联机冒险时每帧推一下会话：主机带大家回房间了就换到房间界面。
  void update(float delta) override;
  bool InitWithRun(const AdventureRunPtr& run, int unlocked_difficulty);

  AdventureRunPtr run_;
  // 联机冒险时是这次联机（会话），否则里面的会话是空的。
  OnlineContext coop_;
  bool leaving_ = false;
  // 由场景节点树持有。联机时写「等房主……」「连接已断开」的那一行。
  cocos2d::Label* coop_note_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ADVENTURE_RESULT_SCENE_H_
