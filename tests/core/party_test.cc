// 三到四名玩家的战斗规则：指定给哪个队友、有人中途离开、敌人按人数加码。
// 不涉及网络，只测 Battle 和 GameContent。
#include <cstddef>
#include <cstdint>

#include "core/content/game_content.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

// 几名玩家对一个敌人的战斗，已经 Start。hp 是每名玩家的生命上限。
std::unique_ptr<Battle> PartyBattle(
    const std::vector<std::vector<std::string>>& decks,
    std::unique_ptr<Enemy> enemy, const std::vector<int>& hp = {}) {
  static const char* const kNames[] = {"甲", "乙", "丙", "丁"};
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  for (std::size_t i = 0; i < decks.size(); ++i) {
    players.push_back(Hero(decks[i], kNames[i], i < hp.size() ? hp[i] : 50));
  }
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(std::move(enemy));
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), 5));
  battle->Start();
  return battle;
}

RejectReason PassTo(Battle& battle, const std::string& card_id,
                    PlayerIndex player, int teammate) {
  return battle
      .Execute(Command::PassCard(player, HandIndex(battle, card_id, player),
                                 teammate))
      .reason;
}

// ---------- 人数 ----------

TEST(Party_BattleTakesUpToFourPlayers) {
  EXPECT_EQ(kMaxPlayers, 4);
  auto battle = PartyBattle(
      {{"strike6"}, {"strike6"}, {"strike6"}, {"strike6"}}, Dummy(60));
  EXPECT_EQ(battle->Snapshot().players.size(), 4u);
  for (PlayerIndex i = 0; i < 4; ++i) {
    EXPECT_EQ(Play(*battle, "strike6", 0, i), RejectReason::kNone);
  }
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 36);

  // 五个人不行。
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  for (int i = 0; i < 5; ++i) {
    players.push_back(Hero({"strike6"}));
  }
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(60));
  EXPECT_THROW(Battle(std::move(players), std::move(enemies), 1),
               std::invalid_argument);
}

TEST(Party_EnemyWaitsForAllFour) {
  auto battle =
      PartyBattle({{"strike6"}, {"strike6"}, {"strike6"}, {"strike6"}},
                  Dummy(60, AttackIntent(5, kNoTarget)));
  for (PlayerIndex i = 0; i < 3; ++i) {
    EXPECT_EQ(EndTurn(*battle, i), RejectReason::kNone);
    EXPECT_EQ(battle->Snapshot().turn_number, 1);
  }
  EXPECT_EQ(EndTurn(*battle, 3), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 2);
  for (std::size_t i = 0; i < 4; ++i) {
    EXPECT_EQ(s.players[i].hp, 45);  // 全体攻击打到每个人
  }
}

// ---------- 指定队友 ----------

TEST(Party_AllyCardGoesToTheChosenTeammate) {
  auto battle = PartyBattle({{"guard_ally7"}, {"strike6"}, {"strike6"}},
                            Dummy(60));
  EXPECT_EQ(Play(*battle, "guard_ally7", 2, 0), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[2].block, 7);
  EXPECT_EQ(s.players[1].block, 0);
  EXPECT_EQ(s.players[0].block, 0);
}

