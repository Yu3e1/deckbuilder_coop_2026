// 一次性道具「墨丸」的测试：用掉就没有、不花能量、不算出牌、不触发
// 遗物，以及各种被拒绝的情况。规则以 docs/design.md 1.7 为准。
#include <set>
#include <string>
#include <vector>

#include "core/content/game_content.h"
#include "core/item/item_definitions.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

const GameContent& Content() { return GameContent::Instance(); }

// 带着几颗墨丸的测试角色。
std::unique_ptr<PlayerCharacter> Carrier(const Ids& deck, const Ids& items,
                                         int max_hp = 50) {
  std::unique_ptr<PlayerCharacter> hero = Hero(deck, "试药人", max_hp);
  hero->SetItems(Content().items().Resolve(items));
  return hero;
}

RejectReason Use(Battle& battle, int item_index, int target = kNoTarget,
                 PlayerIndex player = 0) {
  return battle.Execute(Command::UseItem(player, item_index, target)).reason;
}

int CountEvents(const Battle& battle, EventType type) {
  int count = 0;
  for (const BattleEvent& event : battle.log().events()) {
    count += event.type == type ? 1 : 0;
  }
  return count;
}

TEST(Items_NineKindsAllDefinedWithText) {
  EXPECT_EQ(Content().item_ids().size(), 9u);
  std::set<std::string> names;
  for (const std::string& id : Content().item_ids()) {
    const Card& item = Content().items().Get(id);
    EXPECT_EQ(item.cost(), 0);
    EXPECT_FALSE(item.name().empty());
    EXPECT_FALSE(item.Description().empty());
    EXPECT_FALSE(item.CanUpgrade());
    // 墨丸不在牌库里：抽不到，也不会当成奖励牌。
    EXPECT_FALSE(Content().cards().Contains(id));
    names.insert(item.name());
  }
  EXPECT_EQ(names.size(), 9u);
}

TEST(Items_ShowUpInTheSnapshot) {
  auto battle = SoloBattle(Carrier({"strike6"}, {"pill_cinnabar", "pill_ink"}),
                           Dummy(40));
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].items.size(), 2u);
  EXPECT_EQ(s.players[0].items[0].id, std::string("pill_cinnabar"));
  EXPECT_EQ(s.players[0].items[0].name, std::string("朱砂丸"));
  EXPECT_TRUE(s.players[0].items[0].target_type == TargetType::kSingleEnemy);
  EXPECT_TRUE(s.players[0].items[1].target_type == TargetType::kSelf);
}

TEST(Items_UsingOneCostsNoEnergyAndIsGoneAfterwards) {
  auto battle = SoloBattle(Carrier({"strike6"}, {"pill_cinnabar", "pill_ink"}),
                           Dummy(40));
  EXPECT_TRUE(Use(*battle, 0, 0) == RejectReason::kNone);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 25);  // 朱砂丸：15 点伤害
  EXPECT_EQ(s.players[0].energy, PlayerCharacter::kEnergyPerTurn);
  EXPECT_EQ(s.players[0].items.size(), 1u);
  EXPECT_EQ(s.players[0].items[0].id, std::string("pill_ink"));
  EXPECT_EQ(s.players[0].hand.size(), 1u);  // 手牌没动
  EXPECT_EQ(CountEvents(*battle, EventType::kItemUsed), 1);

  // 剩下的那颗现在排在第 0 个。
  EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 12);  // 凝墨丸
  EXPECT_TRUE(s.players[0].items.empty());
  EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNoSuchItem);
}

TEST(Items_RejectedUseChangesNothing) {
  auto battle = SoloBattle(Carrier({"strike6"}, {"pill_cinnabar"}), Dummy(40));
  // 下标越界、没给目标、目标不存在。
  EXPECT_TRUE(Use(*battle, 1, 0) == RejectReason::kNoSuchItem);
  EXPECT_TRUE(Use(*battle, -1, 0) == RejectReason::kNoSuchItem);
  EXPECT_TRUE(Use(*battle, 0) == RejectReason::kInvalidTarget);
  EXPECT_TRUE(Use(*battle, 0, 3) == RejectReason::kInvalidTarget);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].items.size(), 1u);
  EXPECT_EQ(s.enemies[0].hp, 40);
  EXPECT_EQ(CountEvents(*battle, EventType::kItemUsed), 0);

  // 结束回合之后（木桩不动，马上又轮到自己）还能用；战斗结束后不能。
  battle->Execute(Command::EndTurn(0));
  EXPECT_TRUE(Use(*battle, 0, 0) == RejectReason::kNone);
}

TEST(Items_CannotBeUsedAfterTheBattleIsOver) {
  auto battle = SoloBattle(Carrier({"strike6"}, {"pill_cinnabar", "pill_ink"}),
                           Dummy(10));
  EXPECT_TRUE(Use(*battle, 0, 0) == RejectReason::kNone);  // 15 点打死 10 血
  EXPECT_TRUE(battle->phase() == BattlePhase::kVictory);
  EXPECT_TRUE(Use(*battle, 0) == RejectReason::kBattleOver);
  // 没用掉的那颗还在，冒险里会带到下一场。
  EXPECT_EQ(battle->Snapshot().players[0].items.size(), 1u);
}

TEST(Items_DoNotCountAsCardsOrTriggerRelics) {
  std::vector<std::string> record;
  std::unique_ptr<PlayerCharacter> hero =
      Carrier({"strike6"}, {"pill_clear", "pill_vigor"});
  hero->AddRelic(std::unique_ptr<Relic>(new RecordingRelic("记录", &record)));
  auto battle = SoloBattle(std::move(hero), Dummy(40));
  record.clear();
  EXPECT_TRUE(Use(*battle, 1) == RejectReason::kNone);  // 提神丸
  EXPECT_EQ(battle->Snapshot().players[0].energy,
            PlayerCharacter::kEnergyPerTurn + 2);
  EXPECT_TRUE(record.empty());  // 「出牌」类遗物没有被触发
  EXPECT_EQ(CountEvents(*battle, EventType::kCardPlayed), 0);
}

