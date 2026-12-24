// 把当前战斗复制成界面和联机使用的只读数据，不推进回合。
#include <algorithm>
#include <utility>

#include "core/battle/battle.h"

namespace deckbuilder {

namespace {

CardSnapshot DescribeCard(const Card& card) {
  CardSnapshot data;
  data.id = card.id();
  data.name = card.name();
  data.description = card.Description();
  data.cost = card.cost();
  data.type = card.type();
  data.target_type = card.target_type();
  data.rarity = card.rarity();
  data.upgraded = card.IsUpgraded();
  data.playable = !card.traits().unplayable;
  data.stroke = card.stroke();
  return data;
}

void DescribeDeck(const Deck& deck, PlayerSnapshot& data) {
  for (const HandCard& slot : deck.hand()) {
    CardSnapshot card = DescribeCard(*slot.card);
    card.passed_by = slot.passed_by;
    data.hand.push_back(std::move(card));
  }
  data.draw_pile_size = static_cast<int>(deck.draw_pile_size());
  data.discard_pile_size = static_cast<int>(deck.discard_pile_size());
  data.exhaust_pile_size = static_cast<int>(deck.exhaust_pile_size());
  for (const Card* card : deck.draw_pile()) {
    data.draw_pile_ids.push_back(card->id());
  }
  // 抽牌堆只让玩家知道里面有什么，不让看顺序。
  std::sort(data.draw_pile_ids.begin(), data.draw_pile_ids.end());
  for (const Card* card : deck.discard_pile()) {
    data.discard_pile_ids.push_back(card->id());
  }
  for (const Card* card : deck.exhaust_pile()) {
    data.exhaust_pile_ids.push_back(card->id());
  }
}

}  // namespace

PlayerSnapshot Battle::DescribePlayer(const PlayerCharacter& player) const {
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
  data.ended_turn = player.ended_turn();
  data.cards_played = player.cards_played_this_turn();
  data.passed_card = player.passed_card();
  if (players_.size() > 1) {
    const PassSkill skill = player.GetPassSkill();
    data.pass_skill = skill.name;
    data.pass_effect = skill.description;
    data.assist_used = player.assist_used();
  }
  DescribeDeck(player.deck(), data);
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
  return data;
}

EnemySnapshot Battle::DescribeEnemy(const Enemy& enemy) const {
  EnemySnapshot data;
  data.id = enemy.id();
  data.name = enemy.name();
  data.hp = enemy.hp();
  data.max_hp = enemy.max_hp();
  data.block = enemy.block();
  data.poison = enemy.GetStatus(StatusType::kPoison);
  data.strength = enemy.GetStatus(StatusType::kStrength);
  data.daze = enemy.GetStatus(StatusType::kDaze);
  data.fracture = enemy.GetStatus(StatusType::kFracture);
  data.alive = enemy.IsAlive();
  data.intent = enemy.intent();
  data.boss_state = enemy.boss_state();
  data.intent.damage = PreviewIntentDamage(enemy);
  return data;
}

BattleSnapshot Battle::Snapshot() const {
  BattleSnapshot snapshot;
  snapshot.phase = phase_;
  snapshot.turn_number = turn_number_;
  snapshot.last_event_sequence = log_.last_sequence();

  for (const auto& player : players_) {
    snapshot.players.push_back(DescribePlayer(*player));
  }
  for (const auto& enemy : enemies_) {
    snapshot.enemies.push_back(DescribeEnemy(*enemy));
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
    data.effect =
        (players_.size() == 2 ? "两人各自" : "每人各自") + data.effect;
  }
  return data;
}

}  // namespace deckbuilder