TEST(Party_AllyCardDefaultsToTheMostHurtTeammate) {
  // 丙的生命最少：不指定时给他。
  auto battle =
      PartyBattle({{"guard_ally7", "guard_ally7"}, {"strike6"}, {"strike6"}},
                  Dummy(60), {50, 40, 30});
  EXPECT_EQ(Play(*battle, "guard_ally7", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[2].block, 7);
  EXPECT_EQ(battle->Snapshot().players[1].block, 0);

  // 生命一样时给编号小的；自己不算队友。
  auto even = PartyBattle({{"strike6"}, {"guard_ally7"}, {"strike6"}},
                          Dummy(60));
  EXPECT_EQ(Play(*even, "guard_ally7", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(even->Snapshot().players[0].block, 7);
  EXPECT_EQ(even->Snapshot().players[1].block, 0);
  EXPECT_EQ(even->Snapshot().players[2].block, 0);
}

TEST(Party_AllyCardRejectsAWrongTeammate) {
  // 丙只有 5 点生命，第一回合就被打倒。
  auto battle = PartyBattle(
      {{"guard_ally7", "guard_ally7"}, {"strike6"}, {"strike6"}},
      Dummy(60, AttackIntent(10, 2)), {50, 50, 5});
  // 指自己、指不存在的人：拒绝，牌和能量都不动。
  EXPECT_EQ(Play(*battle, "guard_ally7", 0, 0), RejectReason::kInvalidTarget);
  EXPECT_EQ(Play(*battle, "guard_ally7", 3, 0), RejectReason::kInvalidTarget);
  EXPECT_EQ(Play(*battle, "guard_ally7", -7, 0), RejectReason::kInvalidTarget);
  EXPECT_EQ(battle->Snapshot().players[0].energy, 3);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 2u);

  for (PlayerIndex i = 0; i < 3; ++i) {
    EndTurn(*battle, i);
  }
  EXPECT_FALSE(battle->Snapshot().players[2].alive);
  // 指已经倒下的人也不行；不指定时落到还活着的乙身上。
  EXPECT_EQ(Play(*battle, "guard_ally7", 2, 0), RejectReason::kInvalidTarget);
  EXPECT_EQ(Play(*battle, "guard_ally7", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[1].block, 7);
}

TEST(Party_AllyCardFallsBackToSelfWhenEveryoneElseIsDown) {
  auto battle = PartyBattle({{"guard_ally7"}, {"strike6"}, {"strike6"}},
                            Dummy(60), {50, 50, 50});
  battle->Forfeit(1);
  battle->Forfeit(2);
  EXPECT_EQ(Play(*battle, "guard_ally7", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[0].block, 7);
}

TEST(Party_CardIsPassedToTheChosenTeammate) {
  auto battle =
      PartyBattle({{"strike6", "block5"}, {"heavy14"}, {"poison4"}}, Dummy(60));
  EXPECT_EQ(PassTo(*battle, "strike6", 0, 2), RejectReason::kNone);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[2].hand.size(), 2u);
  EXPECT_EQ(s.players[1].hand.size(), 1u);
  EXPECT_TRUE(HandIndex(*battle, "strike6", 2) >= 0);
  // 日志里写的是递给了谁。
  bool logged = false;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kCardPassed) {
      logged = true;
      EXPECT_EQ(event.source, std::string("甲"));
      EXPECT_EQ(event.target, std::string("丙"));
    }
  }
  EXPECT_TRUE(logged);

  // 递给自己、递给不存在的人：拒绝，这回合递牌的机会还在。
  EXPECT_EQ(PassTo(*battle, "heavy14", 1, 1), RejectReason::kInvalidTarget);
  EXPECT_EQ(PassTo(*battle, "heavy14", 1, 4), RejectReason::kInvalidTarget);
  EXPECT_FALSE(battle->Snapshot().players[1].passed_card);
  EXPECT_EQ(PassTo(*battle, "heavy14", 1, 0), RejectReason::kNone);
  EXPECT_TRUE(HandIndex(*battle, "heavy14", 0) >= 0);
}

TEST(Party_PassChecksTheChosenTeammateNotJustAnyone) {
  auto battle =
      PartyBattle({{"strike6"}, {"strike6"}, {"strike6"}}, Dummy(60));
  EXPECT_EQ(EndTurn(*battle, 1), RejectReason::kNone);
  // 乙已经结束回合：递给他不行，递给丙可以。
  EXPECT_EQ(PassTo(*battle, "strike6", 0, 1),
            RejectReason::kTeammateTurnEnded);
  EXPECT_EQ(PassTo(*battle, "strike6", 0, 2), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[2].hand.size(), 2u);
}

// ---------- 有人中途离开 ----------

TEST(Forfeit_CharacterFallsAndTheOthersFightOn) {
  auto battle = PartyBattle({{"strike6"}, {"strike6"}, {"strike6"}},
                            Dummy(60, AttackIntent(5, kNoTarget)));
  battle->Forfeit(1);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_FALSE(s.players[1].alive);
  EXPECT_EQ(s.players[1].hp, 0);
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(CountEvents(*battle, EventType::kPlayerLeft), 1);
  // 先写「离开」，再写「倒下」。
  int left_at = 0;
  int died_at = 0;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kPlayerLeft) {
      left_at = event.sequence;
      EXPECT_EQ(event.target, std::string("乙"));
    }
    if (event.type == EventType::kUnitDied && event.target == "乙") {
      died_at = event.sequence;
    }
  }
  EXPECT_TRUE(left_at > 0 && died_at > left_at);

  // 离开的人不能再操作；其余两人结束回合后敌人照常行动。
  EXPECT_TRUE(Play(*battle, "strike6", 0, 1) != RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "strike6", 0, 0), RejectReason::kNone);
  EXPECT_EQ(EndTurn(*battle, 0), RejectReason::kNone);
  EXPECT_EQ(EndTurn(*battle, 2), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 2);
  EXPECT_EQ(s.players[0].hp, 45);
  EXPECT_EQ(s.players[1].hp, 0);
  EXPECT_EQ(s.players[2].hp, 45);
}

