// 从公开接口观察出牌、墨丸和成字，校验资源、目标与日志的顺序。
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

TEST(Commands_PressStrikeDealsDamageBeforeGivingBlock) {
  const auto& cards = GameContent::Instance().cards();
  auto hero = Hero({});
  hero->SetDeck(cards.Resolve({"press_strike"}));
  auto battle = SoloBattle(std::move(hero), Dummy(30));

  const auto& events = battle->log().events();
  const auto start = events.size();
  EXPECT_EQ(Play(*battle, "press_strike", 0), RejectReason::kNone);
  EXPECT_EQ(events.size(), start + 3);
  EXPECT_EQ(events.at(start).type, EventType::kCardPlayed);
  EXPECT_EQ(events.at(start + 1).type, EventType::kDamage);
  EXPECT_EQ(events.at(start + 2).type, EventType::kBlockGained);

  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 26);
  EXPECT_EQ(s.players[0].block, 4);
  EXPECT_EQ(s.players[0].energy, 2);
  EXPECT_EQ(s.players[0].discard_pile_ids.at(0), std::string("press_strike"));
}

TEST(Commands_OnlySuccessfulPlaysSpendEnergyAndCount) {
  auto battle = SoloBattle(Hero({"heavy14", "heavy14"}), Dummy(50));
  EXPECT_EQ(Play(*battle, "heavy14", 0), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "heavy14", 0), RejectReason::kNotEnoughEnergy);
  const auto before = battle->Snapshot();
  EXPECT_EQ(before.players[0].hand.size(), 1u);
  EXPECT_EQ(before.players[0].energy, 1);
  EXPECT_EQ(before.players[0].cards_played, 1);
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  const auto after = battle->Snapshot();
  EXPECT_EQ(after.players[0].energy, PlayerCharacter::kEnergyPerTurn);
  EXPECT_EQ(after.players[0].cards_played, 0);
}

TEST(Character_IllegalPlayKeepsCardEnergyAndCount) {
  auto hero = Hero({"heavy14", "heavy14"});
  std::mt19937 rng(1);
  hero->deck().Reset(rng);
  hero->BeginTurn();
  hero->deck().Draw(2, rng);
  hero->TakeCardForPlay(0);
  EXPECT_THROW(hero->TakeCardForPlay(0), std::logic_error);
  EXPECT_THROW(hero->TakeCardForPlay(1), std::out_of_range);
  EXPECT_EQ(hero->deck().hand().size(), 1u);
  EXPECT_EQ(hero->energy(), 1);
  EXPECT_EQ(hero->cards_played_this_turn(), 1);
}

TEST(Character_FailedPassPreservesCardAndAllowance) {
  auto giver = Hero({"strike6"});
  auto receiver = Hero({});
  std::mt19937 rng(1);
  giver->deck().Reset(rng);
  giver->BeginTurn();
  receiver->BeginTurn();
  giver->deck().Draw(1, rng);
  const Card* card = giver->deck().hand().at(0).card;
  for (std::size_t i = 0; i < Deck::kMaxHandSize; ++i) {
    EXPECT_TRUE(receiver->deck().AddToHand(card));
  }
  EXPECT_EQ(giver->CheckPassTo(*receiver), RejectReason::kTeammateHandFull);
  EXPECT_THROW(giver->PassCardTo(0, *receiver, 0), std::logic_error);
  EXPECT_FALSE(giver->passed_card());
  EXPECT_EQ(giver->deck().hand().size(), 1u);
  EXPECT_EQ(receiver->deck().hand().size(), Deck::kMaxHandSize);

  receiver->TakeCardForPlay(0);
  EXPECT_EQ(giver->PassCardTo(0, *receiver, 0), card);
  EXPECT_TRUE(giver->passed_card());
  EXPECT_TRUE(giver->deck().hand().empty());
  EXPECT_EQ(giver->energy(), PlayerCharacter::kEnergyPerTurn);
  EXPECT_EQ(giver->cards_played_this_turn(), 0);
  const HandCard played = receiver->TakeCardForPlay(Deck::kMaxHandSize - 1);
  EXPECT_EQ(played.card, card);
  EXPECT_EQ(played.passed_by, 0);
}

