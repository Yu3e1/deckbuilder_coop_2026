// 扩充内容的测试：晕墨和纸裂、蓄力、消耗与废牌、精修、新卡牌效果、
// 新敌人（塞废牌、召唤、倒下时强化同伴）、新遗物。
// 数值以 docs/design.md 第 1、3 节为准。
#include <algorithm>
#include <set>
#include <string>

#include "core/card/card_definitions.h"
#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "core/relic/relics.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

const GameContent& Content() { return GameContent::Instance(); }

// 只在这个文件里用的几张测试牌：单独施加一种状态，方便观察。
const CardLibrary& StatusCards() {
  static const CardLibrary* library = [] {
    auto* cards = new CardLibrary();
    cards->Add(MakeCard(
        "daze1", 0, TargetType::kSingleEnemy,
        std::unique_ptr<Effect>(new ApplyStatusEffect(StatusType::kDaze, 1))));
    cards->Add(MakeCard("fracture2", 0, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new ApplyStatusEffect(
                            StatusType::kFracture, 2))));
    cards->Add(MakeCard("hit60", 0, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(60))));
    cards->Add(MakeCard("hit6", 0, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(6))));
    cards->Add(MakeCard("wait", 0, TargetType::kNone,
                        std::unique_ptr<Effect>(new DrawEffect(0))));
    return cards;
  }();
  return *library;
}

// 按 id 找牌：先找上面的测试牌，再找正式牌库。
const Card* FindCard(const std::string& id) {
  if (StatusCards().Contains(id)) {
    return &StatusCards().Get(id);
  }
  return &Content().cards().Get(id);
}

std::unique_ptr<PlayerCharacter> Tester(const Ids& deck, int max_hp = 500,
                                        const Ids& relics = {},
                                        const std::string& name = "试探者") {
  std::unique_ptr<PlayerCharacter> hero(new PlainHero(name, max_hp));
  std::vector<const Card*> cards;
  for (const std::string& id : deck) {
    cards.push_back(FindCard(id));
  }
  hero->SetDeck(cards);
  for (const std::string& relic_id : relics) {
    hero->AddRelic(Content().CreateRelic(relic_id));
  }
  return hero;
}

template <typename... Enemies>
std::vector<std::unique_ptr<Enemy>> Foes(Enemies... enemies) {
  std::vector<std::unique_ptr<Enemy>> list;
  const int expand[] = {0, (list.push_back(std::move(enemies)), 0)...};
  static_cast<void>(expand);
  return list;
}

std::unique_ptr<Enemy> Real(const std::string& enemy_id) {
  return Content().CreateEnemy(enemy_id);
}

// 一名测试角色对战若干敌人，接上了内容表（敌人可以塞牌和召唤），已经 Start。
// 牌组不超过 5 张时第一回合全部在手里，测试不依赖洗牌结果。
std::unique_ptr<Battle> Arena(std::unique_ptr<PlayerCharacter> hero,
                              std::vector<std::unique_ptr<Enemy>> enemies) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), 9));
  battle->SetContent(&Content());
  battle->Start();
  return battle;
}

std::unique_ptr<Battle> Arena(const Ids& deck, const std::string& enemy_id,
                              const Ids& relics = {}) {
  return Arena(Tester(deck, 500, relics), Foes(Real(enemy_id)));
}

const Intent& IntentOf(const BattleSnapshot& snapshot, std::size_t enemy = 0) {
  return snapshot.enemies[enemy].intent;
}

Intent DebuffIntent(int damage, StatusType status, int stacks) {
  Intent intent = AttackIntent(damage);
  intent.type = IntentType::kDebuff;
  intent.debuff = status;
  intent.debuff_stacks = stacks;
  return intent;
}

// ---- 晕墨和纸裂 ----

TEST(Status_ModifierRoundsDownAndAppliesDazeFirst) {
  EXPECT_EQ(ModifyAttackDamage(10, false, false), 10);
  EXPECT_EQ(ModifyAttackDamage(10, true, false), 7);   // 7.5 向下取整
  EXPECT_EQ(ModifyAttackDamage(10, false, true), 15);
  EXPECT_EQ(ModifyAttackDamage(10, true, true), 10);   // 先 7，再 10.5 取 10
  EXPECT_EQ(ModifyAttackDamage(5, true, false), 3);
  EXPECT_EQ(ModifyAttackDamage(1, true, false), 0);
  EXPECT_EQ(ModifyAttackDamage(7, false, true), 10);
  EXPECT_EQ(ModifyAttackDamage(0, true, true), 0);
  EXPECT_EQ(ModifyAttackDamage(-3, false, true), 0);
  EXPECT_EQ(std::string(ToName(StatusType::kDaze)), std::string("晕墨"));
  EXPECT_EQ(std::string(ToName(StatusType::kFracture)), std::string("纸裂"));
}

TEST(Daze_WeakensTheEnemysNextAttackThenWearsOff) {
  auto battle = Arena(Tester({"daze1"}, 50),
                      Foes(Dummy(40, AttackIntent(10))));
  EXPECT_EQ(IntentOf(battle->Snapshot()).damage, 10);
  Play(*battle, "daze1", 0);
  // 预告的伤害立刻变成打了折的数值。
  EXPECT_EQ(battle->Snapshot().enemies[0].daze, 1);
  EXPECT_EQ(IntentOf(battle->Snapshot()).damage, 7);

  EndTurn(*battle);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 43);     // 实际受到的和预告的一样
  EXPECT_EQ(s.enemies[0].daze, 0);    // 行动之后减 1 层
  EXPECT_EQ(IntentOf(s).damage, 10);  // 下一次恢复正常
  EXPECT_EQ(CountEvents(*battle, EventType::kStatusReduced), 1);
}

