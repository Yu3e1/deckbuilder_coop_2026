// 模拟器的选择与统计独立于正式游戏。用小牌组检查计数和出牌顺序。
#include "sim/card_stats.h"
#include "test_framework.h"

namespace {
using namespace deckbuilder;
using simulation::CardStats;
using simulation::PlayStrategy;

std::unique_ptr<Battle> SmallFight(const std::vector<std::string>& deck) {
  const auto& content = GameContent::Instance();
  PlayerSetup setup;
  setup.character_id = LanternKeeper::kId;
  setup.deck_ids = deck;
  auto battle = content.CreateBattle({setup}, {MoonCarp::kId}, 23);
  battle->Start();
  return battle;
}

TEST(Strategy_SoloAllyCardDoesNotUseEnemyIndex) {
  auto battle = SmallFight({"shield_ally"});
  const auto state = battle->Snapshot();
  const auto cmd = PlayStrategy(state).Choose(*battle);
  EXPECT_TRUE(cmd.type == CommandType::kPlayCard);
  EXPECT_EQ(cmd.target_index, kNoTarget);
  EXPECT_TRUE(battle->Execute(cmd).ok());
  EXPECT_EQ(battle->Snapshot().players[0].block, 6);
}

TEST(Strategy_LeavesRepeatedFreeDrawsToFinishTheTurn) {
  auto battle = SmallFight({"unroll+", "unroll+", "unroll+"});
  for (std::size_t i = 0; i < Deck::kMaxHandSize; ++i) {
    const auto state = battle->Snapshot();
    const auto cmd = PlayStrategy(state).Choose(*battle);
    EXPECT_TRUE(cmd.type == CommandType::kPlayCard);
    EXPECT_TRUE(battle->Execute(cmd).ok());
  }
  const auto state = battle->Snapshot();
  EXPECT_TRUE(PlayStrategy(state).Choose(*battle).type == CommandType::kEndTurn);
}

TEST(Strategy_KeepSparkUntilItBenefitsFromTheCombo) {
  auto battle = SmallFight({"lamp_spark", "brushstroke"});
  auto state = battle->Snapshot();
  state.copybook.active = false;
  const auto cmd = PlayStrategy(state).Choose(*battle);
  const auto& hand = state.players[0].hand;
  EXPECT_TRUE(cmd.type == CommandType::kPlayCard);
  if (cmd.type == CommandType::kPlayCard) {
    EXPECT_EQ(hand[cmd.hand_index].id, std::string("brushstroke"));
  }
  state.players[0].energy = 1;
  state.players[0].cards_played = 3;
  const auto last = PlayStrategy(state).Choose(*battle);
  EXPECT_TRUE(last.type == CommandType::kPlayCard);
  if (last.type == CommandType::kPlayCard) {
    EXPECT_EQ(hand[last.hand_index].id, std::string("lamp_spark"));
  }
}

TEST(Strategy_SavesEnergyForFourthCardDuringMoonCharge) {
  auto battle = SmallFight({"heavy_stroke", "brushstroke"});
  auto state = battle->Snapshot();
  state.copybook.active = false;
  state.turn_number = 4;
  state.players[0].energy = 2;
  state.players[0].cards_played = 2;
  const auto cmd = PlayStrategy(state).Choose(*battle);
  EXPECT_TRUE(cmd.type == CommandType::kPlayCard);
  if (cmd.type == CommandType::kPlayCard) {
    EXPECT_EQ(state.players[0].hand[cmd.hand_index].id, std::string("brushstroke"));
  }
}

TEST(Stats_CountFightsOnceAndOnlyReadNewEvents) {
  auto battle = SmallFight({"swift_script", "swift_script+"});
  CardStats stats;
  stats.BeginBattle();
  for (int i = 0; i < 2; ++i) {
    const auto state = battle->Snapshot();
    const auto& player = state.players[0];
    stats.Observe(player);
    const auto first = battle->log().events().size();
    EXPECT_TRUE(battle->Execute(Command::PlayCard(0, 0, 0)).ok());
    stats.Record(player.hand.front(), player.name, battle->log(), first);
  }
  const auto& swift = stats.Get("swift_script");
  EXPECT_EQ(swift.seen, 1);
  EXPECT_EQ(swift.used, 1);
  EXPECT_EQ(swift.plays, 2);
  EXPECT_EQ(swift.damage, 6);
  EXPECT_EQ(swift.energy, 0);
  stats.BeginBattle();
  stats.Observe(battle->Snapshot().players[0]);
  EXPECT_EQ(swift.seen, 2);
  EXPECT_EQ(swift.used, 1);
}

TEST(Stats_DamageAndBlockBelongToTheCorrectSide) {
  CardStats stats;
  stats.BeginBattle();
  auto battle = SmallFight({"lamp_spark"});
  const auto player = battle->Snapshot().players[0];
  stats.Observe(player);
  BattleLog log;
  log.Add(EventType::kDamage, player.name, "衔月鲤", 99, "");
  const auto first = log.events().size();
  log.Add(EventType::kDamage, player.name, "衔月鲤", 2, "护盾抵挡 4");
  log.Add(EventType::kDamage, "衔月鲤", player.name, 8, "");
  log.Add(EventType::kBlockGained, "", player.name, 4, "");
  log.Add(EventType::kBlockGained, "", "衔月鲤", 12, "");
  stats.Record(player.hand.front(), player.name, log, first);
  EXPECT_EQ(stats.Get("lamp_spark").damage, 2);
  EXPECT_EQ(stats.Get("lamp_spark").block, 4);
}
}  // namespace
