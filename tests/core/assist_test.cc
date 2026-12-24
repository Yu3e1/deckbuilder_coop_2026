// 递牌援助。直接用正式角色和卡牌，小牌组保证首回合全抽到。
#include "core/content/game_content.h"
#include "core/effect/effects.h"
#include "test_framework.h"
#include "test_support.h"

namespace {
using namespace test;  // NOLINT

PlayerSetup Role(const std::string& role, std::vector<std::string> cards) {
  PlayerSetup p;
  p.character_id = role;
  p.deck_ids = std::move(cards);
  return p;
}

std::unique_ptr<Battle> Table(const std::vector<PlayerSetup>& roles,
                              const Glyph* glyph = nullptr, int targets = 1) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  for (const auto& p : roles) {
    players.push_back(GameContent::Instance().CreatePlayer(p));
  }
  std::vector<std::unique_ptr<Enemy>> enemies;
  for (int i = 0; i < targets; ++i) enemies.push_back(Dummy(100));
  auto battle = std::make_unique<Battle>(std::move(players), std::move(enemies), 5);
  if (glyph) battle->EnableCopybook({glyph});
  battle->Start();
  return battle;
}

void Give(Battle& battle, int from, const std::string& id, int to) {
  const int pos = HandIndex(battle, id, from);
  EXPECT_EQ(battle.Execute(Command::PassCard(from, pos, to)).reason,
            RejectReason::kNone);
}

TEST(Assist_GuardTracksIndividualCopiesAndOnlyLegalPlays) {
  auto b = Table({Role("inkguard", {"brushstroke"}),
                  Role("blightscribe", {"brushstroke"})});
  Give(*b, 0, "brushstroke", 1);
  auto s = b->Snapshot();
  EXPECT_EQ(s.players[1].hand.front().passed_by, kNoTarget);
  EXPECT_EQ(s.players[1].hand.back().passed_by, 0);
  EXPECT_EQ(Play(*b, "brushstroke", 0, 1), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().players[1].block, 0);
  EXPECT_EQ(Play(*b, "brushstroke", 9, 1), RejectReason::kInvalidTarget);
  EXPECT_FALSE(b->Snapshot().players[1].assist_used);
  EXPECT_EQ(Play(*b, "brushstroke", 0, 1), RejectReason::kNone);
  s = b->Snapshot();
  EXPECT_EQ(s.players[1].block, 3);
  EXPECT_TRUE(s.players[1].assist_used);
  EXPECT_EQ(s.players[0].block, 0);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_PoisonWaitsForAnEnemyAndDoesNotCountSelfCards) {
  auto b = Table({Role("blightscribe", {"paper_press"}),
                  Role("blightscribe", {"needle"}), Role("inkguard", {"sweep"})});
  Give(*b, 0, "paper_press", 2);
  Give(*b, 1, "needle", 2);
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 2), RejectReason::kNone);
  EXPECT_FALSE(b->Snapshot().players[2].assist_used);
  EXPECT_EQ(Play(*b, "needle", 0, 2), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().enemies[0].poison, 1);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_AreaPoisonCountsAsOneAssist) {
  auto b = Table({Role("blightscribe", {"sweep"}),
                  Role("inkguard", {"paper_press"})}, nullptr, 2);
  Give(*b, 0, "sweep", 1);
  EXPECT_EQ(Play(*b, "sweep", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().enemies[0].poison, 1);
  EXPECT_EQ(b->Snapshot().enemies[1].poison, 1);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_GlyphFollowsTheCardsOwnStroke) {
  Glyph ten("ten", "十", {Stroke::kHeng, Stroke::kShu}, GlyphScope::kEachPlayer,
            Effects(std::make_unique<BlockEffect>(5)));
  auto b = Table({Role("seal_carver", {"paper_press"}),
                  Role("inkguard", {"ink_hold"})}, &ten);
  Give(*b, 0, "paper_press", 1);
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().copybook.completed_count, 1);
  EXPECT_EQ(b->Snapshot().players[0].block, 9);
  EXPECT_EQ(b->Snapshot().players[1].block, 10);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_NoCopybookDoesNotSpendTheOpportunity) {
  auto b = Table({Role("seal_carver", {"paper_press"}),
                  Role("inkguard", {"ink_hold"})});
  Give(*b, 0, "paper_press", 1);
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  EXPECT_FALSE(b->Snapshot().players[1].assist_used);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 0);
}

TEST(Assist_LampDrawsOnceAndTheRedrawnCardHasNoSeal) {
  auto b = Table({Role("lantern_keeper", {"paper_press"}),
                  Role("inkguard", {"needle"})});
  Give(*b, 0, "paper_press", 1);
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  const auto s = b->Snapshot();
  EXPECT_EQ(s.players[1].hand.size(), 2u);
  EXPECT_EQ(s.players[1].hand.back().passed_by, kNoTarget);
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_ThreeGiversOneRecipientAndResetNextTurn) {
  auto b = Table({Role("inkguard", {"brushstroke", "needle"}),
                  Role("blightscribe", {"needle"}), Role("lantern_keeper", {"sweep"}),
                  Role("seal_carver", {"ink_hold"})});
  Give(*b, 0, "brushstroke", 3);
  Give(*b, 1, "needle", 3);
  Give(*b, 2, "sweep", 3);
  EXPECT_EQ(Play(*b, "needle", 0, 3), RejectReason::kNone);
  EXPECT_EQ(Play(*b, "brushstroke", 0, 3), RejectReason::kNone);
  EXPECT_EQ(Play(*b, "sweep", kNoTarget, 3), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().players[3].block, 0);
  EXPECT_EQ(b->Snapshot().enemies[0].poison, 1);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
  for (int i = 0; i < 4; ++i) EndTurn(*b, i);
  const auto s = b->Snapshot();
  EXPECT_FALSE(s.players[3].assist_used);
  for (const auto& card : s.players[3].hand) EXPECT_EQ(card.passed_by, kNoTarget);
  Give(*b, 0, "needle", 3);
  const int index = static_cast<int>(b->Snapshot().players[3].hand.size()) - 1;
  EXPECT_TRUE(b->Execute(Command::PlayCard(3, index, 0)).ok());
  EXPECT_EQ(b->Snapshot().players[3].block, 3);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 2);
}

TEST(Assist_RelayUsesOnlyTheLastSender) {
  auto b = Table({Role("inkguard", {"brushstroke"}),
                  Role("blightscribe", {"needle"}), Role("seal_carver", {"sweep"})});
  Give(*b, 0, "brushstroke", 1);
  Give(*b, 1, "brushstroke", 2);
  EXPECT_EQ(b->Snapshot().players[2].hand.back().passed_by, 1);
  EXPECT_EQ(Play(*b, "brushstroke", 0, 2), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().players[2].block, 0);
  EXPECT_EQ(b->Snapshot().enemies[0].poison, 1);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 1);
}

TEST(Assist_UnplayedPassExpiresAtEndOfTurn) {
  auto b = Table({Role("inkguard", {"brushstroke"}),
                  Role("blightscribe", {"needle"})});
  Give(*b, 0, "brushstroke", 1);
  EndTurn(*b, 0);
  EndTurn(*b, 1);
  EXPECT_EQ(Play(*b, "brushstroke", 0, 1), RejectReason::kNone);
  EXPECT_EQ(b->Snapshot().players[1].block, 0);
  EXPECT_EQ(CountEvents(*b, EventType::kAssist), 0);
}

}  // namespace