TEST(Items_EveryKindDoesWhatItSays) {
  // 清心丸：抽 3 张。
  {
    auto battle =
        SoloBattle(Carrier({"strike6", "strike6", "strike6", "strike6",
                            "strike6", "block5", "block5", "block5"},
                           {"pill_clear"}),
                   Dummy(40));
    EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNone);
    EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 8u);
  }
  // 续命丸：回复 12 点，不超过上限。
  {
    std::unique_ptr<PlayerCharacter> hero =
        Carrier({"strike6"}, {"pill_life", "pill_life"}, 50);
    hero->set_hp(30);
    auto battle = SoloBattle(std::move(hero), Dummy(40));
    EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNone);
    EXPECT_EQ(battle->Snapshot().players[0].hp, 42);
    EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNone);
    EXPECT_EQ(battle->Snapshot().players[0].hp, 50);
  }
  // 蚀骨丸、晕墨丸作用于所有敌人；裂纸丸只作用于指定的那个。
  {
    std::vector<std::unique_ptr<PlayerCharacter>> players;
    players.push_back(
        Carrier({"strike6"}, {"pill_blight", "pill_daze", "pill_crack"}));
    std::vector<std::unique_ptr<Enemy>> enemies;
    enemies.push_back(Dummy(40, IdleIntent(), "甲"));
    enemies.push_back(Dummy(40, IdleIntent(), "乙"));
    Battle battle(std::move(players), std::move(enemies), 3);
    battle.Start();
    EXPECT_TRUE(Use(battle, 0) == RejectReason::kNone);
    EXPECT_TRUE(Use(battle, 0) == RejectReason::kNone);
    EXPECT_TRUE(Use(battle, 0, 1) == RejectReason::kNone);
    const BattleSnapshot s = battle.Snapshot();
    EXPECT_EQ(s.enemies[0].poison, 4);
    EXPECT_EQ(s.enemies[1].poison, 4);
    EXPECT_EQ(s.enemies[0].daze, 2);
    EXPECT_EQ(s.enemies[1].daze, 2);
    EXPECT_EQ(s.enemies[0].fracture, 0);
    EXPECT_EQ(s.enemies[1].fracture, 3);
  }
}

TEST(Items_StrokePillWritesTheNextStroke) {
  PlayerSetup setup;
  setup.character_id = "inkguard";
  setup.item_ids = {"pill_stroke"};
  auto battle = Content().CreateBattle({setup}, {"paper_wraith"}, 5);
  battle->Start();
  EXPECT_TRUE(battle->Snapshot().copybook.active);
  EXPECT_EQ(battle->Snapshot().copybook.progress, 0);
  EXPECT_TRUE(Use(*battle, 0) == RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().copybook.progress, 1);
}

TEST(Items_SetupCarriesAtMostThree) {
  PlayerSetup setup;
  setup.character_id = "inkguard";
  setup.item_ids = {"pill_ink", "pill_ink", "pill_life", "pill_clear"};
  auto battle = Content().CreateBattle({setup}, {"paper_wraith"}, 5);
  EXPECT_EQ(battle->Snapshot().players[0].items.size(), kMaxItems);

  setup.item_ids = {"no_such_pill"};
  EXPECT_THROW(Content().CreateBattle({setup}, {"paper_wraith"}, 5),
               std::out_of_range);
}

TEST(Items_EachCoopPlayerUsesOnlyTheirOwn) {
  auto battle = Content().CreateEncounterBattle({"inkguard", "blightscribe"},
                                                "floor1", 7, {"房主", "客机"});
  battle->Start();
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].items.size(), Content().PracticeItemIds().size());
  EXPECT_EQ(s.players[1].items.size(), Content().PracticeItemIds().size());
  const int enemy_hp = s.enemies[0].hp;
  // 客机用自己的朱砂丸：房主的一颗都不少。
  EXPECT_TRUE(Use(*battle, 0, 0, 1) == RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, enemy_hp - 15);
  EXPECT_EQ(s.players[0].items.size(), 2u);
  EXPECT_EQ(s.players[1].items.size(), 1u);
  // 结束了回合的人不能再用。
  battle->Execute(Command::EndTurn(1));
  EXPECT_TRUE(Use(*battle, 0, kNoTarget, 1) == RejectReason::kNotYourTurn);
}

TEST(Tuning_ScalesEnemyHpAndGivesStrength) {
  PlayerSetup setup;
  setup.character_id = "inkguard";
  const int base = Content()
                       .CreateBattle({setup}, {"paper_wraith"}, 5)
                       ->Snapshot()
                       .enemies[0]
                       .max_hp;
  BattleTuning tuning;
  tuning.enemy_hp_percent = 115;
  tuning.enemy_strength = 2;
  auto battle = Content().CreateBattle({setup}, {"paper_wraith"}, 5, tuning);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, base * 115 / 100);
  EXPECT_EQ(s.enemies[0].hp, base * 115 / 100);
  EXPECT_EQ(s.enemies[0].strength, 2);

  // 双人联机的放大和难度的放大相乘。
  auto coop =
      Content().CreateBattle({setup, setup}, {"paper_wraith"}, 5, tuning);
  EXPECT_EQ(coop->Snapshot().enemies[0].max_hp,
            base * (GameContent::kCoopEnemyHpPercent * 115 / 100) / 100);
}

}  // namespace