TEST(Fracture_RaisesDamageTakenAndTicksDownAtOwnTurnStart) {
  auto battle = Arena(Tester({"fracture2", "hit6"}, 50), Foes(Dummy(100)));
  Play(*battle, "fracture2", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].fracture, 2);
  Play(*battle, "hit6", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 91);  // 6 × 1.5 = 9

  EndTurn(*battle);  // 敌人的回合开始：2 → 1
  EXPECT_EQ(battle->Snapshot().enemies[0].fracture, 1);
  Play(*battle, "hit6", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 82);

  EndTurn(*battle);  // 1 → 0
  EXPECT_EQ(battle->Snapshot().enemies[0].fracture, 0);
  Play(*battle, "hit6", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 76);
}

TEST(Fracture_OnPlayerIsShownInTheEnemysPreview) {
  // 敌人每回合：攻击 4 并施加 2 层纸裂。
  auto battle = Arena(
      Tester({"wait"}, 50),
      Foes(Dummy(40, DebuffIntent(4, StatusType::kFracture, 2))));
  EXPECT_EQ(IntentOf(battle->Snapshot()).damage, 4);
  EndTurn(*battle);
  BattleSnapshot s = battle->Snapshot();
  // 状态在伤害之后施加：这一下还是 4。玩家回合开始时 2 → 1。
  EXPECT_EQ(s.players[0].hp, 46);
  EXPECT_EQ(s.players[0].fracture, 1);
  // 下一下会吃到纸裂，预告里已经算进去：4 × 1.5 = 6。
  EXPECT_EQ(IntentOf(s).damage, 6);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 40);
  // 1 层被打之后又加 2 层，回合开始再减 1：剩 2。
  EXPECT_EQ(s.players[0].fracture, 2);
}

TEST(Daze_OnPlayerWeakensCardsAndWearsOffAtEndOfTurn) {
  auto battle = Arena(Tester({"hit6"}, 50),
                      Foes(Dummy(100, DebuffIntent(0, StatusType::kDaze, 1))));
  Play(*battle, "hit6", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 94);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].daze, 1);
  Play(*battle, "hit6", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 90);  // 6 × 0.75 = 4.5 取 4
  // 自己的回合结束时减 1 层，随后敌人又加 1 层。
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].daze, 1);
}

// ---- 蓄力、消耗、废牌 ----

TEST(Strength_AddsToEveryHitOfThePlayersAttacks) {
  auto battle =
      Arena(Tester({"hidden_edge", "twin_needle", "sweep"}), Foes(Dummy(100)));
  Play(*battle, "hidden_edge");
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].strength, 2);
  // 藏锋不带「消耗」：打出后进弃牌堆，洗回来还能再用。
  EXPECT_EQ(s.players[0].discard_pile_size, 1);
  EXPECT_EQ(s.players[0].exhaust_pile_size, 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardExhausted), 0);

  Play(*battle, "twin_needle", 0);  // (3 + 2) × 2
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 90);
  Play(*battle, "sweep");  // 4 + 2
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 84);
}

TEST(Snapshot_ListsTheCardsInEachPile) {
  auto battle = Arena(Tester({"final_touch", "wait", "hidden_edge", "sweep",
                              "twin_needle", "sweep", "wait"}),
                      Foes(Dummy(200)));
  BattleSnapshot s = battle->Snapshot();
  // 七张牌抽了五张，抽牌堆剩两张；只给 id，并且排过序，看不出抽牌顺序。
  EXPECT_EQ(s.players[0].draw_pile_ids.size(), 2u);
  EXPECT_EQ(s.players[0].draw_pile_ids.size(),
            static_cast<std::size_t>(s.players[0].draw_pile_size));
  EXPECT_TRUE(s.players[0].draw_pile_ids[0] <= s.players[0].draw_pile_ids[1]);
  EXPECT_TRUE(s.players[0].discard_pile_ids.empty());
  EXPECT_TRUE(s.players[0].exhaust_pile_ids.empty());

  // 手牌、抽牌堆合起来正好是整副牌。
  std::vector<std::string> all = s.players[0].draw_pile_ids;
  for (const CardSnapshot& card : s.players[0].hand) {
    all.push_back(card.id);
  }
  std::sort(all.begin(), all.end());
  const std::vector<std::string> expected = {
      "final_touch", "hidden_edge", "sweep", "sweep",
      "twin_needle", "wait",        "wait"};
  EXPECT_TRUE(all == expected);

  // 打出的牌进弃牌堆，带「消耗」的进消耗堆，都按进去的先后排。
  bool played_wait = false;
  for (const CardSnapshot& card : s.players[0].hand) {
    played_wait = played_wait || card.id == "wait";
  }
  if (played_wait) {
    Play(*battle, "wait");
    s = battle->Snapshot();
    EXPECT_EQ(s.players[0].discard_pile_ids.size(), 1u);
    EXPECT_EQ(s.players[0].discard_pile_ids[0], std::string("wait"));
  }
}

TEST(Exhaust_CardDoesNotComeBackThisBattle) {
  auto battle = Arena(Tester({"final_touch", "wait"}), Foes(Dummy(200)));
  Play(*battle, "final_touch", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 181);
  EXPECT_EQ(battle->Snapshot().players[0].exhaust_pile_size, 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardExhausted), 1);
  for (int turn = 0; turn < 4; ++turn) {
    EndTurn(*battle);
    EXPECT_EQ(HandIndex(*battle, "final_touch"), -1);
    EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 1u);
  }
}

TEST(Junk_BlotPageCannotBePlayed) {
  auto battle = Arena(Tester({kBlotPageId, "hit6"}), Foes(Dummy(50)));
  const BattleSnapshot before = battle->Snapshot();
  const int index = HandIndex(*battle, kBlotPageId);
  EXPECT_TRUE(index >= 0);
  EXPECT_FALSE(before.players[0].hand[static_cast<std::size_t>(index)].playable);
  EXPECT_TRUE(Play(*battle, kBlotPageId) == RejectReason::kUnplayable);
  // 被拒绝：手牌和能量都没有变。
  const BattleSnapshot after = battle->Snapshot();
  EXPECT_EQ(after.players[0].hand.size(), 2u);
  EXPECT_EQ(after.players[0].energy, 3);
  EXPECT_EQ(std::string(ToMessage(RejectReason::kUnplayable)),
            std::string("这张牌不能打出"));
  const Card& blot = Content().cards().Get(kBlotPageId);
  EXPECT_EQ(blot.Description(), std::string("不能打出"));
  EXPECT_TRUE(blot.type() == CardType::kStatus);
  EXPECT_FALSE(blot.CanUpgrade());
}

