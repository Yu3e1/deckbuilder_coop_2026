// Combatant、Deck、Registry、CardLibrary 的规则测试。
#include <random>
#include <stdexcept>

#include "core/common/registry.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

TEST(Combatant_DamageHitsBlockFirst) {
  PlainHero unit("甲", 30);
  unit.GainBlock(5);
  EXPECT_EQ(unit.TakeDamage(3), 0);  // 全被护盾挡住
  EXPECT_EQ(unit.block(), 2);
  EXPECT_EQ(unit.TakeDamage(7), 5);  // 2 点被挡，5 点扣生命
  EXPECT_EQ(unit.block(), 0);
  EXPECT_EQ(unit.hp(), 25);
}

TEST(Combatant_LoseHpBypassesBlock) {
  PlainHero unit("甲", 30);
  unit.GainBlock(10);
  EXPECT_EQ(unit.LoseHp(4), 4);
  EXPECT_EQ(unit.block(), 10);
  EXPECT_EQ(unit.hp(), 26);
}

TEST(Combatant_HpNeverBelowZero) {
  PlainHero unit("甲", 10);
  EXPECT_EQ(unit.TakeDamage(999), 10);
  EXPECT_EQ(unit.hp(), 0);
  EXPECT_FALSE(unit.IsAlive());
  EXPECT_EQ(unit.Heal(5), 0);  // 死亡单位不能回复
}

TEST(Combatant_HealCappedAtMax) {
  PlainHero unit("甲", 30);
  unit.LoseHp(10);
  EXPECT_EQ(unit.Heal(4), 4);
  EXPECT_EQ(unit.Heal(100), 6);
  EXPECT_EQ(unit.hp(), 30);
}

TEST(Combatant_BlockClearedAtTurnStart) {
  PlainHero unit;
  unit.GainBlock(9);
  EXPECT_EQ(unit.ClearBlockAtTurnStart(), 0);
  EXPECT_EQ(unit.block(), 0);
}

TEST(Combatant_SubclassRetainsHalfBlockRoundedDown) {
  HalfBlockHero unit;
  unit.GainBlock(9);
  EXPECT_EQ(unit.ClearBlockAtTurnStart(), 4);
  EXPECT_EQ(unit.ClearBlockAtTurnStart(), 2);
}

TEST(Combatant_RetainStatusKeepsAllBlockOnce) {
  PlainHero unit;
  unit.GainBlock(9);
  unit.AddStatus(StatusType::kRetainBlock, 1);
  EXPECT_EQ(unit.ClearBlockAtTurnStart(), 9);
  EXPECT_EQ(unit.GetStatus(StatusType::kRetainBlock), 0);
  EXPECT_EQ(unit.ClearBlockAtTurnStart(), 0);  // 只生效一次
}

TEST(Combatant_StatusStacksAddAndRemove) {
  PlainHero unit;
  EXPECT_EQ(unit.GetStatus(StatusType::kPoison), 0);
  unit.AddStatus(StatusType::kPoison, 3);
  unit.AddStatus(StatusType::kPoison, 4);
  EXPECT_EQ(unit.GetStatus(StatusType::kPoison), 7);
  EXPECT_EQ(unit.RemoveStatus(StatusType::kPoison, 2), 2);
  EXPECT_EQ(unit.RemoveStatus(StatusType::kPoison, 100), 5);
  EXPECT_EQ(unit.RemoveStatus(StatusType::kPoison, 1), 0);
}

std::vector<const Card*> Cards(int count) {
  return TestCards().Resolve(
      std::vector<std::string>(static_cast<std::size_t>(count), "strike6"));
}

TEST(Deck_DrawMovesCardsToHand) {
  std::mt19937 rng(1);
  Deck deck(Cards(8));
  deck.Reset(rng);
  const DrawResult result = deck.Draw(5, rng);
  EXPECT_EQ(result.drawn, 5);
  EXPECT_EQ(deck.hand().size(), 5u);
  EXPECT_EQ(deck.draw_pile_size(), 3u);
}

