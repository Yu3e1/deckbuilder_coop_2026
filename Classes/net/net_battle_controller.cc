#include "net/net_battle_controller.h"

#include <utility>
#include <vector>

namespace deckbuilder {

constexpr PlayerIndex HostBattleController::kHostPlayer;

HostBattleController::HostBattleController(Room* room) : room_(room) {}

void HostBattleController::Submit(const Command& command) {
  room_->Submit(command);
}

const BattleSnapshot& HostBattleController::snapshot() const {
  return room_->snapshot();
}

ClientBattleController::ClientBattleController(MessageChannel* host,
                                               PlayerIndex local_player)
    : host_(host), local_player_(local_player) {}

void ClientBattleController::Submit(const Command& command) {
  // 客机不在本地校验：是否合法只由房主决定，结果通过消息返回。
  host_->Send(Message::PlayerCommand(command));
}

void ClientBattleController::HandleMessage(const Message& message) {
  switch (message.type) {
    case MessageType::kBattleStart:
    case MessageType::kStateUpdate:
      snapshot_ = message.snapshot;
      if (observer() != nullptr) {
        for (const BattleEvent& event : message.events) {
          observer()->OnBattleEvent(event);
        }
        observer()->OnSnapshot(snapshot_);
      }
      break;
    case MessageType::kCommandRejected:
      if (observer() != nullptr) {
        observer()->OnCommandRejected(message.reject_reason);
      }
      break;
    default:
      break;  // 其他消息与战斗无关，由 ClientSession 处理。
  }
}

}  // namespace deckbuilder
