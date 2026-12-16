#include "core/battle/battle.h"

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
  copybook_ = std::make_unique<Copybook>(std::move(glyphs), copybook_seed_);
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

bool Battle::IsOver() const {
  return phase_ == BattlePhase::kVictory || phase_ == BattlePhase::kDefeat;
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
  // 先敌人，再玩家，最后遗物。具体奖励或破印规则由子类决定。
  const int count = copybook_->completed_count();
  for (const auto& enemy : enemies_) {
    if (enemy->IsAlive()) {
      enemy->OnTeamGlyph(*this, count);
    }
  }
  for (const auto& player : players_) {
    if (player->IsAlive()) {
      player->OnTeamGlyph(*this, count);
    }
  }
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
    player.ResetTurnResources();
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
    log_.Add(EventType::kPoisonTick, "", unit.name(), lost, "");
    // 最后一层毒造成击杀时，药囊也应看见中毒状态。
    HandleDeath(unit);
    unit.RemoveStatus(StatusType::kPoison, 1);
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
  // 仅施毒者的遗物参与本次加成。群体施毒按目标逐个结算。
  for (const auto& player : players_) {
    if (player.get() != &source) continue;
    for (const auto& relic : player->relics()) {
      stacks += relic->BonusPoison(*this, *player);
    }
    break;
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

}  // namespace deckbuilder
