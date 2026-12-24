// 使用正式出牌产生的事件，验证单机和联机界面共用的选笔规则。
#include "ui/role_ink.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "core/effect/effects.h"
#include "test_framework.h"
#include "test_support.h"

namespace {
using namespace test;  // NOLINT
using Mark = RoleInk::Mark;

PlayerSetup Setup(const std::string& id, std::vector<std::string> deck) {
  PlayerSetup p;
  p.character_id = id;
  p.deck_ids = std::move(deck);
  return p;
}

int Count(const Battle& battle, int after, const PlayerSnapshot& player,
          Mark mark) {
  int n = 0;
  for (const auto& e : battle.log().EventsAfter(after)) {
    if (RoleInk::Choose(player, e) == mark) ++n;
  }
  return n;
}

TEST(RoleInk_OnlyTheGuardWhoReceivedBlock) {
  const auto guard = Setup("inkguard", {"paper_press"});
  auto b =
      GameContent::Instance().CreateBattle({guard, guard}, {"moon_carp"}, 5);
  b->Start();
  const auto s = b->Snapshot();
  const int before = b->log().last_sequence();
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(Count(*b, before, s.players[0], Mark::kWard), 0);
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kWard), 1);
}

TEST(RoleInk_PoisonFollowsEachTargetAndChecksTheCaster) {
  auto b = GameContent::Instance().CreateBattle(
      {Setup("blightscribe", {"miasma"}), Setup("inkguard", {"corrode"})},
      {"moon_carp", "moon_carp"}, 5);
  b->Start();
  const auto s = b->Snapshot();
  int before = b->log().last_sequence();
  EXPECT_EQ(Play(*b, "miasma"), RejectReason::kNone);
  EXPECT_EQ(Count(*b, before, s.players[0], Mark::kVenom), 2);
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kVenom), 0);
  before = b->log().last_sequence();
  EXPECT_EQ(Play(*b, "corrode", 0, 1), RejectReason::kNone);
  EXPECT_EQ(Count(*b, before, s.players[0], Mark::kVenom), 0);
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kVenom), 0);
}

TEST(RoleInk_TeamGlyphReachesLivingCarversOnly) {
  Glyph ten("ten", "十", {Stroke::kHeng, Stroke::kShu}, GlyphScope::kEachPlayer,
            Effects(std::make_unique<BlockEffect>(5)));
  auto b = GameContent::Instance().CreateBattle(
      {Setup("inkguard", {"paper_press", "ink_hold"}),
       Setup("seal_carver", {"paper_press"})},
      {"moon_carp"}, 5);
  b->EnableCopybook({&ten});
  b->Start();
  auto s = b->Snapshot();
  const int before = b->log().last_sequence();
  EXPECT_EQ(Play(*b, "paper_press"), RejectReason::kNone);
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kSeal), 0);
  EXPECT_EQ(Play(*b, "ink_hold"), RejectReason::kNone);
  EXPECT_EQ(Count(*b, before, s.players[0], Mark::kSeal), 0);
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kSeal), 1);
  s.players[1].alive = false;
  EXPECT_EQ(Count(*b, before, s.players[1], Mark::kSeal), 0);
}

TEST(RoleInk_LanternLightsOnEnergyGain) {
  auto b = GameContent::Instance().CreateBattle(
      {Setup("lantern_keeper", {"brushstroke", "brushstroke", "brushstroke"})},
      {"moon_carp"}, 5);
  b->Start();
  const auto s = b->Snapshot();
  const int before = b->log().last_sequence();
  for (int i = 1; i <= 3; ++i) {
    EXPECT_EQ(Play(*b, "brushstroke", 0), RejectReason::kNone);
    EXPECT_EQ(Count(*b, before, s.players[0], Mark::kFlame), i == 3 ? 1 : 0);
  }
}

TEST(RoleInk_SkipZeroGainAndPoisonTicks) {
  PlayerSnapshot p;
  p.name = "甲";
  p.character_id = "inkguard";
  BattleEvent e;
  e.target = p.name;
  e.type = EventType::kBlockGained;
  EXPECT_EQ(RoleInk::Choose(p, e), Mark::kNone);
  p.character_id = "blightscribe";
  e.source = p.name;
  e.type = EventType::kPoisonTick;
  e.value = 2;
  EXPECT_EQ(RoleInk::Choose(p, e), Mark::kNone);
}

TEST(RoleInk_OneStrokePerUnitWithoutExtendingTheTimeline) {
  RoleInk a, b;
  EXPECT_TRUE(a.Start(Mark::kSeal, 0.0f));
  EXPECT_TRUE(a.ReplacesGuard(0.1f));
  EXPECT_FALSE(a.Start(Mark::kSeal, 0.2f));
  EXPECT_TRUE(b.Start(Mark::kFlame, 0.2f));
  EXPECT_FALSE(b.ReplacesGuard(0.2f));
  EXPECT_FALSE(a.ReplacesGuard(RoleInk::Duration()));
  EXPECT_TRUE(a.Start(Mark::kWard, RoleInk::Duration()));
  EXPECT_TRUE(a.ReplacesGuard(RoleInk::Duration()));
}
}  // namespace
