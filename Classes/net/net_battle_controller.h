// 联机时的两种战斗控制器：房主一侧和客机一侧。
#ifndef CLASSES_NET_NET_BATTLE_CONTROLLER_H_
#define CLASSES_NET_NET_BATTLE_CONTROLLER_H_

#include "core/battle/battle_controller.h"
#include "net/channel.h"
#include "net/room.h"

namespace deckbuilder {

// 主机权威：只有房主这边有 Battle（在 Room 里），所有命令都在那里校验和
// 结算。本类是房主的战斗界面用的入口：把房主本人的命令交给房间，
// 从房间读最新的快照。
//
// 房主是 0 号玩家。命令里的 player 字段一律由房间按「命令从哪里来」重新
// 填写，不相信对方发来的值，所以客机没有办法冒充房主出牌。
//
// 战斗事件和快照由房间直接交给界面（Room::set_local_observer），不经过
// 本类的 observer。
class HostBattleController : public BattleController {
 public:
  // room 由 HostSession 拥有，必须比本对象活得久。
  explicit HostBattleController(Room* room);

  // 房主自己的命令。被拒绝时界面会收到 OnCommandRejected。
  void Submit(const Command& command) override;

  const BattleSnapshot& snapshot() const override;
  PlayerIndex local_player() const override { return kHostPlayer; }

  static constexpr PlayerIndex kHostPlayer = 0;

 private:
  Room* room_;
};

// 客机一侧没有 Battle，只做两件事：
// 把本机玩家的命令发给主机；把主机发来的事件和快照转交给界面。
// 界面代码和单机时完全一样，因为它只认识 BattleController 和 BattleSnapshot。
class ClientBattleController : public BattleController {
 public:
  // host 由 ClientSession 拥有，必须比本对象活得久。
  // local_player：本机是几号玩家，由主机在 kWelcome 里分配。
  ClientBattleController(MessageChannel* host, PlayerIndex local_player);

  void Submit(const Command& command) override;
  // 处理房主发来的 kBattleStart、kStateUpdate、kCommandRejected。
  void HandleMessage(const Message& message);

  const BattleSnapshot& snapshot() const override { return snapshot_; }
  PlayerIndex local_player() const override { return local_player_; }

 private:
  MessageChannel* host_;
  PlayerIndex local_player_;
  BattleSnapshot snapshot_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_NET_BATTLE_CONTROLLER_H_
