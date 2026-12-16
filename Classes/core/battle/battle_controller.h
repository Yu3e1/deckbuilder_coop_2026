// 战斗界面与战斗规则之间的接口。
#ifndef CLASSES_CORE_BATTLE_BATTLE_CONTROLLER_H_
#define CLASSES_CORE_BATTLE_BATTLE_CONTROLLER_H_

#include "core/battle/battle_event.h"
#include "core/battle/battle_snapshot.h"
#include "core/battle/command.h"
#include "core/common/types.h"

namespace deckbuilder {

// 战斗界面实现这个接口来接收通知。
class BattleObserver {
 public:
  virtual ~BattleObserver() = default;

  // 新产生一条事件（按序号顺序）。用于日志面板和动画。
  virtual void OnBattleEvent(const BattleEvent& event) = 0;
  // 一条命令处理完后的最新状态。界面据此整体刷新。
  virtual void OnSnapshot(const BattleSnapshot& snapshot) = 0;
  // 本机玩家的命令被拒绝。界面弹出 ToMessage(reason)。
  virtual void OnCommandRejected(RejectReason reason) = 0;
};

// 战斗界面只认识这个抽象类，不知道自己是在单机还是联机（多态）：
//   LocalBattleController  单机：直接持有 Battle，Submit 立即执行；
//   HostBattleController   房主把命令交给本机的 Room。Room 持有 Battle，
//                          统一处理所有玩家的命令并广播结果。
//   ClientBattleController 客机只保存快照。Submit 把命令发给主机，
//                          收到主机的事件和快照后再通知界面。
// 增加一种新的对战方式（例如回放）只需要再写一个子类，界面不用改。
class BattleController {
 public:
  virtual ~BattleController() = default;

  // 提交本机玩家的命令。结果通过 observer 异步或同步返回。
  virtual void Submit(const Command& command) = 0;
  // 当前最新的战斗状态。
  virtual const BattleSnapshot& snapshot() const = 0;
  // 本机操作的是哪名玩家。
  virtual PlayerIndex local_player() const = 0;

  // observer 的生命周期由界面管理；界面销毁前要调用 set_observer(nullptr)。
  void set_observer(BattleObserver* observer) { observer_ = observer; }

 protected:
  BattleObserver* observer() const { return observer_; }

 private:
  BattleObserver* observer_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_CONTROLLER_H_
