#include "test_framework.h"
#include "ui/coop_input.h"

using namespace deckbuilder;

namespace {
BattleSnapshot ThreePlayers() {
  BattleSnapshot view;
  view.phase = BattlePhase::kPlayerTurn;
  view.players.resize(3);
  view.players[0].hand.resize(1);
  view.players[0].hand[0].id = "strike";
  return view;
}

TEST(LobbyPress_PeerChoosingDoesNotCancelMyReady) {
  LobbyState lobby;
  lobby.slots[0].connected = lobby.slots[1].connected = true;
  lobby.slots[0].character_id = "inkguard";
  auto next = lobby;
  next.slots[1].character_id = "blightscribe";
  next.slots[1].ready = true;
  EXPECT_TRUE(SameLobbyChoices(lobby, next, 0));
  EXPECT_FALSE(SameLobbyChoices(lobby, next, 1));
  next.encounter_id = "floor1";
  EXPECT_FALSE(SameLobbyChoices(lobby, next, 0));
  next = lobby;
  next.slots[2].connected = true;
  EXPECT_FALSE(SameLobbyChoices(lobby, next, 0));
}

TEST(BattlePress_PeerPlayingLeavesLocalChoicesIntact) {
  const auto first = ThreePlayers();
  auto next = first;
  next.players[1].hand.resize(3);
  next.players[1].ended_turn = true;
  next.players[0].block = 6;
  EXPECT_TRUE(SameBattleChoices(first, next, 0));
  ++next.turn_number;
  EXPECT_FALSE(SameBattleChoices(first, next, 0));
  EXPECT_FALSE(SameBattleChoices(first, next, 4));
}

TEST(BattlePress_RejectReplacedCardEvenAtSameIndex) {
  const auto first = ThreePlayers();
  auto next = first;
  next.players[0].hand[0].id = "other";
  EXPECT_FALSE(SameBattleChoices(first, next, 0));
  next = first;
  next.players[0].hand[0].passed_by = 1;
  EXPECT_FALSE(SameBattleChoices(first, next, 0));
  next = first;
  next.players[0].hand[0].upgraded = true;
  EXPECT_FALSE(SameBattleChoices(first, next, 0));
  next = first;
  next.players[0].items.resize(1);
  EXPECT_FALSE(SameBattleChoices(first, next, 0));
}

TEST(PassOptions_FilterEndedFullAndFallenTeammates) {
  auto view = ThreePlayers();
  EXPECT_EQ(PassOptions(view, 0).count(), 2);
  EXPECT_EQ(PassOptions(view, 0).only_target(), kNoTarget);
  view.players[1].ended_turn = true;
  EXPECT_EQ(PassOptions(view, 0).only_target(), 2);
  view.players[2].hand.resize(Deck::kMaxHandSize);
  EXPECT_EQ(PassOptions(view, 0).count(), 0);
  EXPECT_EQ(std::string(PassOptions(view, 0).label()), std::string("无人可接牌"));
  view.players[1].alive = false;
  EXPECT_EQ(std::string(PassOptions(view, 0).label()), std::string("队友手牌已满"));
  view.players[2].hand.pop_back();
  EXPECT_EQ(PassOptions(view, 0).only_target(), 2);
  view.players[2].ended_turn = true;
  EXPECT_EQ(std::string(PassOptions(view, 0).label()), std::string("队友已结束"));
}

TEST(AimOptions_AfterTeammateKillWaitForManualTarget) {
  auto view = ThreePlayers();
  view.enemies.resize(2);
  const int shown = AimOptions(view, 0, TargetType::kSingleEnemy).only_target();
  EXPECT_EQ(shown, kNoTarget);
  view.enemies[1].alive = false;
  const AimOptions remaining(view, 0, TargetType::kSingleEnemy);
  EXPECT_EQ(remaining.only_target(), 0);
  EXPECT_TRUE(remaining.needs_choice(shown));
  EXPECT_FALSE(remaining.needs_choice(0));
}

TEST(AimOptions_SameTargetStaysQuickDespiteDamage) {
  auto view = ThreePlayers();
  view.enemies.resize(2);
  view.enemies[0].alive = false;
  const int shown = AimOptions(view, 0, TargetType::kSingleEnemy).only_target();
  EXPECT_EQ(shown, 1);
  view.enemies[1].hp = 8;
  EXPECT_FALSE(AimOptions(view, 0, TargetType::kSingleEnemy).needs_choice(shown));
  view.enemies[1].alive = false;
  view.enemies[0].alive = true;
  EXPECT_TRUE(AimOptions(view, 0, TargetType::kSingleEnemy).needs_choice(shown));
}

TEST(AimOptions_DifferentAllyNeedsConfirmation) {
  auto view = ThreePlayers();
  const int shown = AimOptions(view, 0, TargetType::kAlly).only_target();
  EXPECT_EQ(shown, kNoTarget);
  view.players[1].alive = false;
  const AimOptions one(view, 0, TargetType::kAlly);
  EXPECT_EQ(one.only_target(), 2);
  EXPECT_TRUE(one.needs_choice(shown));
  EXPECT_FALSE(one.needs_choice(2));
  view.players[2].alive = false;
  EXPECT_TRUE(AimOptions(view, 0, TargetType::kAlly).empty());
}

TEST(AimOptions_SelfAndAllEnemiesDoNotWaitForTargets) {
  auto view = ThreePlayers();
  view.enemies.resize(3);
  for (const auto type : {TargetType::kSelf, TargetType::kNone,
                          TargetType::kAllEnemies}) {
    const AimOptions aim(view, 0, type);
    EXPECT_EQ(aim.only_target(), kNoTarget);
    EXPECT_FALSE(aim.needs_choice(kNoTarget));
  }
}

TEST(AllyCaption_ShowsHandAssistAndPassRestrictions) {
  PlayerSnapshot peer;
  peer.hand.resize(4);
  EXPECT_EQ(AllyCaption(peer, "", false), std::string("队友 4张 可受援"));
  peer.assist_used = true;
  EXPECT_EQ(AllyCaption(peer, "乙", true), std::string("乙 4张 已受援"));
  peer.hand.resize(Deck::kMaxHandSize);
  EXPECT_EQ(AllyCaption(peer, "乙", true), std::string("乙 · 手牌满"));
  peer.ended_turn = true;
  EXPECT_EQ(AllyCaption(peer, "乙", true), std::string("乙 · 已结束"));
}

TEST(PassAdvice_WarningsDoNotRejectALegalPass) {
  PlayerSnapshot peer;
  CardSnapshot card;
  card.playable = true;
  card.cost = 2;
  peer.energy = 1;
  EXPECT_FALSE(PassAdvice(card, peer).empty());
  EXPECT_EQ(PassOptions::Check(peer), RejectReason::kNone);
  peer.energy = 2;
  EXPECT_TRUE(PassAdvice(card, peer).empty());
  peer.assist_used = true;
  EXPECT_FALSE(PassAdvice(card, peer).empty());
  EXPECT_EQ(PassOptions::Check(peer), RejectReason::kNone);
}

TEST(CoopNotice_NamesTheGiverAndOnlyNotifiesParticipants) {
  BattleEvent event;
  event.type = EventType::kCardPassed;
  event.source = "甲";
  event.target = "乙";
  event.detail = "挥毫";
  EXPECT_TRUE(CoopNotice(event, "丙").empty());
  EXPECT_EQ(CoopNotice(event, "乙"), std::string("甲 递给你【挥毫】"));
  event.type = EventType::kAssist;
  event.detail = "护墨";
  EXPECT_EQ(CoopNotice(event, "乙"), std::string("护墨 生效 · 你 获得援助"));
  EXPECT_TRUE(CoopNotice(event, "丙").empty());
}

TEST(PassHint_StayInPassModeAfterPeerUpdate) {
  auto view = ThreePlayers();
  auto& me = view.players[0];
  me.pass_skill = "护墨";
  me.pass_effect = "获得 3 点护盾";
  me.hand[0].name = "镇纸";
  const auto prompt = PassHint(me, -1);
  view.players[1].energy = 1;
  EXPECT_EQ(PassHint(me, -1), prompt);
  EXPECT_TRUE(prompt.find("护墨") != std::string::npos);
  EXPECT_TRUE(PassHint(me, 0).find("镇纸") != std::string::npos);
  EXPECT_EQ(PassHint(me, 2), prompt);
}

TEST(PassHint_ChangingTargetShowsCurrentCardAndReceiver) {
  auto view = ThreePlayers();
  auto& me = view.players[0];
  me.hand[0].name = "镇纸";
  const auto picking = PassHint(me, 0);
  const auto first = PassHint(me, 0, "蚀师");
  const auto next = PassHint(me, 0, "刻印师");
  EXPECT_TRUE(first.find("蚀师") != std::string::npos);
  EXPECT_TRUE(next.find("刻印师") != std::string::npos);
  EXPECT_TRUE(next.find("镇纸") != std::string::npos);
  EXPECT_TRUE(next.find("蚀师") == std::string::npos);
  EXPECT_EQ(PassHint(me, 0, ""), picking);
  EXPECT_EQ(PassHint(me, -1, "刻印师"), PassHint(me, -1));
  EXPECT_EQ(PassHint(me, 1, "刻印师"), PassHint(me, -1));
}

TEST(PassOptions_EnergyDoesNotDimTransferableCards) {
  CardSnapshot card;
  card.cost = 1;
  EXPECT_TRUE(DimHandCard(card, 0, false));
  EXPECT_FALSE(DimHandCard(card, 0, true));
  EXPECT_FALSE(DimHandCard(card, 1, false));
  card.playable = false;
  EXPECT_TRUE(DimHandCard(card, 3, false));
  EXPECT_FALSE(DimHandCard(card, 0, true));
}

TEST(BattlePress_TargetTypeChangesInvalidateTheOldClick) {
  const auto before = ThreePlayers();
  auto after = before;
  after.players[0].hand[0].target_type = TargetType::kSingleEnemy;
  EXPECT_FALSE(SameBattleChoices(before, after, 0));
}

}  // namespace
