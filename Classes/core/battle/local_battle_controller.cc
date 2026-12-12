#include "core/battle/local_battle_controller.h"

#include <utility>

namespace deckbuilder {

LocalBattleController::LocalBattleController(std::unique_ptr<Battle> battle,
                                             PlayerIndex local_player)
    : battle_(std::move(battle)), local_player_(local_player) {
  snapshot_ = battle_->Snapshot();
}

void LocalBattleController::Start() {
  battle_->Start();
  Publish(0);
}

void LocalBattleController::Submit(const Command& command) {
  const int before = battle_->log().last_sequence();
  const CommandResult result = battle_->Execute(command);
  if (!result.ok()) {
    if (observer() != nullptr) {
      observer()->OnCommandRejected(result.reason);
    }
    return;
  }
  Publish(before);
}

void LocalBattleController::Publish(int after_sequence) {
  snapshot_ = battle_->Snapshot();
  if (observer() == nullptr) {
    return;
  }
  for (const BattleEvent& event : battle_->log().EventsAfter(after_sequence)) {
    observer()->OnBattleEvent(event);
  }
  observer()->OnSnapshot(snapshot_);
}

}  // namespace deckbuilder