TEST(Junk_InkStainHurtsIfKeptAndIsGoneOncePlayed) {
  auto battle = Arena(Tester({kInkStainId, "paper_press"}, 50), Foes(Dummy(50)));
  Play(*battle, "paper_press");
  EndTurn(*battle);
  // 留在手里：失去 2 点生命，护盾挡不住。
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 48);
  EXPECT_EQ(CountEvents(*battle, EventType::kHpLost), 1);

  // 花 1 点能量打掉它：被消耗，之后不再出现。
  EXPECT_TRUE(Play(*battle, kInkStainId) == RejectReason::kNone);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].energy, 2);
  EXPECT_EQ(s.players[0].exhaust_pile_size, 1);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 48);
  EXPECT_EQ(HandIndex(*battle, kInkStainId), -1);
}

// ---- 牌库：49 种牌和精修 ----

TEST(Cards_SeventyFourKindsAndEveryRealCardHasAnUpgrade) {
  std::set<std::string> ids;
  for (const std::string& character_id : Content().character_ids()) {
    const auto character = Content().CreateCharacter(character_id);
    for (const std::string& id : character->StarterDeckIds()) {
      EXPECT_TRUE(Content().cards().Get(id).rarity() == CardRarity::kStarter);
      ids.insert(id);
    }
    int common = 0;
    int rare = 0;
    for (const std::string& id : character->RewardPoolIds()) {
      const CardRarity rarity = Content().cards().Get(id).rarity();
      common += rarity == CardRarity::kCommon ? 1 : 0;
      rare += rarity == CardRarity::kRare ? 1 : 0;
      ids.insert(id);
    }
    EXPECT_EQ(common, 11);
    EXPECT_EQ(rare, 6);
  }
  const Ids neutral = NeutralRewardCardIds();
  EXPECT_EQ(neutral.size(), 11u);
  ids.insert(neutral.begin(), neutral.end());
  EXPECT_EQ(ids.size(), 72u);

  for (const std::string& id : ids) {
    const Card& base = Content().cards().Get(id);
    EXPECT_FALSE(base.IsUpgraded());
    EXPECT_TRUE(base.CanUpgrade());
    EXPECT_EQ(base.upgrade_id(), id + "+");
    const Card& upgraded = Content().cards().Get(base.upgrade_id());
    EXPECT_TRUE(upgraded.IsUpgraded());
    EXPECT_FALSE(upgraded.CanUpgrade());
    EXPECT_EQ(upgraded.name(), base.name() + "+");
    EXPECT_TRUE(upgraded.type() == base.type());
    EXPECT_TRUE(upgraded.target_type() == base.target_type());
    EXPECT_TRUE(upgraded.rarity() == base.rarity());
    EXPECT_TRUE(upgraded.traits().exhaust == base.traits().exhaust);
    EXPECT_TRUE(upgraded.cost() <= base.cost());
    // 精修一定有好处：要么费用更低，要么效果不一样。
    EXPECT_TRUE(upgraded.cost() < base.cost() ||
                upgraded.Description() != base.Description());
  }

  // 另外两种是废牌。
  ids.insert(kBlotPageId);
  ids.insert(kInkStainId);
  EXPECT_EQ(ids.size(), 74u);
  EXPECT_TRUE(Content().cards().Get(kInkStainId).rarity() ==
              CardRarity::kSpecial);
}

TEST(Cards_NewDescriptionsMatchDesignDocument) {
  const CardLibrary& cards = Content().cards();
  EXPECT_EQ(cards.Get("pause_stroke").Description(),
            std::string("造成 5 点伤害，施加 2 层纸裂"));
  EXPECT_EQ(cards.Get("ink_screen").Description(),
            std::string("获得 4 点护盾，对所有敌人施加 1 层晕墨"));
  EXPECT_EQ(cards.Get("hidden_edge").Description(),
            std::string("获得 2 层蓄力"));
  EXPECT_EQ(cards.Get("amass").Description(), std::string("自身护盾翻倍"));
  EXPECT_EQ(cards.Get("amass").cost(), 2);
  EXPECT_EQ(cards.Get("amass+").cost(), 1);
  EXPECT_EQ(cards.Get("bone_rot").Description(),
            std::string("造成 6 点伤害，目标有中毒时改为 10 点"));
  EXPECT_EQ(cards.Get("flying_white").Description(),
            std::string("对随机敌人造成 3 点伤害 3 次"));
  EXPECT_EQ(cards.Get("linked_stroke").Description(),
            std::string("造成 4 点伤害，本回合每打出过一张牌多 2 点"));
  EXPECT_EQ(cards.Get("burn_boats").Description(),
            std::string("失去 2 点生命，获得 1 点能量，消耗"));
  EXPECT_EQ(cards.Get("burn_boats+").Description(),
            std::string("失去 2 点生命，获得 2 点能量，消耗"));
  EXPECT_EQ(cards.Get("pass_ink").Description(),
            std::string("队友获得 1 点能量，队友抽 1 张牌"));
  // 递墨精修后效果不变，费用降到 0。
  EXPECT_EQ(cards.Get("pass_ink+").Description(),
            cards.Get("pass_ink").Description());
  EXPECT_EQ(cards.Get("pass_ink").cost(), 1);
  EXPECT_EQ(cards.Get("pass_ink+").cost(), 0);
  EXPECT_EQ(cards.Get("unroll").Description(), std::string("抽 1 张牌"));
  EXPECT_EQ(cards.Get("unroll+").Description(),
            std::string("抽 1 张牌，获得 3 点护盾"));
  EXPECT_EQ(cards.Get("whet").Description(),
            std::string("自己和队友各获得 2 层蓄力，消耗"));
  EXPECT_EQ(cards.Get("deep_rot").cost(), 1);
  EXPECT_EQ(cards.Get("ink_stain").Description(),
            std::string("回合结束时还在手牌里：失去 2 点生命，消耗"));
  EXPECT_EQ(cards.Get("brushstroke+").Description(),
            std::string("造成 7 点伤害"));
  EXPECT_EQ(cards.Get("guard_strike+").cost(), 0);
  EXPECT_TRUE(cards.Get("ink_hold").rarity() == CardRarity::kRare);
  EXPECT_TRUE(cards.Get("catalyze").rarity() == CardRarity::kRare);
  EXPECT_EQ(std::string(ToName(CardRarity::kRare)), std::string("稀有"));
}

