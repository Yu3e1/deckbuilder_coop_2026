#ifndef CLASSES_UI_BATTLE_INPUT_H_
#define CLASSES_UI_BATTLE_INPUT_H_

#include <string>

#include "core/battle/battle_event.h"
#include "core/battle/command.h"

namespace deckbuilder {

// 点击和提交可能跨帧。客机还要等服务器结算自己的命令，不能把队友的
// 更新误认为确认，否则同一个手牌下标可能已经换成了下一张牌。
class BattleInput {
 public:
  bool busy() const { return state_ != State::kIdle; }
  bool queued() const { return state_ == State::kQueued; }
  bool waiting() const { return state_ == State::kWaiting; }

  const char* PendingLabel() const {
    if (!waiting()) return "";
    switch (command_.type) {
      case CommandType::kPlayCard: return "出牌确认中";
      case CommandType::kPassCard: return "递牌确认中";
      case CommandType::kUseItem: return "墨丸确认中";
      case CommandType::kEndTurn: return "回合确认中";
    }
    return "等待确认";
  }

  bool Queue(const Command& command) {
    if (busy()) return false;
    command_ = command;
    state_ = State::kQueued;
    return true;
  }

  Command Take(bool wait_for_server) {
    state_ = wait_for_server ? State::kWaiting : State::kIdle;
    return command_;
  }

  void Observe(const BattleEvent& event, const std::string& player) {
    if (!waiting() || event.source != player) return;
    if ((command_.type == CommandType::kPlayCard && event.type == EventType::kCardPlayed) ||
        (command_.type == CommandType::kPassCard && event.type == EventType::kCardPassed) ||
        (command_.type == CommandType::kUseItem && event.type == EventType::kItemUsed) ||
        (command_.type == CommandType::kEndTurn && event.type == EventType::kTurnEnd)) {
      Reset();
    }
  }

  // 断线时只撤回还没发出的操作。已发出的仍等服务端确认，避免恢复后重复执行。
  bool CancelUnsent() {
    if (!queued()) return false;
    Reset();
    return true;
  }

  void Reset() { state_ = State::kIdle; }

 private:
  enum class State { kIdle, kQueued, kWaiting };
  State state_ = State::kIdle;
  Command command_;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_BATTLE_INPUT_H_