TEST(Character_TurnFlagsBelongToEachPlayer) {
  auto a = Hero({"strike6"});
  auto b = Hero({});
  std::mt19937 rng(1);
  a->deck().Reset(rng);
  a->BeginTurn();
  b->BeginTurn();
  a->deck().Draw(1, rng);
  a->PassCardTo(0, *b, 0);
  EXPECT_EQ(b->EndTurn(), 1);
  EXPECT_TRUE(a->CanAct());
  EXPECT_FALSE(b->CanAct());
  EXPECT_TRUE(a->passed_card());
  EXPECT_FALSE(b->passed_card());
  EXPECT_EQ(a->CheckPassTo(*b), RejectReason::kAlreadyPassed);
  EXPECT_EQ(b->CheckPassTo(*a), RejectReason::kNotYourTurn);

  a->EndTurn();
  a->BeginTurn();
  EXPECT_FALSE(a->passed_card());
  EXPECT_EQ(a->CheckPassTo(*b), RejectReason::kTeammateTurnEnded);
  b->BeginTurn();
  EXPECT_TRUE(b->CanAct());
  EXPECT_EQ(a->CheckPassTo(*b), RejectReason::kNone);
}

TEST(Commands_ItemAndCardRejectTheSameDeadTarget) {
  auto hero = Hero({"strike6"});
  hero->SetItems(GameContent::Instance().items().Resolve(
      {"pill_cinnabar", "pill_cinnabar"}));
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(6, IdleIntent(), "甲"));
  enemies.push_back(Dummy(30, IdleIntent(), "乙"));
  Battle battle(std::move(players), std::move(enemies), 1);
  battle.Start();
  EXPECT_TRUE(battle.Execute(Command::UseItem(0, 0, 0)).ok());
  const auto used = battle.Snapshot();
  EXPECT_EQ(used.players[0].cards_played, 0);
  EXPECT_EQ(used.players[0].energy, 3);
  EXPECT_EQ(battle.Execute(Command::UseItem(0, 0, 0)).reason,
            RejectReason::kInvalidTarget);
  EXPECT_EQ(battle.Snapshot().players[0].items.size(), 1u);
  EXPECT_EQ(Play(battle, "strike6", 0), RejectReason::kInvalidTarget);
  EXPECT_EQ(Play(battle, "strike6", 1), RejectReason::kNone);
  EXPECT_EQ(battle.Snapshot().enemies[1].hp, 24);
}

TEST(Commands_AllySelectionEndsWithTheCard) {
  const auto& cards = GameContent::Instance().cards();
  auto hero = Hero({}, "甲");
  hero->SetDeck(cards.Resolve({"pass_ink", "one_heart"}));
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  players.push_back(Hero({"strike6"}, "乙", 20));
  players.push_back(Hero({"strike6"}, "丙", 40));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(50));
  Battle battle(std::move(players), std::move(enemies), 9);
  battle.Start();
  // 先点名丙，再不选目标，系统应重新选择生命值最低的乙。
  EXPECT_EQ(Play(battle, "pass_ink", 2), RejectReason::kNone);
  EXPECT_EQ(Play(battle, "one_heart"), RejectReason::kNone);
  const auto s = battle.Snapshot();
  EXPECT_EQ(s.players[2].energy, 4);
  EXPECT_EQ(s.players[2].block, 0);
  EXPECT_EQ(s.players[1].block, 6);
  EXPECT_EQ(s.players[0].block, 6);
}

TEST(Commands_SelfCardSharesBlockWithLowestHpTeammate) {
  // 「对印」点自己，护盾却要同时给一名队友。自己的目标不能遮住默认队友。
  auto hero = Hero({});
  hero->SetDeck(GameContent::Instance().cards().Resolve({"seal_mirror"}));
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  players.push_back(Hero({"strike6"}, "乙", 40));
  players.push_back(Hero({"strike6"}, "丙", 20));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(50));
  Battle battle(std::move(players), std::move(enemies), 9);
  battle.Start();

  EXPECT_EQ(Play(battle, "seal_mirror"), RejectReason::kNone);
  const auto s = battle.Snapshot();
  EXPECT_EQ(s.players[0].block, 5);
  EXPECT_EQ(s.players[1].block, 0);
  EXPECT_EQ(s.players[2].block, 5);
}

TEST(Commands_SlipMasterCyclesAndResetsBrokenSeal) {
  const auto& content = GameContent::Instance();
  PlayerSetup setup;
  setup.character_id = "inkguard";
  // 只有撇、捺两种笔画，字帖必定选「人」。四张牌第一回合全在手中。
  setup.deck_ids = {"brushstroke", "guard_strike", "trace_copy+",
                    "trace_copy+"};
  auto battle = content.CreateBattle({setup}, {"slip_master"}, 38);
  battle->Start();
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("封简"));
  EXPECT_EQ(Play(*battle, "trace_copy+"), RejectReason::kNone);
  EXPECT_EQ(Play(*battle, "trace_copy+"), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().copybook.completed_count, 1);
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].strength, 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("散简"));
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("断编"));
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("封简"));
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].strength, 2);
  EXPECT_EQ(battle->Snapshot().enemies[0].block, 18);
}

}  // namespace