// ---- 新的卡牌效果 ----

TEST(Card_GatherForceAndBlankSpacePayOffNextTurn) {
  auto battle =
      Arena(Tester({"gather_force", "blank_space", "wait", "wait", "wait",
                    "wait", "wait", "wait"}),
            Foes(Dummy(50)));
  // 8 张牌的牌组，第一回合只抽到 5 张，所以按名字找，找不到就先过一回合。
  while (HandIndex(*battle, "gather_force") < 0 ||
         HandIndex(*battle, "blank_space") < 0) {
    EndTurn(*battle);
  }
  Play(*battle, "gather_force");
  Play(*battle, "blank_space");
  EXPECT_EQ(battle->Snapshot().players[0].block, 10);
  EndTurn(*battle);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].energy, 4);        // 3 + 1
  EXPECT_EQ(s.players[0].hand.size(), 7u);  // 5 + 2
  // 只生效一次。
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].energy, 3);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 5u);
}

TEST(Card_AmassDoublesBlock) {
  auto battle = Arena(Tester({"paper_press", "amass"}), Foes(Dummy(50)));
  Play(*battle, "paper_press");
  Play(*battle, "amass");
  EXPECT_EQ(battle->Snapshot().players[0].block, 10);
}

TEST(Card_BoneRotHitsHarderWhenTargetIsPoisoned) {
  auto battle =
      Arena(Tester({"bone_rot", "bone_rot", "corrode"}), Foes(Dummy(100)));
  Play(*battle, "bone_rot", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 94);
  Play(*battle, "corrode", 0);
  Play(*battle, "bone_rot", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 84);
}

TEST(Card_SeepCopiesPoisonToOtherEnemies) {
  auto battle = Arena(Tester({"corrode", "seep"}),
                      Foes(Dummy(50, IdleIntent(), "甲"),
                           Dummy(50, IdleIntent(), "乙"),
                           Dummy(50, IdleIntent(), "丙")));
  Play(*battle, "corrode", 1);
  Play(*battle, "seep", 1);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].poison, 3);
  EXPECT_EQ(s.enemies[1].poison, 3);  // 目标自己的层数不变
  EXPECT_EQ(s.enemies[2].poison, 3);
}

TEST(Card_FlareUpTriggersPoisonWithoutReducingIt) {
  auto battle = Arena(Tester({"corrode", "flare_up"}), Foes(Dummy(50)));
  Play(*battle, "corrode", 0);
  Play(*battle, "flare_up", 0);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 47);
  EXPECT_EQ(s.enemies[0].poison, 3);
  // 敌人回合开始照常再结算一次并减 1 层。
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 44);
  EXPECT_EQ(s.enemies[0].poison, 2);
}

TEST(Card_BackflowTurnsPoisonIntoHealing) {
  std::unique_ptr<PlayerCharacter> hero = Tester({"corrode", "backflow"}, 50);
  hero->set_hp(20);
  auto battle = Arena(std::move(hero), Foes(Dummy(50)));
  Play(*battle, "corrode", 0);
  Play(*battle, "backflow", 0);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 23);  // 消耗 3 层，每层回复 1 点
  EXPECT_EQ(s.enemies[0].poison, 0);
  EXPECT_EQ(s.players[0].exhaust_pile_size, 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kHealed), 1);
}

TEST(Card_BurnBoatsTradesHpForEnergy) {
  auto battle = Arena(Tester({"burn_boats", "paper_press"}, 50), Foes(Dummy(50)));
  Play(*battle, "paper_press");
  Play(*battle, "burn_boats");
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 48);  // 绕过护盾
  EXPECT_EQ(s.players[0].block, 5);
  EXPECT_EQ(s.players[0].energy, 3);  // 3 - 1 + 1
}

TEST(Card_BurnBoatsCanKillItsOwner) {
  std::unique_ptr<PlayerCharacter> hero = Tester({"burn_boats"}, 50);
  hero->set_hp(2);
  auto battle = Arena(std::move(hero), Foes(Dummy(50)));
  Play(*battle, "burn_boats");
  EXPECT_TRUE(battle->phase() == BattlePhase::kDefeat);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 0);
}

TEST(Card_CleanHandsRemovesHarmfulStatuses) {
  std::unique_ptr<PlayerCharacter> hero = Tester({"clean_hands"}, 50);
  hero->AddStatus(StatusType::kPoison, 3);
  hero->AddStatus(StatusType::kDaze, 2);
  hero->AddStatus(StatusType::kFracture, 2);
  hero->AddStatus(StatusType::kStrength, 1);
  auto battle = Arena(std::move(hero), Foes(Dummy(50)));
  // 开场的回合开始已经结算过一次：中毒 3 → 2（掉 3 血），纸裂 2 → 1。
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 47);
  EXPECT_EQ(s.players[0].poison, 2);
  EXPECT_EQ(s.players[0].fracture, 1);
  Play(*battle, "clean_hands");
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].poison, 0);
  EXPECT_EQ(s.players[0].daze, 0);
  EXPECT_EQ(s.players[0].fracture, 0);
  EXPECT_EQ(s.players[0].strength, 1);  // 好的状态不动
  EXPECT_EQ(s.players[0].block, 4);
}

