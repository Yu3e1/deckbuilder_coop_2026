// 双人合作战斗的规则测试（不涉及网络，只测 Battle 对两名玩家的处理）。
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

std::unique_ptr<Battle> CoopBattle(std::unique_ptr<PlayerCharacter> host,
                                   std::unique_ptr<PlayerCharacter> guest,
                                   std::unique_ptr<Enemy> enemy) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(host));
  players.push_back(std::move(guest));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(std::move(enemy));
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), 3));
  battle->Start();
  return battle;
}

TEST(Coop_EachPlayerHasOwnHandAndEnergy) {
  auto battle =
      CoopBattle(Hero({"strike6", "strike6"}, "房主"),
                 Hero({"heavy14", "block5", "block5"}, "客机"), Dummy(60));
  EXPECT_EQ(Play(*battle, "heavy14", 0, 1), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].energy, 3);  // 房主的能量没有被动到
  EXPECT_EQ(s.players[0].hand.size(), 2u);
  EXPECT_EQ(s.players[1].energy, 1);
  EXPECT_EQ(s.players[1].hand.size(), 2u);
  EXPECT_EQ(s.enemies[0].hp, 46);
}

TEST(Coop_PlayersCanActInAnyOrder) {
  auto battle = CoopBattle(Hero({"strike6", "strike6"}, "房主"),
                           Hero({"strike6", "strike6"}, "客机"), Dummy(60));
  EXPECT_EQ(Play(*battle, "strike6", 0, 1), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "strike6", 0, 0), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "strike6", 0, 1), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 42);
}

TEST(Coop_EnemyActsOnlyAfterBothEndTurn) {
  auto battle = CoopBattle(Hero({"strike6"}, "房主"), Hero({"strike6"}, "客机"),
                           Dummy(60, AttackIntent(5, kNoTarget)));
  EXPECT_EQ(EndTurn(*battle, 0), RejectReason::kNone);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);  // 还在等客机
  EXPECT_TRUE(s.players[0].ended_turn);
  EXPECT_FALSE(s.players[1].ended_turn);
  EXPECT_EQ(s.players[0].hp, 50);

  // 已经结束回合的玩家不能再出牌，也不能重复结束。
  EXPECT_EQ(battle->Execute(Command::PlayCard(0, 0, 0)).reason,
            RejectReason::kNotYourTurn);
  EXPECT_EQ(EndTurn(*battle, 0), RejectReason::kNotYourTurn);
  // 客机还可以继续出牌。
  EXPECT_EQ(Play(*battle, "strike6", 0, 1), RejectReason::kNone);

  EXPECT_EQ(EndTurn(*battle, 1), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 2);
  EXPECT_EQ(s.players[0].hp, 45);  // 全体攻击打到两个人
  EXPECT_EQ(s.players[1].hp, 45);
  EXPECT_FALSE(s.players[0].ended_turn);
}

TEST(Coop_AllyCardTargetsTeammate) {
  auto battle = CoopBattle(Hero({"guard_ally7"}, "房主"),
                           Hero({"block5"}, "客机"), Dummy(60));
  EXPECT_EQ(Play(*battle, "guard_ally7", kNoTarget, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
  EXPECT_EQ(battle->Snapshot().players[1].block, 7);
}

TEST(Solo_AllyCardTargetsSelf) {
  auto battle = SoloBattle(Hero({"guard_ally7"}), Dummy(60));
  EXPECT_EQ(Play(*battle, "guard_ally7"), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[0].block, 7);
}

TEST(Coop_SingleAttackHitsIntendedPlayer) {
  auto battle = CoopBattle(Hero({"block5"}, "房主"), Hero({"block5"}, "客机"),
                           Dummy(60, AttackIntent(9, 1)));
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.target_player, 1);
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 50);
  EXPECT_EQ(battle->Snapshot().players[1].hp, 41);
}

TEST(Coop_BattleContinuesWhenOnePlayerDies) {
  auto battle =
      CoopBattle(Hero({"strike6"}, "房主"), Hero({"strike6"}, "客机", 5),
                 Dummy(60, AttackIntent(9, 1)));
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_FALSE(s.players[1].alive);
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);  // 房主还活着，战斗继续
  // 阵亡玩家不能操作。
  EXPECT_EQ(EndTurn(*battle, 1), RejectReason::kNotYourTurn);
  // 只需要存活的玩家结束回合，敌人就会行动；原目标已阵亡，改打存活者。
  EXPECT_EQ(EndTurn(*battle, 0), RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.turn_number, 3);
  EXPECT_EQ(s.players[0].hp, 41);
}

