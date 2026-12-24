#include "ui/boss_hint.h"

#include <memory>
#include <vector>

#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "net/byte_buffer.h"
#include "net/message.h"
#include "test_framework.h"
#include "test_support.h"

namespace {
using namespace test;  // NOLINT

// 只发快照，不带事件。断线重连也应拿到相同进度。
BattleSnapshot Reconnect(const BattleSnapshot& s) {
  return DecodeMessage(EncodeMessage(Message::StateUpdate({}, s))).snapshot;
}

BossHint Hint(const BattleSnapshot& s) {
  return BossHint::Read(s.enemies.front(), s);
}

PlayerSetup Lamp() {
  PlayerSetup p;
  p.character_id = "lantern_keeper";
  p.deck_ids.assign(4, "paper_press");
  return p;
}

TEST(BossHint_MoonUsesOneLivingPlayerNotTheTeamSum) {
  auto b =
      GameContent::Instance().CreateBattle({Lamp(), Lamp()}, {"moon_carp"}, 7);
  b->Start();
  for (int seat = 0; seat < 2; ++seat) {
    for (int n = 0; n < 2; ++n) {
      EXPECT_EQ(Play(*b, "paper_press", kNoTarget, seat), RejectReason::kNone);
    }
  }
  const auto two = Hint(b->Snapshot());
  EXPECT_EQ(two.progress, 2);
  EXPECT_FALSE(two.broken);
  Play(*b, "paper_press");
  Play(*b, "paper_press");
  auto s = Reconnect(b->Snapshot());
  const auto four = Hint(s);
  EXPECT_TRUE(four.broken);
  EXPECT_EQ(four.ChangeFrom(two), BossHint::Effect::kMoonBreak);
  EXPECT_EQ(four.ChangeFrom(four), BossHint::Effect::kNone);
  EXPECT_EQ(four.ChangeFrom(BossHint()), BossHint::Effect::kNone);
  s.players[0].alive = false;
  EXPECT_EQ(Hint(s).progress, 2);
  EXPECT_FALSE(Hint(s).broken);
  EndTurn(*b, 0);
  EXPECT_TRUE(Hint(Reconnect(b->Snapshot())).broken);
  EndTurn(*b, 1);
  EXPECT_EQ(b->Snapshot().enemies[0].block, 0);
  EXPECT_EQ(Hint(b->Snapshot()).sign, BossHint::Sign::kNone);
}

TEST(BossHint_MoonSuggestsSomeoneWhoCanStillAct) {
  auto b =
      GameContent::Instance().CreateBattle({Lamp(), Lamp()}, {"moon_carp"}, 7);
  b->Start();
  for (int i = 0; i < 3; ++i) Play(*b, "paper_press");
  EXPECT_EQ(Play(*b, "paper_press", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(EndTurn(*b, 0), RejectReason::kNone);
  const auto s = Reconnect(b->Snapshot());
  const auto h = Hint(s);
  EXPECT_EQ(h.progress, 1);
  EXPECT_EQ(h.detail.find(s.players[1].name), 0u);
  EXPECT_FALSE(h.broken);
}

TEST(BossHint_TeamSealSurvivesPageTurnAndResetsOnNextCycle) {
  PlayerSetup p;
  p.character_id = "inkguard";
  p.deck_ids = {"brushstroke", "guard_strike", "trace_copy+"};
  auto b = GameContent::Instance().CreateBattle({p, p}, {"slip_master"}, 38);
  b->Start();
  EXPECT_EQ(Play(*b, "trace_copy+"), RejectReason::kNone);
  const auto old = Hint(b->Snapshot());
  EXPECT_EQ(old.total, 2);
  EXPECT_EQ(old.progress, 1);
  EXPECT_EQ(Play(*b, "trace_copy+", kNoTarget, 1), RejectReason::kNone);
  auto s = Reconnect(b->Snapshot());
  EXPECT_EQ(s.copybook.completed_count, 1);
  EXPECT_TRUE(Hint(s).broken);
  EXPECT_EQ(Hint(s).ChangeFrom(old), BossHint::Effect::kSealBreak);
  EXPECT_EQ(Hint(s).ChangeFrom(BossHint()), BossHint::Effect::kNone);
  for (int i = 0; i < 3; ++i) {
    EndTurn(*b, 0);
    EndTurn(*b, 1);
    EXPECT_EQ(b->Snapshot().enemies[0].strength, 0);
  }
  s = Reconnect(b->Snapshot());
  EXPECT_EQ(Hint(s).sign, BossHint::Sign::kSeal);
  EXPECT_FALSE(Hint(s).broken);
  EndTurn(*b, 0);
  EndTurn(*b, 1);
  EXPECT_EQ(b->Snapshot().enemies[0].block, 18);
}

void CheckTransition(std::unique_ptr<Enemy> boss, BossHint::Effect expected) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(GameContent::Instance().CreatePlayer(Lamp()));
  auto* unit = boss.get();
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(std::move(boss));
  Battle b(std::move(players), std::move(enemies), 38);
  b.Start();
  const auto first = b.Snapshot().enemies[0].intent.name;
  unit->LoseHp(unit->max_hp() / 2);
  auto half = Hint(b.Snapshot());
  EXPECT_FALSE(half.second);
  EXPECT_EQ(half.note, std::string("将转阶"));
  EXPECT_EQ(b.Snapshot().enemies[0].intent.name, first);
  EndTurn(b);
  const auto next = Hint(Reconnect(b.Snapshot()));
  EXPECT_TRUE(next.second);
  EXPECT_EQ(next.ChangeFrom(half), expected);
  EXPECT_EQ(next.ChangeFrom(BossHint()), BossHint::Effect::kNone);
  EndTurn(b);
  EXPECT_EQ(Hint(b.Snapshot()).ChangeFrom(next), BossHint::Effect::kNone);
}

TEST(BossHint_SteleWaitsForLockedMove) {
  CheckTransition(std::make_unique<BlankStele>(), BossHint::Effect::kCrack);
}

TEST(BossHint_ShadeWaitsForLockedMove) {
  CheckTransition(std::make_unique<AbyssShade>(), BossHint::Effect::kSurge);
}

TEST(BossHint_ShadeSummonIsAnnouncedBeforeDropActs) {
  auto b = GameContent::Instance().CreateBattle({Lamp()}, {"abyss_shade"}, 38);
  b->Start();
  EndTurn(*b);
  EndTurn(*b);
  EXPECT_EQ(Hint(b->Snapshot()).note, std::string("召唤墨滴"));
  EXPECT_EQ(b->Snapshot().enemies.size(), 1u);
  EndTurn(*b);
  auto s = Reconnect(b->Snapshot());
  EXPECT_EQ(s.enemies.size(), 2u);
  EXPECT_EQ(s.enemies.back().id, std::string(InkDrop::kId));
  EXPECT_FALSE(BossHint::Read(s.enemies.back(), s).boss);
}

TEST(BossHint_MultiHitThreatAndNoEffectForOrdinaryEnemies) {
  BattleSnapshot s;
  EnemySnapshot e;
  e.id = MoonCarp::kId;
  e.intent.damage = 10;
  e.intent.hits = 2;
  EXPECT_TRUE(BossHint::Read(e, s).danger);
  e.intent.hits = 1;
  EXPECT_FALSE(BossHint::Read(e, s).danger);
  e.id = InkDrop::kId;
  e.intent.damage = 30;
  EXPECT_FALSE(BossHint::Read(e, s).boss);
  e.id = BlankStele::kId;
  e.alive = false;
  EXPECT_FALSE(BossHint::Read(e, s).boss);
}

TEST(BossHint_RejectsUnknownNetworkState) {
  BattleSnapshot s;
  s.enemies.emplace_back();
  s.enemies[0].boss_state = static_cast<BossState>(255);
  EXPECT_THROW(Reconnect(s), DecodeError);
}
}  // namespace