TEST(Deck_ReshufflesDiscardWhenDrawPileEmpty) {
  std::mt19937 rng(1);
  Deck deck(Cards(6));
  deck.Reset(rng);
  deck.Draw(5, rng);
  deck.DiscardHand();  // 抽牌堆 1，弃牌堆 5
  const DrawResult result = deck.Draw(4, rng);
  EXPECT_EQ(result.drawn, 4);
  EXPECT_EQ(result.reshuffles, 1);
  EXPECT_EQ(deck.draw_pile_size(), 2u);
  EXPECT_EQ(deck.discard_pile_size(), 0u);
}

TEST(Deck_DrawStopsWhenBothPilesEmpty) {
  std::mt19937 rng(1);
  Deck deck(Cards(3));
  deck.Reset(rng);
  const DrawResult result = deck.Draw(5, rng);
  EXPECT_EQ(result.drawn, 3);
  EXPECT_EQ(result.reshuffles, 0);
  EXPECT_EQ(deck.Draw(2, rng).drawn, 0);  // 再抽也不会出错
}

TEST(Deck_HandLimitSendsExtraCardsToDiscard) {
  std::mt19937 rng(1);
  Deck deck(Cards(14));
  deck.Reset(rng);
  const DrawResult result = deck.Draw(12, rng);
  EXPECT_EQ(result.drawn, 10);
  EXPECT_EQ(result.overflowed, 2);
  EXPECT_EQ(deck.hand().size(), Deck::kMaxHandSize);
  EXPECT_EQ(deck.discard_pile_size(), 2u);
}

TEST(Deck_TakeFromHandRejectsBadIndex) {
  std::mt19937 rng(1);
  Deck deck(Cards(3));
  deck.Reset(rng);
  deck.Draw(3, rng);
  EXPECT_THROW(deck.TakeFromHand(3), std::out_of_range);
  const Card* card = deck.TakeFromHand(0);
  EXPECT_EQ(deck.hand().size(), 2u);
  EXPECT_EQ(deck.discard_pile_size(), 0u);  // 取出后暂时不在任何牌堆
  deck.AddToDiscard(card);
  EXPECT_EQ(deck.discard_pile_size(), 1u);
}

TEST(Deck_SameSeedSameOrder) {
  const std::vector<std::string> ids = {"strike6", "block5", "poison4",
                                        "draw2",   "bash",   "heavy14",
                                        "sweep4",  "siphon"};
  std::mt19937 rng_a(42);
  std::mt19937 rng_b(42);
  Deck a(TestCards().Resolve(ids));
  Deck b(TestCards().Resolve(ids));
  a.Reset(rng_a);
  b.Reset(rng_b);
  a.Draw(8, rng_a);
  b.Draw(8, rng_b);
  EXPECT_TRUE(a.hand() == b.hand());
}

TEST(Registry_CreatesNewObjectsById) {
  Registry<PlayerCharacter> registry;
  registry.Register<PlainHero>("plain");
  registry.Register<HalfBlockHero>("guard");
  EXPECT_TRUE(registry.Contains("guard"));
  EXPECT_FALSE(registry.Contains("nobody"));
  const std::unique_ptr<PlayerCharacter> a = registry.Create("guard");
  const std::unique_ptr<PlayerCharacter> b = registry.Create("guard");
  EXPECT_EQ(a->name(), std::string("守卫"));
  EXPECT_TRUE(a.get() != b.get());  // 每次都是新对象
  EXPECT_EQ(registry.Ids().size(), 2u);
}

TEST(Registry_UnknownIdThrows) {
  Registry<PlayerCharacter> registry;
  EXPECT_THROW(registry.Create("nobody"), std::out_of_range);
}

TEST(Registry_DuplicateIdThrows) {
  Registry<PlayerCharacter> registry;
  registry.Register<PlainHero>("plain");
  EXPECT_THROW(registry.Register<PlainHero>("plain"), std::invalid_argument);
}

TEST(CardLibrary_UnknownIdThrows) {
  EXPECT_THROW(TestCards().Get("no_such_card"), std::out_of_range);
  EXPECT_THROW(TestCards().Resolve({"strike6", "no_such_card"}),
               std::out_of_range);
}

TEST(Card_DescriptionJoinsEffects) {
  EXPECT_EQ(TestCards().Get("venom_strike").Description(),
            std::string("造成 3 点伤害，施加 3 层中毒"));
  EXPECT_EQ(TestCards().Get("double3").Description(),
            std::string("造成 3 点伤害 2 次"));
}

}  // namespace