TEST(Forfeit_TurnMovesOnWhenTheLeaverWasTheLastOneWaitedFor) {
  auto battle = PartyBattle({{"strike6"}, {"strike6"}, {"strike6"}},
                            Dummy(60, AttackIntent(5, kNoTarget)));
  EXPECT_EQ(EndTurn(*battle, 0), RejectReason::kNone);
  EXPECT_EQ(EndTurn(*battle, 2), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().turn_number, 1);  // 还在等乙
  battle->Forfeit(1);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 2);
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(s.players[0].hp, 45);
  EXPECT_FALSE(s.players[0].ended_turn);
}

TEST(Forfeit_LastPlayerLeavingLosesTheBattle) {
  auto battle = PartyBattle({{"strike6"}, {"strike6"}}, Dummy(60));
  battle->Forfeit(0);
  EXPECT_EQ(battle->Snapshot().phase, BattlePhase::kPlayerTurn);
  battle->Forfeit(1);
  EXPECT_EQ(battle->Snapshot().phase, BattlePhase::kDefeat);
  EXPECT_TRUE(battle->IsOver());
}

TEST(Forfeit_IgnoresCallsThatMakeNoSense) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Hero({"strike6"}, "甲"));
  players.push_back(Hero({"strike6"}, "乙"));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(6));
  Battle battle(std::move(players), std::move(enemies), 5);
  battle.Forfeit(0);  // 还没开始
  EXPECT_EQ(CountEvents(battle, EventType::kPlayerLeft), 0);
  battle.Start();
  battle.Forfeit(-1);
  battle.Forfeit(2);
  EXPECT_EQ(CountEvents(battle, EventType::kPlayerLeft), 0);
  battle.Forfeit(1);
  battle.Forfeit(1);  // 已经离开的人再离开一次
  EXPECT_EQ(CountEvents(battle, EventType::kPlayerLeft), 1);

  // 打赢之后再有人掉线，结果不变。
  EXPECT_EQ(Play(battle, "strike6", 0, 0), RejectReason::kNone);
  EXPECT_EQ(battle.Snapshot().phase, BattlePhase::kVictory);
  const int events = battle.log().last_sequence();
  battle.Forfeit(0);
  EXPECT_EQ(battle.Snapshot().phase, BattlePhase::kVictory);
  EXPECT_EQ(battle.log().last_sequence(), events);
  EXPECT_TRUE(battle.Snapshot().players[0].alive);
}

TEST(Forfeit_EventReadsAsALineOfLog) {
  auto battle = PartyBattle({{"strike6"}, {"strike6"}}, Dummy(60));
  battle->Forfeit(1);
  EXPECT_TRUE(LogText(*battle).find("乙 离开了战斗") != std::string::npos);
}

// ---------- 敌人按人数加码 ----------

