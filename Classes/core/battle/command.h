// 玩家能对战斗发出的全部命令。
#ifndef CLASSES_CORE_BATTLE_COMMAND_H_
#define CLASSES_CORE_BATTLE_COMMAND_H_

#include "core/common/types.h"

namespace deckbuilder {

enum class CommandType {
  kPlayCard,
  kEndTurn,
  kPassCard,  // 递牌：把一张手牌交给一名队友（多人合作专用，每回合一次）
  kUseItem,   // 用掉一颗墨丸（一次性道具），不花能量
};

// 命令是纯数据：界面点击、联机消息最终都变成一个 Command 交给 Battle。
// 单机和联机因此走同一套校验和结算代码，联机时也只需要传这几个整数。
struct Command {
  CommandType type = CommandType::kEndTurn;
  PlayerIndex player = 0;
  // kPlayCard 和 kPassCard 使用：手牌下标（从 0 开始）。
  // kUseItem 使用：第几颗墨丸（从 0 开始）。
  int hand_index = 0;
  // kPlayCard、kUseItem 且需要指定敌人时使用：敌人下标。
  // 牌或墨丸的目标是「队友」时、以及 kPassCard：给哪一名队友（玩家编号），
  // kNoTarget 表示不指定，由 Battle 挑当前生命最少的那名队友。
  // 其余情况为 kNoTarget。
  int target_index = kNoTarget;

  static Command PlayCard(PlayerIndex player, int hand_index,
                          int target_index = kNoTarget) {
    Command command;
    command.type = CommandType::kPlayCard;
    command.player = player;
    command.hand_index = hand_index;
    command.target_index = target_index;
    return command;
  }

  static Command PassCard(PlayerIndex player, int hand_index,
                          int teammate = kNoTarget) {
    Command command;
    command.type = CommandType::kPassCard;
    command.player = player;
    command.hand_index = hand_index;
    command.target_index = teammate;
    return command;
  }

  static Command UseItem(PlayerIndex player, int item_index,
                         int target_index = kNoTarget) {
    Command command;
    command.type = CommandType::kUseItem;
    command.player = player;
    command.hand_index = item_index;
    command.target_index = target_index;
    return command;
  }

  static Command EndTurn(PlayerIndex player) {
    Command command;
    command.type = CommandType::kEndTurn;
    command.player = player;
    return command;
  }
};

// 执行一条命令的结果。被拒绝时战斗状态保证没有任何变化。
struct CommandResult {
  RejectReason reason = RejectReason::kNone;

  bool ok() const { return reason == RejectReason::kNone; }
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_COMMAND_H_