TEST(Card_LinkedStrokeGrowsWithCardsPlayedThisTurn) {
  auto battle = Arena(Tester({"linked_stroke", "linked_stroke", "wait", "wait"}),
                      Foes(Dummy(100)));
  Play(*battle, "linked_stroke", 0);  // 本回合第一张：4
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 96);
  Play(*battle, "wait");
  Play(*battle, "wait");
  Play(*battle, "linked_stroke", 0);  // 前面出过 3 张：4 + 6
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 86);
}

TEST(Card_FlyingWhiteSpreadsHitsAndStopsWhenAllDead) {
  auto battle = Arena(Tester({"flying_white"}),
                      Foes(Dummy(50, IdleIntent(), "甲"),
                           Dummy(50, IdleIntent(), "乙")));
  Play(*battle, "flying_white");
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp + s.enemies[1].hp, 91);  // 一共 3 × 3

  auto finish = Arena(Tester({"flying_white"}), Foes(Dummy(5)));
  Play(*finish, "flying_white");
  EXPECT_TRUE(finish->phase() == BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*finish, EventType::kDamage), 2);  // 第三下没有目标
}

TEST(Card_AllyCardsFallBackToSelfWhenSolo) {
  auto battle = Arena(Tester({"pass_ink", "one_heart", "whet", "wait", "wait",
                              "wait"}),
                      Foes(Dummy(50)));
  while (HandIndex(*battle, "pass_ink") < 0 ||
         HandIndex(*battle, "one_heart") < 0 || HandIndex(*battle, "whet") < 0) {
    EndTurn(*battle);
  }
  const std::size_t hand_before = battle->Snapshot().players[0].hand.size();
  Play(*battle, "pass_ink");
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].energy, 3);                  // 花 1 得 1
  EXPECT_EQ(s.players[0].hand.size(), hand_before);   // 出 1 抽 1
  Play(*battle, "one_heart");
  EXPECT_EQ(battle->Snapshot().players[0].block, 6);  // 只算一次
  Play(*battle, "whet");
  EXPECT_EQ(battle->Snapshot().players[0].strength, 2);
}

TEST(Card_AllyCardsHelpTheTeammateInCoop) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Tester({"pass_ink", "one_heart", "whet"}, 50, {}, "甲"));
  players.push_back(Tester({"wait", "wait", "wait", "wait", "wait", "wait"}, 50,
                           {}, "乙"));
  Battle battle(std::move(players), Foes(Dummy(50)), 3);
  battle.Start();
  Play(battle, "pass_ink");
  BattleSnapshot s = battle.Snapshot();
  EXPECT_EQ(s.players[0].energy, 2);
  EXPECT_EQ(s.players[1].energy, 4);
  EXPECT_EQ(s.players[1].hand.size(), 6u);
  Play(battle, "one_heart");
  s = battle.Snapshot();
  EXPECT_EQ(s.players[0].block, 6);
  EXPECT_EQ(s.players[1].block, 6);
  Play(battle, "whet");
  s = battle.Snapshot();
  EXPECT_EQ(s.players[0].strength, 2);  // 砥砺：自己和队友都获得
  EXPECT_EQ(s.players[1].strength, 2);
}

// ---- 新敌人 ----

TEST(Bookworm_BitesTwiceThenBurrows) {
  auto battle = Arena({"wait"}, Bookworm::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 12);
  for (int round = 0; round < 2; ++round) {
    for (int bite = 0; bite < 2; ++bite) {
      s = battle->Snapshot();
      EXPECT_EQ(IntentOf(s).name, std::string("啮咬"));
      EXPECT_EQ(IntentOf(s).damage, 3);
      EXPECT_EQ(IntentOf(s).hits, 2);
      const int hp_before = s.players[0].hp;
      EndTurn(*battle);
      EXPECT_EQ(battle->Snapshot().players[0].hp, hp_before - 6);
    }
    s = battle->Snapshot();
    EXPECT_EQ(IntentOf(s).name, std::string("钻纸"));
    EXPECT_TRUE(IntentOf(s).type == IntentType::kDefend);
    EndTurn(*battle);
    EXPECT_EQ(battle->Snapshot().enemies[0].block, 4);
  }
}

TEST(SealStrip_StuffsBlotPagesIntoTheDiscardPile) {
  auto battle = Arena({"wait", "wait"}, SealStrip::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("封缄"));
  EXPECT_TRUE(IntentOf(s).type == IntentType::kSpecial);
  EXPECT_EQ(IntentOf(s).special, std::string("塞入 1 张污页"));
  EXPECT_EQ(IntentOf(s).block, 6);
  EndTurn(*battle);
  // 牌组从 2 张变成 3 张，多出来的是污页；这个回合 3 张都抽到了手里。
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 500);
  EXPECT_EQ(s.players[0].hand.size(), 3u);
  EXPECT_TRUE(HandIndex(*battle, kBlotPageId) >= 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardsAdded), 1);
  EXPECT_EQ(IntentOf(s).name, std::string("抽打"));
  EXPECT_EQ(IntentOf(s).damage, 8);
  EndTurn(*battle);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("抽打"));
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 484);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("封缄"));
}

TEST(SealStrip_WithoutContentTableDoesNothingSpecial) {
  // 直接 new 出来的战斗没有接内容表：塞牌这一步什么都不发生，也不出错。
  auto battle = SoloBattle(Tester({"wait"}), Real(SealStrip::kId));
  EndTurn(*battle);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hand.size(), 1u);
  EXPECT_EQ(s.enemies[0].block, 6);  // 护盾照常获得
  EXPECT_EQ(CountEvents(*battle, EventType::kCardsAdded), 0);
}