TEST(Scaling_EnemyHpAndStrengthGrowWithThePartySize) {
  EXPECT_EQ(GameContent::CoopEnemyHpPercent(1), 100);
  EXPECT_EQ(GameContent::CoopEnemyHpPercent(2), 150);
  EXPECT_EQ(GameContent::CoopEnemyHpPercent(3), 200);
  EXPECT_EQ(GameContent::CoopEnemyHpPercent(4), 250);
  EXPECT_EQ(GameContent::CoopEnemyStrength(1), 0);
  EXPECT_EQ(GameContent::CoopEnemyStrength(2), 0);
  EXPECT_EQ(GameContent::CoopEnemyStrength(3), 1);
  EXPECT_EQ(GameContent::CoopEnemyStrength(4), 2);

  const GameContent content;
  PlayerSetup guard;
  guard.character_id = "inkguard";
  PlayerSetup scribe;
  scribe.character_id = "blightscribe";
  const int base =
      content.CreateBattle({guard}, {"paper_wraith"}, 5)->Snapshot().enemies[0]
          .max_hp;

  auto three =
      content.CreateBattle({guard, scribe, guard}, {"paper_wraith"}, 5);
  EXPECT_EQ(three->Snapshot().enemies[0].max_hp, base * 2);
  EXPECT_EQ(three->Snapshot().enemies[0].strength, 1);

  auto four = content.CreateBattle({guard, scribe, guard, scribe},
                                   {"paper_wraith"}, 5);
  EXPECT_EQ(four->Snapshot().enemies[0].max_hp, base * 250 / 100);
  EXPECT_EQ(four->Snapshot().enemies[0].strength, 2);

  // 人数的加码和难度的加码叠在一起。
  BattleTuning tuning;
  tuning.enemy_hp_percent = 115;
  tuning.enemy_strength = 2;
  auto hard = content.CreateBattle({guard, scribe, guard, scribe},
                                   {"paper_wraith"}, 5, tuning);
  EXPECT_EQ(hard->Snapshot().enemies[0].max_hp, base * (250 * 115 / 100) / 100);
  EXPECT_EQ(hard->Snapshot().enemies[0].strength, 4);
}

TEST(Scaling_OnlyClashingNamesGetASeatSuffix) {
  const GameContent content;
  PlayerSetup guard;
  guard.character_id = "inkguard";
  PlayerSetup scribe;
  scribe.character_id = "blightscribe";
  auto battle = content.CreateBattle({guard, scribe, guard, scribe},
                                     {"paper_wraith"}, 5);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].name, std::string("砚卫（房主）"));
  EXPECT_EQ(s.players[1].name, std::string("蚀师（2 号位）"));
  EXPECT_EQ(s.players[2].name, std::string("砚卫（3 号位）"));
  EXPECT_EQ(s.players[3].name, std::string("蚀师（4 号位）"));

  // 没有重名的人名字不变。
  auto mixed = content.CreateBattle({guard, scribe, guard}, {"paper_wraith"}, 5);
  const BattleSnapshot m = mixed->Snapshot();
  EXPECT_EQ(m.players[0].name, std::string("砚卫（房主）"));
  EXPECT_EQ(m.players[1].name, std::string("蚀师"));
  EXPECT_EQ(m.players[2].name, std::string("砚卫（3 号位）"));
}

TEST(Scaling_GlyphTextSaysEveryoneNotBoth) {
  const GameContent content;
  PlayerSetup guard;
  guard.character_id = "inkguard";
  // 给每名玩家各一份的字，说明里两个人时写「两人各自」，更多人时写
  // 「每人各自」。几个种子里总会翻到这样的字。
  bool seen_everyone = false;
  for (std::uint32_t seed = 1; seed <= 12; ++seed) {
    auto battle =
        content.CreateBattle({guard, guard, guard}, {"paper_wraith"}, seed);
    battle->Start();
    const CopybookSnapshot book = battle->Snapshot().copybook;
    for (const std::string& effect : {book.current.effect, book.next.effect}) {
      EXPECT_TRUE(effect.find("两人各自") == std::string::npos);
      seen_everyone =
          seen_everyone || effect.find("每人各自") != std::string::npos;
    }
  }
  EXPECT_TRUE(seen_everyone);
}

TEST(Scaling_EncounterBattleUsesTheGivenSeatNames) {
  const GameContent content;
  const std::string encounter = content.encounters().front().id;
  const std::vector<std::string> seats = {"1 号位", "2 号位", "3 号位",
                                          "4 号位"};
  auto battle = content.CreateEncounterBattle(
      {"inkguard", "blightscribe", "inkguard"}, encounter, 9, seats);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players.size(), 3u);
  EXPECT_EQ(s.players[0].name, std::string("砚卫（1 号位）"));
  EXPECT_EQ(s.players[1].name, std::string("蚀师"));
  EXPECT_EQ(s.players[2].name, std::string("砚卫（3 号位）"));
}

}  // namespace