TEST(Coop_RelicsResolveHostFirst) {
  std::vector<std::string> record;
  std::unique_ptr<PlayerCharacter> host = Hero({"strike6"}, "房主");
  host->AddRelic(
      std::unique_ptr<Relic>(new RecordingRelic("房主遗物", &record)));
  std::unique_ptr<PlayerCharacter> guest = Hero({"strike6"}, "客机");
  guest->AddRelic(
      std::unique_ptr<Relic>(new RecordingRelic("客机遗物", &record)));
  auto battle = CoopBattle(std::move(host), std::move(guest), Dummy(60));
  EXPECT_EQ(record.size(), 2u);
  EXPECT_EQ(record[0], std::string("房主遗物:battle_start:hand=0"));
  EXPECT_EQ(record[1], std::string("客机遗物:battle_start:hand=0"));
  // 出牌类遗物只对自己的牌触发。
  Play(*battle, "strike6", 0, 1);
  EXPECT_EQ(record.size(), 3u);
  EXPECT_EQ(record[2], std::string("客机遗物:card:strike6"));
}

// ---- 递牌 ----

// 把手里的某张牌递给队友，返回被拒绝的原因。
RejectReason Pass(Battle& battle, const std::string& card_id,
                  PlayerIndex player) {
  return battle
      .Execute(Command::PassCard(player, HandIndex(battle, card_id, player)))
      .reason;
}

TEST(Pass_MovesTheCardToTheTeammatesHandForFree) {
  auto battle = CoopBattle(Hero({"strike6", "block5"}, "房主"),
                           Hero({"strike6"}, "客机"), Dummy(60));
  EXPECT_FALSE(battle->Snapshot().players[0].passed_card);
  EXPECT_EQ(Pass(*battle, "block5", 0), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hand.size(), 1u);
  EXPECT_EQ(s.players[1].hand.size(), 2u);
  EXPECT_EQ(HandIndex(*battle, "block5", 0), -1);
  EXPECT_EQ(HandIndex(*battle, "block5", 1), 1);  // 放在队友手牌的最右边
  EXPECT_EQ(s.players[0].energy, 3);              // 不花能量
  EXPECT_TRUE(s.players[0].passed_card);
  EXPECT_FALSE(s.players[1].passed_card);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardPassed), 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardPlayed), 0);
  const BattleEvent& event = battle->log().events().back();
  EXPECT_TRUE(event.type == EventType::kCardPassed);
  EXPECT_EQ(event.source, std::string("房主"));
  EXPECT_EQ(event.target, std::string("客机"));
  EXPECT_EQ(event.detail, std::string("block5"));

  // 队友可以把它打出来，效果算在队友身上，花的是队友的能量。
  EXPECT_EQ(Play(*battle, "block5", kNoTarget, 1), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[1].block, 5);
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
  EXPECT_EQ(battle->Snapshot().players[1].energy, 2);
}

TEST(Pass_OncePerTurnForEachPlayer) {
  auto battle = CoopBattle(Hero({"strike6", "block5", "block5"}, "房主"),
                           Hero({"strike6", "strike6"}, "客机"), Dummy(60));
  EXPECT_EQ(Pass(*battle, "block5", 0), RejectReason::kNone);
  EXPECT_EQ(Pass(*battle, "block5", 0), RejectReason::kAlreadyPassed);
  // 被拒绝时什么都没变。
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 2u);
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), 3u);
  // 队友自己的那一次不受影响，刚收到的牌也可以递回去。
  EXPECT_EQ(Pass(*battle, "block5", 1), RejectReason::kNone);
  EXPECT_EQ(Pass(*battle, "strike6", 1), RejectReason::kAlreadyPassed);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 3u);

  // 下个回合又可以递了。
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  EXPECT_EQ(battle->Snapshot().turn_number, 2);
  EXPECT_FALSE(battle->Snapshot().players[0].passed_card);
  EXPECT_EQ(battle->Execute(Command::PassCard(0, 0)).reason,
            RejectReason::kNone);
}

TEST(Pass_CardStaysWithTheTeammateForTheRestOfTheBattle) {
  auto battle = CoopBattle(Hero({"strike6", "block5"}, "房主"),
                           Hero({"strike6"}, "客机"), Dummy(60));
  EXPECT_EQ(Pass(*battle, "block5", 0), RejectReason::kNone);
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  // 回合结束时它进了队友的弃牌堆，之后由队友抽到。
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 1u);
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), 2u);
  EXPECT_EQ(HandIndex(*battle, "block5", 0), -1);
  EXPECT_TRUE(HandIndex(*battle, "block5", 1) >= 0);
}