TEST(RubbingShade_FracturesThenHitsHard) {
  auto battle = Arena({"wait"}, RubbingShade::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("拓印"));
  EXPECT_TRUE(IntentOf(s).type == IntentType::kDebuff);
  EXPECT_EQ(IntentOf(s).damage, 4);
  EXPECT_EQ(IntentOf(s).debuff_stacks, 2);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 496);
  EXPECT_EQ(s.players[0].fracture, 1);
  EXPECT_EQ(IntentOf(s).name, std::string("重拓"));
  EXPECT_EQ(IntentOf(s).damage, 15);  // 10 × 1.5，预告已经算上纸裂
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 481);
  EXPECT_EQ(s.players[0].fracture, 0);
  EXPECT_EQ(IntentOf(s).damage, 10);
}

TEST(MothMatron_SummonsBookwormsUpToTheLimit) {
  auto battle = Arena({"wait"}, MothMatron::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 56);
  EXPECT_EQ(IntentOf(s).name, std::string("产卵"));
  EXPECT_EQ(IntentOf(s).special, std::string("召唤书蠹"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies.size(), 2u);
  EXPECT_EQ(s.enemies[1].id, std::string(Bookworm::kId));
  EXPECT_EQ(s.enemies[1].name, std::string("书蠹"));
  EXPECT_EQ(s.enemies[1].hp, 12);
  // 刚召唤出来的这个回合不行动，但已经亮出了意图。
  EXPECT_EQ(s.players[0].hp, 500);
  EXPECT_EQ(IntentOf(s, 1).name, std::string("啮咬"));
  EXPECT_EQ(CountEvents(*battle, EventType::kEnemySummoned), 1);
  EXPECT_EQ(IntentOf(s).name, std::string("啃噬"));
  EXPECT_EQ(IntentOf(s).damage, 8);

  EndTurn(*battle);  // 蠹母 8 + 书蠹 3 × 2
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 486);
  EXPECT_EQ(IntentOf(s).name, std::string("厚甲"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].block, 8);
  EXPECT_EQ(s.enemies[0].strength, 1);
  EXPECT_EQ(IntentOf(s).name, std::string("产卵"));  // 场上 2 个，还能再生一只
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies.size(), 3u);
  EXPECT_EQ(s.enemies[2].name, std::string("书蠹 2"));
  // 走完一轮回到「产卵」的位置：场上已经 3 个，改成更重的啃噬。
  EndTurn(*battle);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("啃噬"));
  EXPECT_EQ(IntentOf(s).damage, 12);  // 10 + 2 层蓄力
}

TEST(Summon_CoopScalesTheSummonedEnemyToo) {
  PlayerSetup one;
  one.character_id = Inkguard::kId;
  PlayerSetup two;
  two.character_id = Blightscribe::kId;
  auto battle = Content().CreateBattle({one, two}, {MothMatron::kId}, 4);
  battle->Start();
  EndTurn(*battle, 0);
  EndTurn(*battle, 1);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 84);  // 56 × 1.5
  EXPECT_EQ(s.enemies.size(), 2u);
  EXPECT_EQ(s.enemies[1].max_hp, 18);  // 12 × 1.5
}

TEST(Blightscribe_AttacksHitPoisonedEnemiesHarder) {
  PlayerSetup setup;
  setup.character_id = Blightscribe::kId;
  setup.deck_ids = {"needle", "needle", "twin_needle", "corrode", "suffuse"};
  auto battle = Content().CreateBattle({setup}, {InkstoneGolem::kId}, 3);
  battle->Start();
  // 没有中毒：点刺就是牌面的 5 点。
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 47);
  // 中毒后点刺造成 5 + 3 = 8 点伤害，连刺造成 (3 + 3) × 2 点伤害。
  Play(*battle, "corrode", 0);
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 39);
  EndTurn(*battle);
  // 中毒单独结算 3 点，剩 2 层。
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 36);
  Play(*battle, "twin_needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 24);
  EXPECT_EQ(Blightscribe::kPoisonedBonus, 3);
  // 砚卫没有这个加成。
  const auto guard = Content().CreateCharacter(Inkguard::kId);
  const auto scribe = Content().CreateCharacter(Blightscribe::kId);
  const auto dummy = Dummy(10);
  dummy->AddStatus(StatusType::kPoison, 1);
  EXPECT_EQ(guard->BonusAttackDamage(*dummy), 0);
  EXPECT_EQ(scribe->BonusAttackDamage(*dummy), 3);
  dummy->RemoveStatus(StatusType::kPoison, 1);
  EXPECT_EQ(scribe->BonusAttackDamage(*dummy), 0);
}

TEST(Summon_StopsAtFourEnemiesOnTheField) {
  auto battle = Arena(Tester({"wait"}),
                      Foes(Real(InkPool::kId), Dummy(50, IdleIntent(), "甲"),
                           Dummy(50, IdleIntent(), "乙")));
  // 开场时场上已经有 3 个：墨潭不召唤，直接用墨浪。
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("墨浪"));
  EXPECT_EQ(Battle::kMaxEnemiesAlive, 4u);
}

TEST(InkstoneGolem_GrowsStrongerEveryOtherTurn) {
  auto battle = Arena({"wait"}, InkstoneGolem::kId);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("砚击"));
  EXPECT_EQ(IntentOf(battle->Snapshot()).damage, 12);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 488);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("凝墨"));
  EXPECT_TRUE(IntentOf(battle->Snapshot()).type == IntentType::kBuff);
  EndTurn(*battle);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].block, 10);
  EXPECT_EQ(s.enemies[0].strength, 2);
  EXPECT_EQ(IntentOf(s).damage, 14);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 474);
}

