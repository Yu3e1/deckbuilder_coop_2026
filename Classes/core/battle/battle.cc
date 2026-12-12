#include "core/battle/battle.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

namespace deckbuilder {

namespace {

// 「移除全部层数」时传给 RemoveStatus 的上限。
constexpr int kAllStacks = 1 << 30;

// 字帖的种子由战斗的种子变出来，和洗牌用的随机数互不影响。
constexpr std::uint32_t kCopybookSeedMask = 0x5A17C0DEu;

}  // namespace

constexpr std::size_t Battle::kMaxEnemiesAlive;
constexpr std::size_t Battle::kMaxEnemiesTotal;
constexpr int Battle::kBadTeammate;

Battle::Battle(std::vector<std::unique_ptr<PlayerCharacter>> players,
               std::vector<std::unique_ptr<Enemy>> enemies, std::uint32_t seed)
    : players_(std::move(players)),
      enemies_(std::move(enemies)),
      ended_turn_(players_.size(), false),
      passed_card_(players_.size(), false),
      rng_(seed),
      copybook_seed_(seed ^ kCopybookSeedMask) {
  if (players_.empty() || players_.size() > kMaxPlayers) {
    throw std::invalid_argument("Battle: needs 1 to 4 players");
  }
  if (enemies_.empty()) {
    throw std::invalid_argument("Battle: needs at least one enemy");
  }
}

Battle::~Battle() = default;

void Battle::SetContent(const BattleContent* content, int summon_hp_percent) {
  if (phase_ != BattlePhase::kNotStarted) {
    throw std::logic_error("Battle: SetContent() after Start()");
  }
  content_ = content;
  summon_hp_percent_ = summon_hp_percent;
}

void Battle::EnableCopybook(std::vector<const Glyph*> glyphs) {
  if (phase_ != BattlePhase::kNotStarted) {
    throw std::logic_error("Battle: EnableCopybook() after Start()");
  }
  copybook_.reset(new Copybook(std::move(glyphs), copybook_seed_));
}

// 把意图写成一行文字，用于日志，例如「撕咬（攻击 6，目标 砚卫）」。
std::string Battle::DescribeIntent(const Enemy& enemy) const {
  const Intent& intent = enemy.intent();
  std::string parts;
  const auto append = [&parts](const std::string& part) {
    if (!parts.empty()) {
      parts += "，";
    }
    parts += part;
  };
  const bool has_target = intent.damage > 0 || intent.debuff_stacks > 0;
  if (intent.damage > 0) {
    std::string attack = "攻击 " + std::to_string(PreviewIntentDamage(enemy));
    if (intent.hits > 1) {
      attack += "×" + std::to_string(intent.hits);
    }
    append(attack);
  }
  if (intent.debuff_stacks > 0) {
    append(std::string(ToName(intent.debuff)) + " " +
           std::to_string(intent.debuff_stacks));
  }
  if (has_target) {
    if (intent.target_player == kNoTarget) {
      append("目标 全体");
    } else if (intent.target_player >= 0 &&
               static_cast<std::size_t>(intent.target_player) <
                   players_.size()) {
      append("目标 " +
             players_[static_cast<std::size_t>(intent.target_player)]->name());
    }
  }
  if (intent.block > 0) {
    append("护盾 " + std::to_string(intent.block));
  }
  if (intent.strength > 0) {
    append("蓄力 " + std::to_string(intent.strength));
  }
  if (!intent.special.empty()) {
    append(intent.special);
  }
  return parts.empty() ? intent.name : intent.name + "（" + parts + "）";
}

int Battle::PreviewIntentDamage(const Enemy& enemy) const {
  const Intent& intent = enemy.intent();
  if (intent.damage <= 0) {
    return 0;
  }
  // 单体攻击把目标的纸裂也算进去。群体攻击每名玩家可能不一样，
  // 这里只算敌人自己这一侧，界面会另外显示每名玩家的纸裂。
  bool target_fractured = false;
  if (intent.target_player >= 0 &&
      static_cast<std::size_t>(intent.target_player) < players_.size()) {
    const PlayerCharacter& target =
        *players_[static_cast<std::size_t>(intent.target_player)];
    target_fractured =
        target.IsAlive() && target.GetStatus(StatusType::kFracture) > 0;
  }
  return ModifyAttackDamage(enemy.AttackDamage(),
                            enemy.GetStatus(StatusType::kDaze) > 0,
                            target_fractured);
}

void Battle::Start() {
  if (phase_ != BattlePhase::kNotStarted) {
    throw std::logic_error("Battle: Start() called twice");
  }
  log_.Add(EventType::kBattleStart, "", "", 0, "");
  for (const auto& player : players_) {
    player->deck().Reset(rng_);
  }
  // 遗物结算顺序：按玩家编号，每人按获得顺序。
  for (const auto& player : players_) {
    for (const auto& relic : player->relics()) {
      relic->OnBattleStart(*this, *player);
    }
  }
  for (const auto& enemy : enemies_) {
    enemy->PlanNextIntent(*this);
    log_.Add(EventType::kIntentChosen, enemy->name(), "", 0,
             DescribeIntent(*enemy));
  }
  if (copybook_ != nullptr) {
    copybook_->Begin(AvailableStrokes());
    LogCurrentGlyph(false);
  }
  BeginPlayerPhase();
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
  if (command.type == CommandType::kUseItem) {
    const std::vector<const Card*>& items = player.items();
    if (command.hand_index < 0 ||
        static_cast<std::size_t>(command.hand_index) >= items.size()) {
      return RejectReason::kNoSuchItem;
    }
    const Card& item = *items[static_cast<std::size_t>(command.hand_index)];
    if (item.target_type() == TargetType::kSingleEnemy &&
        !IsAliveEnemyIndex(command.target_index)) {
      return RejectReason::kInvalidTarget;
    }
    if (item.target_type() == TargetType::kAlly &&
        ResolveTeammate(player_index, command.target_index) == kBadTeammate) {
      return RejectReason::kInvalidTarget;
    }
    return RejectReason::kNone;
  }

  const std::vector<const Card*>& hand = player.deck().hand();
  if (command.hand_index < 0 ||
      static_cast<std::size_t>(command.hand_index) >= hand.size()) {
    return RejectReason::kCardNotInHand;
  }
  if (command.type == CommandType::kPassCard) {
    // 递牌：有没有队友、指定得对不对 → 本回合递过没有 → 队友结束回合没有
    // → 队友手牌满没满。
    const int teammate = ResolveTeammate(player_index, command.target_index);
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
  const Card& card = *hand[static_cast<std::size_t>(command.hand_index)];
  if (card.traits().unplayable) {
    return RejectReason::kUnplayable;
  }
  if (card.cost() > player.energy()) {
    return RejectReason::kNotEnoughEnergy;
  }
  if (card.target_type() == TargetType::kSingleEnemy &&
      !IsAliveEnemyIndex(command.target_index)) {
    return RejectReason::kInvalidTarget;
  }
  // 给队友的牌：可以不指定；指定了就必须是一名存活的队友。
  if (card.target_type() == TargetType::kAlly &&
      ResolveTeammate(player_index, command.target_index) == kBadTeammate) {
    return RejectReason::kInvalidTarget;
  }
  return RejectReason::kNone;
}

bool Battle::IsAliveEnemyIndex(int index) const {
  return index >= 0 && static_cast<std::size_t>(index) < enemies_.size() &&
         enemies_[static_cast<std::size_t>(index)]->IsAlive();
}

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

bool Battle::IsOver() const {
  return phase_ == BattlePhase::kVictory || phase_ == BattlePhase::kDefeat;
}

void Battle::PlayCard(const Command& command) {
  PlayerCharacter& player = *players_[static_cast<std::size_t>(command.player)];
  const std::size_t hand_index = static_cast<std::size_t>(command.hand_index);
  const Card* card = player.deck().hand()[hand_index];

  // 根据牌的目标类型确定效果的 target。
  Enemy* enemy_target = nullptr;
  Combatant* target = nullptr;
  std::string target_name;
  switch (card->target_type()) {
    case TargetType::kSingleEnemy:
      enemy_target =
          enemies_[static_cast<std::size_t>(command.target_index)].get();
      target = enemy_target;
      target_name = target->name();
      break;
    case TargetType::kSelf:
      target = &player;
      break;
    case TargetType::kAlly: {
      // 指定了队友就用指定的，没指定就挑生命最少的；没有队友时是自己。
      const int teammate = ResolveTeammate(
          static_cast<std::size_t>(command.player), command.target_index);
      PlayerCharacter* ally =
          teammate >= 0 ? players_[static_cast<std::size_t>(teammate)].get()
                        : &player;
      target = ally;
      if (ally != &player) {
        target_name = ally->name();
      }
      // 这张牌结算期间，效果和遗物问「队友是谁」得到的都是这一名。
      ally_chooser_ = &player;
      chosen_ally_ = ally;
      break;
    }
    case TargetType::kNone:
    case TargetType::kAllEnemies:
      break;
  }

  player.SpendEnergy(card->cost());
  player.deck().TakeFromHand(hand_index);
  player.IncrementCardsPlayed();
  log_.Add(EventType::kCardPlayed, player.name(), target_name, card->cost(),
           card->name());

  // 先结算卡牌自身效果，再按获得顺序触发「出牌」类遗物。
  card->Play(*this, player, target);
  if (card->traits().exhaust) {
    player.deck().AddToExhaust(card);
    log_.Add(EventType::kCardExhausted, player.name(), "", 0, card->name());
  } else {
    player.deck().AddToDiscard(card);
  }
  // 成字：牌的效果结算完之后、遗物触发之前，按这张牌的笔画写一笔。
  WriteStroke(player, card->stroke(), false);
  // 牌的代价（失去生命）可能让出牌者自己倒下，这时不再触发他的遗物。
  if (player.IsAlive()) {
    for (const auto& relic : player.relics()) {
      relic->OnCardPlayed(*this, player, *card, enemy_target);
    }
  }
  ally_chooser_ = nullptr;
  chosen_ally_ = nullptr;
  if (CheckBattleEnd()) {
    return;
  }
  // 联机时出牌者倒下，而队友都已经结束回合：轮到敌人行动。
  if (!player.IsAlive() && AllPlayersEnded()) {
    RunEnemyPhase();
  }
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

void Battle::Forfeit(PlayerIndex player_index) {
  if (IsOver() || phase_ == BattlePhase::kNotStarted || player_index < 0 ||
      static_cast<std::size_t>(player_index) >= players_.size()) {
    return;
  }
  PlayerCharacter& player = *players_[static_cast<std::size_t>(player_index)];
  if (!player.IsAlive()) {
    return;
  }
  log_.Add(EventType::kPlayerLeft, "", player.name(), 0, "");
  player.LoseHp(player.hp());
  HandleDeath(player);
  if (CheckBattleEnd()) {
    return;
  }
  // 其余的人都已经结束回合，只差他：轮到敌人行动。
  if (phase_ == BattlePhase::kPlayerTurn && AllPlayersEnded()) {
    RunEnemyPhase();
  }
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

void Battle::UseItem(const Command& command) {
  PlayerCharacter& player = *players_[static_cast<std::size_t>(command.player)];
  const Card* item =
      player.TakeItem(static_cast<std::size_t>(command.hand_index));

  Combatant* target = nullptr;
  std::string target_name;
  switch (item->target_type()) {
    case TargetType::kSingleEnemy:
      target = enemies_[static_cast<std::size_t>(command.target_index)].get();
      target_name = target->name();
      break;
    case TargetType::kSelf:
      target = &player;
      break;
    case TargetType::kAlly: {
      const int teammate = ResolveTeammate(
          static_cast<std::size_t>(command.player), command.target_index);
      PlayerCharacter* ally =
          teammate >= 0 ? players_[static_cast<std::size_t>(teammate)].get()
                        : &player;
      target = ally;
      if (ally != &player) {
        target_name = ally->name();
      }
      ally_chooser_ = &player;
      chosen_ally_ = ally;
      break;
    }
    case TargetType::kNone:
    case TargetType::kAllEnemies:
      break;
  }
  log_.Add(EventType::kItemUsed, player.name(), target_name, 0, item->name());
  // 墨丸不是牌：只结算它自己的效果，出牌数、笔画和「出牌」类遗物都不动。
  item->Play(*this, player, target);
  ally_chooser_ = nullptr;
  chosen_ally_ = nullptr;
  CheckBattleEnd();
}

// ---- 成字 ----

StrokeCounts Battle::AvailableStrokes() const {
  StrokeCounts strokes;
  for (const auto& player : players_) {
    if (!player->IsAlive()) {
      continue;
    }
    for (const Card* card : player->deck().CardsInPlay()) {
      if (card->stroke() != Stroke::kNone) {
        ++strokes[card->stroke()];
      }
    }
  }
  return strokes;
}

void Battle::LogCurrentGlyph(bool skipped) {
  const Glyph* glyph = copybook_->current();
  log_.Add(EventType::kGlyphChanged, "", "", skipped ? 1 : 0,
           glyph == nullptr ? "" : glyph->name());
}

void Battle::WriteStroke(PlayerCharacter& writer, Stroke stroke,
                         bool any_stroke) {
  // 最后一个敌人已经倒下时战斗实际上结束了，不再写字。
  if (copybook_ == nullptr || copybook_->current() == nullptr ||
      !writer.IsAlive() || AliveEnemyCount() == 0) {
    return;
  }
  const Glyph& glyph = *copybook_->current();
  const Stroke written = copybook_->NextStroke();
  const Copybook::WriteResult result =
      any_stroke ? copybook_->WriteNext() : copybook_->Write(stroke);
  if (result == Copybook::WriteResult::kNoMatch) {
    return;  // 笔画不对：不罚，也不清进度。
  }
  log_.Add(EventType::kGlyphStroke, writer.name(), "", copybook_->progress(),
           std::string(ToName(written)) + "，「" + glyph.name() + "」" +
               std::to_string(copybook_->progress()) + "/" +
               std::to_string(glyph.strokes().size()));
  if (result != Copybook::WriteResult::kCompleted) {
    return;
  }
  log_.Add(EventType::kGlyphCompleted, writer.name(), "",
           copybook_->completed_count(), glyph.name());
  // 先翻页再结算：字帖始终指着「接下来要写的字」。
  copybook_->TurnPage(AvailableStrokes());
  glyph.Complete(*this, writer);
  // 遗物的「写完一个字」钩子：按玩家编号，每人按获得顺序。
  for (const auto& player : players_) {
    if (!player->IsAlive()) {
      continue;
    }
    for (const auto& relic : player->relics()) {
      relic->OnGlyphCompleted(*this, *player);
    }
  }
  LogCurrentGlyph(false);
}

void Battle::WriteNextStroke(PlayerCharacter& writer) {
  WriteStroke(writer, Stroke::kNone, true);
}

void Battle::EndTurn(PlayerIndex player_index) {
  const std::size_t index = static_cast<std::size_t>(player_index);
  PlayerCharacter& player = *players_[index];
  // 「回合结束」类遗物在弃手牌之前触发。
  for (const auto& relic : player.relics()) {
    relic->OnTurnEnd(*this, player);
  }
  // 留在手里的废牌（「墨渍」）让持有者失去生命。
  for (const Card* card : player.deck().hand()) {
    if (card->traits().end_turn_hp_loss > 0) {
      LoseHp(player, card->traits().end_turn_hp_loss);
    }
  }
  // 晕墨在自己的回合结束时减 1 层。
  RemoveStatus(player, StatusType::kDaze, 1);
  const int discarded = player.deck().DiscardHand();
  ended_turn_[index] = true;
  log_.Add(EventType::kTurnEnd, player.name(), "", discarded, "");
  if (CheckBattleEnd()) {
    return;
  }
  if (AllPlayersEnded()) {
    RunEnemyPhase();
  }
}

void Battle::BeginPlayerPhase() {
  ++turn_number_;
  phase_ = BattlePhase::kPlayerTurn;
  log_.Add(EventType::kTurnStart, "", "", turn_number_, kPlayerPhaseText);
  // 搁笔：连续几个回合一笔都没写，字帖换一个字。第一个回合不算。
  if (copybook_ != nullptr && turn_number_ > 1 &&
      copybook_->OnTurnStart(AvailableStrokes())) {
    LogCurrentGlyph(true);
  }
  for (std::size_t i = 0; i < players_.size(); ++i) {
    PlayerCharacter& player = *players_[i];
    ended_turn_[i] = false;
    passed_card_[i] = false;
    if (!player.IsAlive()) {
      continue;
    }
    StartOfTurnUpkeep(player);
    if (!player.IsAlive()) {
      continue;  // 被中毒毒死。
    }
    player.RefillEnergy();
    player.ResetCardsPlayed();
    // 上回合的牌留下的「下回合多 1 点能量」「下回合多抽牌」在这里兑现。
    // 这两种状态是内部记账用的，兑现时只写获得能量和抽牌的日志。
    GainEnergy(player,
               player.RemoveStatus(StatusType::kNextTurnEnergy, kAllStacks));
    DrawCards(player, PlayerCharacter::kCardsPerTurn);
    DrawCards(player,
              player.RemoveStatus(StatusType::kNextTurnDraw, kAllStacks));
    player.OnTurnStart(*this);
    for (const auto& relic : player.relics()) {
      relic->OnTurnStart(*this, player);
    }
  }
  CheckBattleEnd();
}

void Battle::RunEnemyPhase() {
  phase_ = BattlePhase::kEnemyTurn;
  log_.Add(EventType::kTurnStart, "", "", turn_number_, kEnemyPhaseText);
  // 只让阶段开始时已经在场的敌人行动：这个阶段里被召唤出来的敌人
  // 加在列表末尾，从下个敌方阶段才开始行动。召唤会让 enemies_ 变长，
  // 所以按下标遍历，并且每次重新取指针。
  const std::size_t count = enemies_.size();
  for (std::size_t i = 0; i < count; ++i) {
    Enemy* enemy = enemies_[i].get();
    if (!enemy->IsAlive()) {
      continue;
    }
    StartOfTurnUpkeep(*enemy);
    if (CheckBattleEnd()) {
      return;
    }
    if (!enemy->IsAlive()) {
      continue;  // 被中毒毒死，不再行动。
    }
    log_.Add(EventType::kEnemyAction, enemy->name(), "", 0,
             enemy->intent().name);
    enemy->Act(*this);
    if (CheckBattleEnd()) {
      return;
    }
    // 晕墨在自己的行动结束后减 1 层。
    RemoveStatus(*enemy, StatusType::kDaze, 1);
    // 行动结束后立刻决定并锁定下一个意图。
    enemy->PlanNextIntent(*this);
    log_.Add(EventType::kIntentChosen, enemy->name(), "", 0,
             DescribeIntent(*enemy));
  }
  BeginPlayerPhase();
}

void Battle::StartOfTurnUpkeep(Combatant& unit) {
  // 1. 结算中毒：伤害等于层数，绕过护盾，然后层数减 1。
  //    放在清护盾之前，这样上回合留下的护盾还在场上，
  //    玩家能直接看到「有护盾也挡不住中毒」。
  const int poison = unit.GetStatus(StatusType::kPoison);
  if (poison > 0) {
    const int lost = unit.LoseHp(poison);
    unit.RemoveStatus(StatusType::kPoison, 1);
    log_.Add(EventType::kPoisonTick, "", unit.name(), lost, "");
    HandleDeath(unit);
    if (!unit.IsAlive()) {
      return;
    }
  }
  // 2. 清除护盾（可能按规则保留一部分）。
  const int block_before = unit.block();
  const int block_after = unit.ClearBlockAtTurnStart();
  if (block_before > 0) {
    log_.Add(EventType::kBlockCleared, "", unit.name(), block_after, "");
  }
  // 3. 纸裂减 1 层。放在自己的回合开始：对手整个回合里它都不会变，
  //    所以界面预告的敌人伤害和实际结算一定一致。
  RemoveStatus(unit, StatusType::kFracture, 1);
}

bool Battle::CheckBattleEnd() {
  if (IsOver()) {
    return true;
  }
  bool any_enemy_alive = false;
  for (const auto& enemy : enemies_) {
    any_enemy_alive = any_enemy_alive || enemy->IsAlive();
  }
  bool any_player_alive = false;
  for (const auto& player : players_) {
    any_player_alive = any_player_alive || player->IsAlive();
  }
  // 双方同时全灭的情况不会出现（没有同时伤害双方的效果），
  // 但仍然先判玩家：玩家全灭一定算失败。
  if (!any_player_alive) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(EventType::kBattleEnd, "", "", 0, "失败");
    return true;
  }
  if (!any_enemy_alive) {
    phase_ = BattlePhase::kVictory;
    // 「战斗胜利」类遗物：按玩家编号，每人按获得顺序。
    for (const auto& player : players_) {
      if (!player->IsAlive()) {
        continue;
      }
      for (const auto& relic : player->relics()) {
        relic->OnVictory(*this, *player);
      }
    }
    log_.Add(EventType::kBattleEnd, "", "", 0, "胜利");
    return true;
  }
  return false;
}

bool Battle::AllPlayersEnded() const {
  for (std::size_t i = 0; i < players_.size(); ++i) {
    if (players_[i]->IsAlive() && !ended_turn_[i]) {
      return false;
    }
  }
  return true;
}

void Battle::HandleDeath(Combatant& unit) {
  if (unit.IsAlive()) {
    return;
  }
  log_.Add(EventType::kUnitDied, "", unit.name(), 0, "");
  // 倒下的是不是敌人？按地址在敌人列表里找，不需要类型转换。
  Enemy* dead_enemy = nullptr;
  for (const auto& enemy : enemies_) {
    if (enemy.get() == &unit) {
      dead_enemy = enemy.get();
    }
  }
  if (dead_enemy == nullptr) {
    return;
  }
  dead_enemy->OnDeath(*this);
  for (const auto& player : players_) {
    if (!player->IsAlive()) {
      continue;
    }
    for (const auto& relic : player->relics()) {
      relic->OnEnemyDied(*this, *player, *dead_enemy);
    }
  }
}

// ---- BattleContext 的实现 ----

void Battle::DealDamage(Combatant& source, Combatant& target, int amount) {
  if (!target.IsAlive() || amount <= 0) {
    return;
  }
  // 晕墨和纸裂只在这一处生效，所以卡牌、遗物、敌人的攻击都按同一条规则算。
  amount =
      ModifyAttackDamage(amount, source.GetStatus(StatusType::kDaze) > 0,
                         target.GetStatus(StatusType::kFracture) > 0);
  const int block_before = target.block();
  const int lost = target.TakeDamage(amount);
  const int blocked = block_before - target.block();
  log_.Add(EventType::kDamage, source.name(), target.name(), lost,
           blocked > 0 ? "护盾抵挡 " + std::to_string(blocked) : "");
  HandleDeath(target);
}

void Battle::GainBlock(Combatant& target, int amount) {
  if (!target.IsAlive() || amount <= 0) {
    return;
  }
  target.GainBlock(amount);
  log_.Add(EventType::kBlockGained, "", target.name(), amount, "");
}

void Battle::ApplyPoison(Combatant& source, Combatant& target, int stacks) {
  if (!target.IsAlive() || stacks <= 0) {
    return;
  }
  target.AddStatus(StatusType::kPoison, stacks);
  log_.Add(EventType::kPoisonApplied, source.name(), target.name(), stacks, "");
}

int Battle::ConsumePoison(Combatant& target, int max_stacks) {
  const int removed = target.RemoveStatus(StatusType::kPoison, max_stacks);
  if (removed > 0) {
    log_.Add(EventType::kPoisonConsumed, "", target.name(), removed, "");
  }
  return removed;
}

void Battle::AddStatus(Combatant& target, StatusType type, int stacks) {
  if (!target.IsAlive() || stacks <= 0) {
    return;
  }
  target.AddStatus(type, stacks);
  log_.Add(EventType::kStatusApplied, "", target.name(), stacks, ToName(type));
}

int Battle::RemoveStatus(Combatant& target, StatusType type, int max_stacks) {
  const int removed = target.RemoveStatus(type, max_stacks);
  if (removed > 0) {
    log_.Add(EventType::kStatusReduced, "", target.name(), removed,
             ToName(type));
  }
  return removed;
}

void Battle::Heal(Combatant& target, int amount) {
  const int healed = target.Heal(amount);
  if (healed > 0) {
    log_.Add(EventType::kHealed, "", target.name(), healed, "");
  }
}

void Battle::LoseHp(Combatant& target, int amount) {
  if (!target.IsAlive() || amount <= 0) {
    return;
  }
  const int lost = target.LoseHp(amount);
  log_.Add(EventType::kHpLost, "", target.name(), lost, "");
  HandleDeath(target);
}

void Battle::TriggerPoison(Combatant& target) {
  const int poison = target.GetStatus(StatusType::kPoison);
  if (!target.IsAlive() || poison <= 0) {
    return;
  }
  const int lost = target.LoseHp(poison);
  log_.Add(EventType::kPoisonTick, "", target.name(), lost, "");
  HandleDeath(target);
}

void Battle::DrawCards(PlayerCharacter& player, int count) {
  if (!player.IsAlive() || count <= 0) {
    return;
  }
  const DrawResult result = player.deck().Draw(count, rng_);
  for (int i = 0; i < result.reshuffles; ++i) {
    log_.Add(EventType::kDeckShuffled, player.name(), "", 0, "");
  }
  log_.Add(
      EventType::kCardsDrawn, player.name(), "", result.drawn,
      result.overflowed > 0
          ? "手牌已满，" + std::to_string(result.overflowed) + " 张进入弃牌堆"
          : "");
}

void Battle::GainEnergy(PlayerCharacter& player, int amount) {
  if (!player.IsAlive() || amount <= 0) {
    return;
  }
  player.GainEnergy(amount);
  log_.Add(EventType::kEnergyGained, "", player.name(), amount, "");
}

void Battle::AddCardsToDiscard(PlayerCharacter& player,
                               const std::string& card_id, int count) {
  if (content_ == nullptr || !player.IsAlive() || count <= 0) {
    return;
  }
  const Card& card = content_->CardById(card_id);
  for (int i = 0; i < count; ++i) {
    player.deck().AddToDiscard(&card);
  }
  log_.Add(EventType::kCardsAdded, "", player.name(), count, card.name());
}

Enemy* Battle::SummonEnemy(const std::string& enemy_id) {
  if (content_ == nullptr || enemies_.size() >= kMaxEnemiesTotal ||
      static_cast<std::size_t>(AliveEnemyCount()) >= kMaxEnemiesAlive) {
    return nullptr;
  }
  std::unique_ptr<Enemy> enemy = content_->CreateEnemy(enemy_id);
  if (summon_hp_percent_ != 100) {
    enemy->ResetMaxHp(enemy->max_hp() * summon_hp_percent_ / 100);
  }
  // 日志按名字区分单位：场上已经出现过同一种敌人时，在名字后面加序号。
  int same_kind = 0;
  for (const auto& other : enemies_) {
    if (other->id() == enemy->id()) {
      ++same_kind;
    }
  }
  if (same_kind > 0) {
    enemy->set_name(enemy->name() + " " + std::to_string(same_kind + 1));
  }
  Enemy* summoned = enemy.get();
  enemies_.push_back(std::move(enemy));
  log_.Add(EventType::kEnemySummoned, "", "", 0, summoned->name());
  summoned->PlanNextIntent(*this);
  log_.Add(EventType::kIntentChosen, summoned->name(), "", 0,
           DescribeIntent(*summoned));
  return summoned;
}

void Battle::NoteRelicTriggered(const PlayerCharacter& owner,
                                const std::string& relic_name) {
  log_.Add(EventType::kRelicTriggered, owner.name(), "", 0, relic_name);
}

std::vector<Enemy*> Battle::AliveEnemies() {
  std::vector<Enemy*> alive;
  for (const auto& enemy : enemies_) {
    if (enemy->IsAlive()) {
      alive.push_back(enemy.get());
    }
  }
  return alive;
}

int Battle::AliveEnemyCount() const {
  int count = 0;
  for (const auto& enemy : enemies_) {
    if (enemy->IsAlive()) {
      ++count;
    }
  }
  return count;
}

std::vector<PlayerCharacter*> Battle::AlivePlayers() {
  std::vector<PlayerCharacter*> alive;
  for (const auto& player : players_) {
    if (player->IsAlive()) {
      alive.push_back(player.get());
    }
  }
  return alive;
}

std::vector<const PlayerCharacter*> Battle::Players() const {
  std::vector<const PlayerCharacter*> all;
  for (const auto& player : players_) {
    all.push_back(player.get());
  }
  return all;
}

PlayerCharacter* Battle::PlayerAt(PlayerIndex index) {
  if (index < 0 || static_cast<std::size_t>(index) >= players_.size()) {
    return nullptr;
  }
  PlayerCharacter* player = players_[static_cast<std::size_t>(index)].get();
  return player->IsAlive() ? player : nullptr;
}

PlayerCharacter& Battle::AllyOf(PlayerCharacter& player) {
  // player 正在打一张指定了队友的牌：就是那一名（只要他还活着）。
  if (ally_chooser_ == &player && chosen_ally_ != nullptr &&
      chosen_ally_->IsAlive()) {
    return *chosen_ally_;
  }
  for (std::size_t i = 0; i < players_.size(); ++i) {
    if (players_[i].get() == &player) {
      const int teammate = DefaultTeammateIndex(i);
      if (teammate >= 0) {
        return *players_[static_cast<std::size_t>(teammate)];
      }
    }
  }
  return player;  // 单机，或队友都已阵亡。
}

Enemy* Battle::RandomAliveEnemy() {
  const std::vector<Enemy*> alive = AliveEnemies();
  if (alive.empty()) {
    return nullptr;
  }
  std::uniform_int_distribution<std::size_t> pick(0, alive.size() - 1);
  return alive[pick(rng_)];
}

BattleSnapshot Battle::Snapshot() const {
  BattleSnapshot snapshot;
  snapshot.phase = phase_;
  snapshot.turn_number = turn_number_;
  snapshot.last_event_sequence = log_.last_sequence();

  for (std::size_t i = 0; i < players_.size(); ++i) {
    const PlayerCharacter& player = *players_[i];
    PlayerSnapshot data;
    data.character_id = player.id();
    data.name = player.name();
    data.hp = player.hp();
    data.max_hp = player.max_hp();
    data.block = player.block();
    data.poison = player.GetStatus(StatusType::kPoison);
    data.strength = player.GetStatus(StatusType::kStrength);
    data.daze = player.GetStatus(StatusType::kDaze);
    data.fracture = player.GetStatus(StatusType::kFracture);
    data.energy = player.energy();
    data.alive = player.IsAlive();
    data.ended_turn = ended_turn_[i];
    data.passed_card = passed_card_[i];
    for (const Card* card : player.deck().hand()) {
      CardSnapshot card_data;
      card_data.id = card->id();
      card_data.name = card->name();
      card_data.description = card->Description();
      card_data.cost = card->cost();
      card_data.type = card->type();
      card_data.target_type = card->target_type();
      card_data.rarity = card->rarity();
      card_data.upgraded = card->IsUpgraded();
      card_data.playable = !card->traits().unplayable;
      card_data.stroke = card->stroke();
      data.hand.push_back(std::move(card_data));
    }
    data.draw_pile_size = static_cast<int>(player.deck().draw_pile_size());
    data.discard_pile_size =
        static_cast<int>(player.deck().discard_pile_size());
    data.exhaust_pile_size =
        static_cast<int>(player.deck().exhaust_pile_size());
    for (const Card* card : player.deck().draw_pile()) {
      data.draw_pile_ids.push_back(card->id());
    }
    // 抽牌堆只让玩家知道里面有什么，不让看顺序。
    std::sort(data.draw_pile_ids.begin(), data.draw_pile_ids.end());
    for (const Card* card : player.deck().discard_pile()) {
      data.discard_pile_ids.push_back(card->id());
    }
    for (const Card* card : player.deck().exhaust_pile()) {
      data.exhaust_pile_ids.push_back(card->id());
    }
    for (const Card* item : player.items()) {
      ItemSnapshot item_data;
      item_data.id = item->id();
      item_data.name = item->name();
      item_data.description = item->Description();
      item_data.target_type = item->target_type();
      data.items.push_back(std::move(item_data));
    }
    for (const auto& relic : player.relics()) {
      RelicSnapshot relic_data;
      relic_data.id = relic->id();
      relic_data.name = relic->name();
      relic_data.description = relic->description();
      data.relics.push_back(std::move(relic_data));
    }
    snapshot.players.push_back(std::move(data));
  }

  for (const auto& enemy : enemies_) {
    EnemySnapshot data;
    data.id = enemy->id();
    data.name = enemy->name();
    data.hp = enemy->hp();
    data.max_hp = enemy->max_hp();
    data.block = enemy->block();
    data.poison = enemy->GetStatus(StatusType::kPoison);
    data.strength = enemy->GetStatus(StatusType::kStrength);
    data.daze = enemy->GetStatus(StatusType::kDaze);
    data.fracture = enemy->GetStatus(StatusType::kFracture);
    data.alive = enemy->IsAlive();
    data.intent = enemy->intent();
    data.intent.damage = PreviewIntentDamage(*enemy);
    snapshot.enemies.push_back(std::move(data));
  }

  if (copybook_ != nullptr && copybook_->current() != nullptr) {
    snapshot.copybook.active = true;
    snapshot.copybook.current = DescribeGlyph(copybook_->current());
    snapshot.copybook.progress = copybook_->progress();
    snapshot.copybook.next = DescribeGlyph(copybook_->next());
    snapshot.copybook.completed_count = copybook_->completed_count();
  }
  return snapshot;
}

GlyphSnapshot Battle::DescribeGlyph(const Glyph* glyph) const {
  GlyphSnapshot data;
  if (glyph == nullptr) {
    return data;
  }
  data.name = glyph->name();
  data.strokes = glyph->strokes();
  data.effect = glyph->Description();
  // 多人时说明这个字的好处每个人都有。
  if (players_.size() > 1 && glyph->scope() == GlyphScope::kEachPlayer) {
    data.effect = (players_.size() == 2 ? "两人各自" : "每人各自") + data.effect;
  }
  return data;
}

}  // namespace deckbuilder