TEST(Pass_NeedsALivingTeammate) {
  auto solo = SoloBattle(Hero({"strike6"}), Dummy(60));
  EXPECT_EQ(solo->Execute(Command::PassCard(0, 0)).reason,
            RejectReason::kNoTeammate);

  // 客机第一回合被打倒之后，房主也没有人可以递了。
  auto battle =
      CoopBattle(Hero({"strike6"}, "房主"), Hero({"strike6"}, "客机", 5),
                 Dummy(60, AttackIntent(10, 1)));
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  EXPECT_FALSE(battle->Snapshot().players[1].alive);
  EXPECT_EQ(Pass(*battle, "strike6", 0), RejectReason::kNoTeammate);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardPassed), 0);
}

TEST(Pass_RejectedWhenEitherSideHasEndedTheTurn) {
  auto battle = CoopBattle(Hero({"strike6"}, "房主"), Hero({"strike6"}, "客机"),
                           Dummy(60));
  EXPECT_EQ(EndTurn(*battle, 1), RejectReason::kNone);
  // 队友已经结束回合：递过去他也用不了，回合结束还会被弃掉。
  EXPECT_EQ(Pass(*battle, "strike6", 0), RejectReason::kTeammateTurnEnded);
  // 自己结束回合之后不能再操作。
  EXPECT_EQ(battle->Execute(Command::PassCard(1, 0)).reason,
            RejectReason::kNotYourTurn);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 1u);
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), 0u);
}

TEST(Pass_RejectedWhenTheCardIsNotInHand) {
  auto battle = CoopBattle(Hero({"strike6"}, "房主"), Hero({"strike6"}, "客机"),
                           Dummy(60));
  EXPECT_EQ(battle->Execute(Command::PassCard(0, 1)).reason,
            RejectReason::kCardNotInHand);
  EXPECT_EQ(battle->Execute(Command::PassCard(0, -1)).reason,
            RejectReason::kCardNotInHand);
}

TEST(Pass_RejectedWhenTheTeammatesHandIsFull) {
  // 客机 15 张「抽 2 张」：打 5 张之后手牌正好 10 张，到了上限。
  const std::vector<std::string> draws(15, "draw2");
  auto battle =
      CoopBattle(Hero({"strike6"}, "房主"), Hero(draws, "客机"), Dummy(60));
  for (int i = 0; i < 5; ++i) {
    EXPECT_EQ(Play(*battle, "draw2", kNoTarget, 1), RejectReason::kNone);
  }
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), Deck::kMaxHandSize);
  EXPECT_EQ(Pass(*battle, "strike6", 0), RejectReason::kTeammateHandFull);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 1u);
  EXPECT_FALSE(battle->Snapshot().players[0].passed_card);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardPassed), 0);
  // 手牌满的人自己还是可以往外递的。
  EXPECT_EQ(Pass(*battle, "draw2", 1), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().players[1].hand.size(), Deck::kMaxHandSize - 1);
  EXPECT_EQ(Pass(*battle, "strike6", 0), RejectReason::kNone);
}

TEST(Pass_RejectedAfterTheBattleIsOver) {
  auto battle = CoopBattle(Hero({"strike6", "block5"}, "房主"),
                           Hero({"strike6"}, "客机"), Dummy(6));
  EXPECT_EQ(Play(*battle, "strike6", 0, 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().phase, BattlePhase::kVictory);
  EXPECT_EQ(Pass(*battle, "block5", 0), RejectReason::kBattleOver);
}

TEST(Pass_DoesNotCountAsPlayingACard) {
  std::vector<std::string> record;
  std::unique_ptr<PlayerCharacter> host = Hero({"strike6"}, "房主");
  host->AddRelic(
      std::unique_ptr<Relic>(new RecordingRelic("房主遗物", &record)));
  std::unique_ptr<PlayerCharacter> guest = Hero({"strike6"}, "客机");
  guest->AddRelic(
      std::unique_ptr<Relic>(new RecordingRelic("客机遗物", &record)));
  auto battle = CoopBattle(std::move(host), std::move(guest), Dummy(60));
  const std::size_t before = record.size();
  EXPECT_EQ(Pass(*battle, "strike6", 0), RejectReason::kNone);
  // 出牌类遗物不触发，递的人和收的人都不触发。
  EXPECT_EQ(record.size(), before);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 60);
}

}  // namespace