TEST(ScrollRemnant_DazesAndEmpowersAlliesWhenItFalls) {
  auto battle = Arena(Tester({"hit60", "wait"}),
                      Foes(Real(ScrollRemnant::kId), Real(PaperWraith::kId)));
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("卷缠"));
  EXPECT_EQ(IntentOf(s).damage, 6);
  EXPECT_TRUE(IntentOf(s).debuff == StatusType::kDaze);
  EXPECT_EQ(IntentOf(s, 1).damage, 6);  // 纸魅的撕咬

  Play(*battle, "hit60", 0);
  s = battle->Snapshot();
  EXPECT_FALSE(s.enemies[0].alive);
  // 同伴立刻得到 2 层蓄力，已经亮出的意图也跟着变。
  EXPECT_EQ(s.enemies[1].strength, 2);
  EXPECT_EQ(IntentOf(s, 1).damage, 8);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 492);
}

TEST(InkPool_SummonsDropsAndSplashesEveryone) {
  auto battle = Arena({"wait"}, InkPool::kId);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("凝滴"));
  EndTurn(*battle);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies.size(), 2u);
  EXPECT_EQ(s.enemies[1].id, std::string(InkDrop::kId));
  EXPECT_EQ(s.enemies[1].hp, 12);
  EXPECT_EQ(IntentOf(s, 1).damage, 5);
  EXPECT_EQ(IntentOf(s).name, std::string("墨浪"));
  EXPECT_EQ(IntentOf(s).target_player, kNoTarget);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 488);  // 墨浪 7 + 墨滴 5
}

TEST(ForbiddenTome_StainsFlurriesAndDazes) {
  auto battle = Arena({"wait"}, ForbiddenTome::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 96);
  EXPECT_EQ(IntentOf(s).name, std::string("禁言"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hand.size(), 3u);  // 原来的 1 张 + 2 张墨渍
  EXPECT_EQ(IntentOf(s).name, std::string("翻页"));
  EXPECT_EQ(IntentOf(s).damage, 5);
  EXPECT_EQ(IntentOf(s).hits, 3);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 500 - 4 - 15);  // 两张墨渍各 2，翻页 15
  EXPECT_EQ(IntentOf(s).name, std::string("合卷"));
  EXPECT_EQ(IntentOf(s).block, 14);
  EXPECT_EQ(IntentOf(s).debuff_stacks, 2);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].daze, 2);
  EXPECT_EQ(IntentOf(s).name, std::string("禁言"));
}

TEST(AbyssShade_PhaseOneCycle) {
  auto battle = Arena({"wait"}, AbyssShade::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 220);
  EXPECT_EQ(IntentOf(s).name, std::string("墨潮"));
  EXPECT_EQ(IntentOf(s).damage, 9);
  EXPECT_EQ(IntentOf(s).target_player, kNoTarget);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("噬"));
  EXPECT_EQ(IntentOf(s).damage, 16);
  EXPECT_TRUE(IntentOf(s).debuff == StatusType::kFracture);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 500 - 9 - 16);
  EXPECT_EQ(s.players[0].fracture, 1);
  EXPECT_EQ(IntentOf(s).name, std::string("凝渊"));
  EXPECT_EQ(IntentOf(s).block, 14);
  EXPECT_EQ(IntentOf(s).special, std::string("召唤墨滴"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies.size(), 2u);
  EXPECT_EQ(s.enemies[1].id, std::string(InkDrop::kId));
  EXPECT_EQ(IntentOf(s).name, std::string("墨潮"));
}

TEST(AbyssShade_SecondPhaseAtHalfHealth) {
  auto battle = Arena({"hit60", "hit60", "wait"}, AbyssShade::kId);
  Play(*battle, "hit60", 0);
  Play(*battle, "hit60", 0);  // 220 → 100，不高于一半
  EndTurn(*battle);           // 已经锁定的墨潮照常打出，然后才换阶段
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 491);
  EXPECT_EQ(IntentOf(s).name, std::string("渊涌"));
  EXPECT_EQ(IntentOf(s).strength, 3);
  EXPECT_EQ(IntentOf(s).special, std::string("塞入 2 张污页"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].strength, 3);
  EXPECT_EQ(CountEvents(*battle, EventType::kCardsAdded), 1);
  EXPECT_EQ(s.enemies.size(), 1u);  // 渊涌不召唤
  // 二阶段的循环：墨潮 11、吞没 22、蔽光，都带 3 层蓄力。
  EXPECT_EQ(IntentOf(s).name, std::string("墨潮"));
  EXPECT_EQ(IntentOf(s).damage, 14);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("吞没"));
  EXPECT_EQ(IntentOf(s).damage, 25);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("蔽光"));
  EXPECT_EQ(IntentOf(s).block, 10);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].daze, 2);
  EXPECT_EQ(IntentOf(s).name, std::string("墨潮"));
}

// ---- 新遗物 ----

TEST(Relic_PaperKnifeFracturesEveryEnemyAtStart) {
  auto battle = Arena(Tester({"hit6"}, 500, {PaperKnife::kId}),
                      Foes(Dummy(50, IdleIntent(), "甲"),
                           Dummy(50, IdleIntent(), "乙")));
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].fracture, 2);
  EXPECT_EQ(s.enemies[1].fracture, 2);
  Play(*battle, "hit6", 1);
  EXPECT_EQ(battle->Snapshot().enemies[1].hp, 41);
}

TEST(Relic_InkJadeHealsOnVictoryAndShowsInTheFinalSnapshot) {
  std::unique_ptr<PlayerCharacter> hero = Tester({"hit60"}, 50, {InkJade::kId});
  hero->set_hp(30);
  auto battle = Arena(std::move(hero), Foes(Dummy(20)));
  Play(*battle, "hit60", 0);
  EXPECT_TRUE(battle->phase() == BattlePhase::kVictory);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 35);
  // 回复写在「战斗结束」之前。
  const auto& events = battle->log().events();
  EXPECT_TRUE(events.back().type == EventType::kBattleEnd);
  EXPECT_TRUE(events[events.size() - 2].type == EventType::kHealed);

  // 满血时不触发。
  auto full = Arena(Tester({"hit60"}, 50, {InkJade::kId}), Foes(Dummy(20)));
  Play(*full, "hit60", 0);
  EXPECT_EQ(CountEvents(*full, EventType::kRelicTriggered), 0);
}

