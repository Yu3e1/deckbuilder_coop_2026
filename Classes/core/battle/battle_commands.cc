// 玩家命令先校验，再结算。递牌转移手牌，出牌和使用墨丸才执行效果。
#include "core/battle/battle.h"

namespace deckbuilder {

CommandResult Battle::Execute(const Command& command) {
  CommandResult result;
  result.reason = Validate(command);
  if (!result.ok()) {
    return result;  // 被拒绝：到这里为止没有修改任何状态。
  }
  switch (command.type) {
    case CommandType::kPlayCard:
      PlayCard(command);
      break;
    case CommandType::kPassCard:
      PassCard(command);
      break;
    case CommandType::kUseItem:
      UseItem(command);
      break;
    case CommandType::kEndTurn:
      EndTurn(command.player);
      break;
  }
  return result;
}

RejectReason Battle::Validate(const Command& command) const {
  // 校验顺序固定：战斗是否结束 → 回合 → 牌的归属 → 能否打出 → 能量 → 目标。
  if (IsOver()) {
    return RejectReason::kBattleOver;
  }
  if (phase_ != BattlePhase::kPlayerTurn || command.player < 0 ||
      static_cast<std::size_t>(command.player) >= players_.size()) {
    return RejectReason::kNotYourTurn;
  }
  const std::size_t player_index = static_cast<std::size_t>(command.player);
  const PlayerCharacter& player = *players_[player_index];
  if (!player.IsAlive() || ended_turn_[player_index]) {
    return RejectReason::kNotYourTurn;
  }
  if (command.type == CommandType::kEndTurn) {
    return RejectReason::kNone;
  }
  const bool using_item = command.type == CommandType::kUseItem;
  const auto& cards = using_item ? player.items() : player.deck().hand();
  if (command.hand_index < 0 ||
      static_cast<std::size_t>(command.hand_index) >= cards.size()) {
    return using_item ? RejectReason::kNoSuchItem
                      : RejectReason::kCardNotInHand;
  }
  if (command.type == CommandType::kPassCard) {
    return ValidatePass(player_index, command.target_index);
  }

  const Card& card = *cards[static_cast<std::size_t>(command.hand_index)];
  if (!using_item) {
    const RejectReason reason = player.CheckPlay(card);
    if (reason != RejectReason::kNone) {
      return reason;
    }
  }
  return ValidateTarget(card.target_type(), player_index, command.target_index);
}

RejectReason Battle::ValidatePass(std::size_t player_index,
                                  int target_index) const {
  // 递牌：有没有队友、指定得对不对 → 本回合递过没有 → 队友结束回合没有
  // → 队友手牌满没满。
  const int teammate = ResolveTeammate(player_index, target_index);
  if (teammate == kBadTeammate) {
    return RejectReason::kInvalidTarget;
  }
  if (teammate < 0) {
    return RejectReason::kNoTeammate;
  }
  const std::size_t teammate_index = static_cast<std::size_t>(teammate);
  if (passed_card_[player_index]) {
    return RejectReason::kAlreadyPassed;
  }
  if (ended_turn_[teammate_index]) {
    return RejectReason::kTeammateTurnEnded;
  }
  if (players_[teammate_index]->deck().hand().size() >= Deck::kMaxHandSize) {
    return RejectReason::kTeammateHandFull;
  }
  return RejectReason::kNone;
}

RejectReason Battle::ValidateTarget(TargetType type, std::size_t player_index,
                                    int target_index) const {
  if (type == TargetType::kSingleEnemy && !IsAliveEnemyIndex(target_index)) {
    return RejectReason::kInvalidTarget;
  }
  // 给队友的牌：可以不指定；指定了就必须是一名存活的队友。
  if (type == TargetType::kAlly &&
      ResolveTeammate(player_index, target_index) == kBadTeammate) {
    return RejectReason::kInvalidTarget;
  }
  return RejectReason::kNone;
}

bool Battle::IsAliveEnemyIndex(int index) const {
  return index >= 0 && static_cast<std::size_t>(index) < enemies_.size() &&
         enemies_[static_cast<std::size_t>(index)]->IsAlive();
}

int Battle::DefaultTeammateIndex(std::size_t player_index) const {
  int best = -1;
  for (std::size_t i = 0; i < players_.size(); ++i) {
    if (i == player_index || !players_[i]->IsAlive()) {
      continue;
    }
    // 用严格小于：生命相同时保留编号小的。
    if (best < 0 ||
        players_[i]->hp() < players_[static_cast<std::size_t>(best)]->hp()) {
      best = static_cast<int>(i);
    }
  }
  return best;
}

int Battle::ResolveTeammate(std::size_t player_index, int target_index) const {
  if (target_index == kNoTarget) {
    return DefaultTeammateIndex(player_index);
  }
  if (target_index < 0 ||
      static_cast<std::size_t>(target_index) >= players_.size() ||
      static_cast<std::size_t>(target_index) == player_index ||
      !players_[static_cast<std::size_t>(target_index)]->IsAlive()) {
    return kBadTeammate;
  }
  return target_index;
}

// 只在校验通过后调用。群体效果自己遍历存活单位，无需单个目标。
Battle::ActionTarget Battle::SelectTarget(const Command& command,
                                          TargetType type) {
  ActionTarget target;
  const std::size_t index = static_cast<std::size_t>(command.player);
  PlayerCharacter& player = *players_[index];
  switch (type) {
    case TargetType::kSingleEnemy:
      target.enemy =
          enemies_[static_cast<std::size_t>(command.target_index)].get();
      target.unit = target.enemy;
      break;
    case TargetType::kSelf:
      target.unit = &player;
      break;
    case TargetType::kAlly: {
      const int teammate = ResolveTeammate(index, command.target_index);
      // 没有存活队友时，辅助效果落在自己身上。
      ally_chooser_ = &player;
      chosen_ally_ = teammate < 0
                         ? &player
                         : players_[static_cast<std::size_t>(teammate)].get();
      target.unit = chosen_ally_;
      break;
    }
    case TargetType::kNone:
    case TargetType::kAllEnemies:
      break;
  }
  if (target.unit != nullptr && target.unit != &player) {
    target.name = target.unit->name();
  }
  return target;
}

void Battle::ClearAllySelection() {
  ally_chooser_ = nullptr;
  chosen_ally_ = nullptr;
}

void Battle::PlayCard(const Command& command) {
  PlayerCharacter& player = *players_[static_cast<std::size_t>(command.player)];
  const std::size_t hand_index = static_cast<std::size_t>(command.hand_index);
  const Card* card = player.TakeCardForPlay(hand_index);
  const ActionTarget target = SelectTarget(command, card->target_type());
  log_.Add(EventType::kCardPlayed, player.name(), target.name, card->cost(),
           card->name());

  // 先结算卡牌自身效果，再按获得顺序触发「出牌」类遗物。
  card->Play(*this, player, target.unit);
  if (card->traits().exhaust) {
    player.deck().AddToExhaust(card);
    log_.Add(EventType::kCardExhausted, player.name(), "", 0, card->name());
  } else {
    player.deck().AddToDiscard(card);
  }
  // 成字：牌的效果结算完之后、遗物触发之前，按这张牌的笔画写一笔。
  WriteStroke(player, card->stroke(), false);
  // 先触发角色能力，再处理遗物。付出生命而倒下的玩家不触发这两项。
  if (player.IsAlive()) {
    player.OnCardPlayed(*this);
    for (const auto& relic : player.relics()) {
      relic->OnCardPlayed(*this, player, *card, target.enemy);
    }
  }
  ClearAllySelection();
  if (CheckBattleEnd()) {
    return;
  }
  // 联机时出牌者倒下，而队友都已经结束回合：轮到敌人行动。
  if (!player.IsAlive() && AllPlayersEnded()) {
    RunEnemyPhase();
  }
}

void Battle::UseItem(const Command& command) {
  PlayerCharacter& player = *players_[static_cast<std::size_t>(command.player)];
  const Card* item =
      player.TakeItem(static_cast<std::size_t>(command.hand_index));

  const ActionTarget target = SelectTarget(command, item->target_type());
  log_.Add(EventType::kItemUsed, player.name(), target.name, 0, item->name());
  // 墨丸不是牌：只结算它自己的效果，出牌数、笔画和「出牌」类遗物都不动。
  item->Play(*this, player, target.unit);
  ClearAllySelection();
  CheckBattleEnd();
}

void Battle::PassCard(const Command& command) {
  const std::size_t index = static_cast<std::size_t>(command.player);
  PlayerCharacter& player = *players_[index];
  // Validate 已经确认这名队友存在、还活着。
  PlayerCharacter& teammate = *players_[static_cast<std::size_t>(
      ResolveTeammate(index, command.target_index))];
  const Card* card =
      player.deck().TakeFromHand(static_cast<std::size_t>(command.hand_index));
  // Validate 已经确认队友的手牌没满，这里一定放得进去。
  teammate.deck().AddToHand(card);
  passed_card_[index] = true;
  log_.Add(EventType::kCardPassed, player.name(), teammate.name(), 0,
           card->name());
}

}  // namespace deckbuilder
