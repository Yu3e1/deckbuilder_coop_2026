// 单机战斗控制器。
#ifndef CLASSES_CORE_BATTLE_LOCAL_BATTLE_CONTROLLER_H_
#define CLASSES_CORE_BATTLE_LOCAL_BATTLE_CONTROLLER_H_

#include <memory>

#include "core/battle/battle.h"
#include "core/battle/battle_controller.h"

namespace deckbuilder {

// 直接持有 Battle：Submit 立即执行命令，并在返回前同步通知界面。
class LocalBattleController : public BattleController {
 public:
  explicit LocalBattleController(std::unique_ptr<Battle> battle,
                                 PlayerIndex local_player = 0);

  // 开始战斗，并把开场产生的事件和首个快照通知给界面。
  // 先 set_observer 再调用 Start，界面才收得到开场事件。
  void Start();

  void Submit(const Command& command) override;
  const BattleSnapshot& snapshot() const override { return snapshot_; }
  PlayerIndex local_player() const override { return local_player_; }

  // 战斗结束后冒险模式用它读取玩家剩余生命。
  const Battle& battle() const { return *battle_; }

 private:
  // 把序号大于 after_sequence 的事件和最新快照发给界面。
  void Publish(int after_sequence);

  std::unique_ptr<Battle> battle_;
  PlayerIndex local_player_;
  BattleSnapshot snapshot_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_LOCAL_BATTLE_CONTROLLER_H_