TEST(Relic_BrushRestRewardsATurnWithoutAttacks) {
  auto battle = Arena(Tester({"paper_press", "brushstroke"}, 500,
                             {BrushRest::kId}),
                      Foes(Dummy(100, AttackIntent(3))));
  Play(*battle, "paper_press");
  EndTurn(*battle);  // 没打攻击牌：5 + 6 = 11 点护盾，挡住 3
  EXPECT_EQ(battle->Snapshot().players[0].hp, 500);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
  Play(*battle, "brushstroke", 0);
  EndTurn(*battle);  // 打过攻击牌：不触发
  EXPECT_EQ(battle->Snapshot().players[0].hp, 497);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(Relic_CrimsonInkstoneGainsStrengthPerKill) {
  auto battle = Arena(Tester({"hit60", "hit60", "hit6"}, 500,
                             {CrimsonInkstone::kId}),
                      Foes(Dummy(20, IdleIntent(), "甲"),
                           Dummy(20, IdleIntent(), "乙"),
                           Dummy(100, IdleIntent(), "丙")));
  Play(*battle, "hit60", 0);
  EXPECT_EQ(battle->Snapshot().players[0].strength, 1);
  Play(*battle, "hit60", 1);
  EXPECT_EQ(battle->Snapshot().players[0].strength, 2);
  Play(*battle, "hit6", 2);  // 6 + 2
  EXPECT_EQ(battle->Snapshot().enemies[2].hp, 92);
}

TEST(Relic_WasteBasketDrawsWhenAnExhaustCardIsPlayed) {
  auto battle = Arena(Tester({"refill_ink", "wait", "wait", "wait", "wait",
                              "wait", "wait"},
                             500, {WasteBasket::kId}),
                      Foes(Dummy(50)));
  while (HandIndex(*battle, "refill_ink") < 0) {
    EndTurn(*battle);
  }
  const std::size_t hand_before = battle->Snapshot().players[0].hand.size();
  Play(*battle, "wait");  // 普通牌不触发
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), hand_before - 1);
  Play(*battle, "refill_ink");  // 消耗牌：出 1 抽 1
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), hand_before - 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(Relic_DoubleHookGivesEnergyOnTheFourthCard) {
  auto battle = Arena(Tester({"wait", "wait", "wait", "wait", "wait"}, 500,
                             {DoubleHookCopybook::kId}),
                      Foes(Dummy(50)));
  for (int i = 0; i < 3; ++i) {
    Play(*battle, "wait");
    EXPECT_EQ(battle->Snapshot().players[0].energy, 3);
  }
  Play(*battle, "wait");
  EXPECT_EQ(battle->Snapshot().players[0].energy, 4);
  Play(*battle, "wait");
  EXPECT_EQ(battle->Snapshot().players[0].energy, 4);  // 每回合只有一次
}

TEST(Relic_EtchingKnifePoisonsARandomEnemyEachTurn) {
  auto battle = Arena(Tester({"wait"}, 500, {EtchingKnife::kId}),
                      Foes(Dummy(50, IdleIntent(), "甲"),
                           Dummy(50, IdleIntent(), "乙")));
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].poison + s.enemies[1].poison, 2);
  EndTurn(*battle);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(Relic_DazeSlipDazesOnTheFirstSkillEachTurn) {
  auto battle = Arena(Tester({"paper_press", "paper_press", "brushstroke"}, 500,
                             {DazeSlip::kId}),
                      Foes(Dummy(100, AttackIntent(8))));
  Play(*battle, "brushstroke", 0);  // 攻击牌不触发
  EXPECT_EQ(battle->Snapshot().enemies[0].daze, 0);
  Play(*battle, "paper_press");
  EXPECT_EQ(battle->Snapshot().enemies[0].daze, 1);
  Play(*battle, "paper_press");  // 每回合只有第一张技能牌
  EXPECT_EQ(battle->Snapshot().enemies[0].daze, 1);
  EXPECT_EQ(IntentOf(battle->Snapshot()).damage, 6);
}

TEST(Relic_TwinBrushShieldsTheOwnerWhenHelpingAnAlly) {
  auto battle = Arena(Tester({"shield_ally", "paper_press"}, 500,
                             {TwinBrush::kId}),
                      Foes(Dummy(50)));
  Play(*battle, "paper_press");  // 不是队友牌
  EXPECT_EQ(battle->Snapshot().players[0].block, 5);
  Play(*battle, "shield_ally");  // 单人：6 点给自己，再加遗物的 3 点
  EXPECT_EQ(battle->Snapshot().players[0].block, 14);
}

TEST(Relics_ThirtyTwoRegisteredWithNamesAndTimings) {
  Ids all = {
      OldBookmark::kId,     CinnabarSeal::kId,  PaperweightStone::kId,
      InkDregsVial::kId,    BrokenBrush::kId,   WormeatenPage::kId,
      FellowKnot::kId,      EverLamp::kId,      BookJacket::kId,
      PaperKnife::kId,      InkJade::kId,       BrushRest::kId,
      CrimsonInkstone::kId, WasteBasket::kId,   DoubleHookCopybook::kId,
      EtchingKnife::kId,    DazeSlip::kId,      TwinBrush::kId,
      RubbingCopy::kId,     VermilionBrush::kId};
  const Ids extra = SignatureRelicIds();
  all.insert(all.end(), extra.begin(), extra.end());
  std::set<std::string> names;
  for (const std::string& id : all) {
    const auto relic = Content().CreateRelic(id);
    EXPECT_EQ(relic->id(), id);
    names.insert(relic->name());
    // 说明都写成「触发时机：效果」。
    EXPECT_TRUE(relic->description().find("：") != std::string::npos);
  }
  EXPECT_EQ(names.size(), 32u);
}

}  // namespace
