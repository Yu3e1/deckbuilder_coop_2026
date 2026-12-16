// 正式游戏内容的测试：角色、卡牌、遗物、敌人，
// 以及 GameContent 搭建战斗的逻辑。数值以 docs/design.md 第 1 节为准。
#include <set>
#include <stdexcept>

#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "core/relic/relics.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

const GameContent& Content() { return GameContent::Instance(); }

// 用正式内容搭一场单人战斗并开始。deck 不超过 5 张时开局全部在手里，
// 测试不依赖洗牌结果。
//
// 这里不启用字帖：这个文件里的测试核对的是牌、角色、敌人和遗物各自的
// 数值，出牌时顺带写成一个字会让数值对不上。字帖的测试在 glyph_test.cc。
std::unique_ptr<Battle> ContentBattle(const std::string& character_id,
                                      const std::vector<std::string>& deck,
                                      const std::vector<std::string>& relics,
                                      const std::vector<std::string>& enemy_ids,
                                      std::uint32_t seed = 5) {
  PlayerSetup setup;
  setup.character_id = character_id;
  setup.deck_ids = deck;
  setup.relic_ids = relics;
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Content().CreatePlayer(setup));
  std::vector<std::unique_ptr<Enemy>> enemies;
  for (const std::string& id : enemy_ids) {
    enemies.push_back(Content().CreateEnemy(id));
  }
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), seed));
  battle->SetContent(&Content());
  battle->Start();
  return battle;
}

// 测试角色（生命很高、牌由测试指定）对战一个正式敌人，用来观察敌人的意图。
// 额外提供一张 0 费打 60 的牌，方便把首领压到指定血量。
const CardLibrary& ProbeCards() {
  static const CardLibrary* library = [] {
    auto* cards = new CardLibrary();
    cards->Add(MakeCard("hit60", 0, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(60))));
    cards->Add(MakeCard("hit12", 0, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(12))));
    cards->Add(MakeCard("wait", 0, TargetType::kNone,
                        std::unique_ptr<Effect>(new DrawEffect(0))));
    return cards;
  }();
  return *library;
}

std::unique_ptr<Battle> ProbeBattle(const std::vector<std::string>& deck,
                                    const std::string& enemy_id) {
  std::unique_ptr<PlayerCharacter> hero(new PlainHero("试探者", 500));
  hero->SetDeck(ProbeCards().Resolve(deck));
  return SoloBattle(std::move(hero), Content().CreateEnemy(enemy_id));
}

// 带着朱砂印的测试角色，手里有两张空牌和一张打 60 的牌。
std::unique_ptr<Battle> SealProbeBattle(
    const std::vector<std::string>& enemy_ids) {
  std::unique_ptr<PlayerCharacter> hero(new PlainHero("试探者", 500));
  hero->SetDeck(ProbeCards().Resolve({"wait", "wait", "hit60"}));
  hero->AddRelic(Content().CreateRelic(CinnabarSeal::kId));
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  std::vector<std::unique_ptr<Enemy>> enemies;
  for (const std::string& id : enemy_ids) {
    enemies.push_back(Content().CreateEnemy(id));
  }
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), 5));
  battle->Start();
  return battle;
}

// 带着一个正式遗物的测试角色（生命很高），牌从 ProbeCards 里选。
std::unique_ptr<Battle> RelicProbeBattle(
    const std::string& relic_id, const std::vector<std::string>& deck,
    const std::vector<std::string>& enemy_ids) {
  std::unique_ptr<PlayerCharacter> hero(new PlainHero("试探者", 500));
  hero->SetDeck(ProbeCards().Resolve(deck));
  hero->AddRelic(Content().CreateRelic(relic_id));
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  std::vector<std::unique_ptr<Enemy>> enemies;
  for (const std::string& id : enemy_ids) {
    enemies.push_back(Content().CreateEnemy(id));
  }
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), 5));
  battle->Start();
  return battle;
}

const Intent& IntentOf(const BattleSnapshot& snapshot, std::size_t enemy = 0) {
  return snapshot.enemies[enemy].intent;
}

// ---- 内容表 ----

TEST(Content_EachCharacterHasTenStarterCardsAndSeventeenRewards) {
  std::set<std::string> all_cards;
  for (const std::string& id : Content().character_ids()) {
    const auto character = Content().CreateCharacter(id);
    EXPECT_EQ(character->id(), id);
    EXPECT_EQ(character->StarterDeckIds().size(), 10u);
    EXPECT_EQ(character->RewardPoolIds().size(), 17u);
    EXPECT_FALSE(character->MechanicDescription().empty());
    for (const std::string& card : character->StarterDeckIds()) {
      EXPECT_TRUE(Content().cards().Contains(card));
      all_cards.insert(card);
    }
    for (const std::string& card : character->RewardPoolIds()) {
      EXPECT_TRUE(Content().cards().Contains(card));
      all_cards.insert(card);
    }
  }
  EXPECT_EQ(Content().character_ids().size(), 4u);
  EXPECT_EQ(all_cards.size(), 61u);  // 跨角色重复的牌只计一次
}

TEST(Content_CardNumbersMatchDesignDocument) {
  const CardLibrary& cards = Content().cards();
  EXPECT_EQ(cards.Get("brushstroke").name(), std::string("挥毫"));
  EXPECT_EQ(cards.Get("brushstroke").cost(), 1);
  EXPECT_EQ(cards.Get("brushstroke").Description(),
            std::string("造成 5 点伤害"));
  EXPECT_EQ(cards.Get("heavy_stroke").cost(), 2);
  EXPECT_EQ(cards.Get("unroll").cost(), 0);
  EXPECT_EQ(cards.Get("grind_ink").Description(),
            std::string("获得 6 点护盾，抽 1 张牌"));
  EXPECT_EQ(cards.Get("venom_edge").Description(),
            std::string("造成 3 点伤害，施加 2 层中毒"));
  EXPECT_EQ(cards.Get("suffuse").cost(), 2);
  EXPECT_TRUE(cards.Get("shield_ally").target_type() == TargetType::kAlly);
  EXPECT_TRUE(cards.Get("sweep").target_type() == TargetType::kAllEnemies);
}

TEST(Content_UnknownIdsThrow) {
  EXPECT_THROW(Content().CreateCharacter("nobody"), std::out_of_range);
  EXPECT_THROW(Content().CreateRelic("nothing"), std::out_of_range);
  EXPECT_THROW(Content().CreateEnemy("nothing"), std::out_of_range);
  PlayerSetup setup;
  setup.character_id = Inkguard::kId;
  setup.deck_ids = {"no_such_card"};
  EXPECT_THROW(Content().CreateBattle({setup}, {PaperWraith::kId}, 1),
               std::out_of_range);
}

TEST(Content_EncountersUseRegisteredIds) {
  EXPECT_EQ(Content().encounters().size(), 8u);
  for (const Encounter& encounter : Content().encounters()) {
    for (const std::string& character_id : Content().character_ids()) {
      PlayerSetup setup;
      setup.character_id = character_id;
      setup.relic_ids = encounter.relic_ids;
      auto battle = Content().CreateBattle({setup}, encounter.enemy_ids, 1);
      battle->Start();
      EXPECT_TRUE(battle->phase() == BattlePhase::kPlayerTurn);
    }
  }
}

// ---- 角色 ----

TEST(LanternKeeper_OnlyTheThirdCardOnLanternTurnsReturnsEnergy) {
  auto battle = ContentBattle(LanternKeeper::kId,
                              {"brushstroke", "brushstroke", "brushstroke",
                               "paper_press", "lamp_spark"},
                              {}, {MoonCarp::kId});
  EXPECT_EQ(battle->Snapshot().players[0].max_hp, 70);
  for (int turn = 1; turn <= 5; ++turn) {
    EXPECT_EQ(battle->Snapshot().players[0].cards_played, 0);
    Play(*battle, "brushstroke", 0);
    Play(*battle, "brushstroke", 0);
    EXPECT_EQ(battle->Snapshot().players[0].energy, 1);
    Play(*battle, "brushstroke", 0);
    if (turn == 1 || turn == 5) {
      const BattleSnapshot before = battle->Snapshot();
      EXPECT_EQ(before.players[0].energy, 1);
      Play(*battle, "lamp_spark", 0);
      const BattleSnapshot after = battle->Snapshot();
      EXPECT_EQ(after.players[0].energy, 0);
      EXPECT_EQ(after.players[0].cards_played, 4);
      // 灯花只数之前的牌，第四张打出时伤害为 3 + 3。
      EXPECT_EQ(before.enemies[0].hp - after.enemies[0].hp, 6);
    } else {
      EXPECT_EQ(battle->Snapshot().players[0].energy, 0);
    }
    EndTurn(*battle);
  }
}

TEST(MoonCarp_FourCardsCancelBothBonusesButNotTheNextAttack) {
  auto battle = ContentBattle(LanternKeeper::kId,
                              {"paper_press", "paper_press", "paper_press",
                               "paper_press"}, {}, {MoonCarp::kId});
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("衔月"));
  for (int i = 0; i < 4; ++i) Play(*battle, "paper_press");
  EndTurn(*battle);
  const EnemySnapshot next = battle->Snapshot().enemies[0];
  EXPECT_EQ(next.block, 0);
  EXPECT_EQ(next.strength, 0);
  EXPECT_EQ(next.intent.name, std::string("回澜"));
  EXPECT_EQ(next.intent.damage, 10);
  EndTurn(*battle);
  const EnemySnapshot third = battle->Snapshot().enemies[0];
  EXPECT_EQ(third.intent.name, std::string("碎月"));
  EXPECT_EQ(third.intent.hits, 2);
  EXPECT_EQ(third.intent.damage, 8);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("衔月"));
}

TEST(MoonCarp_LowHealthStrengthensBothAttacks) {
  auto battle = ProbeBattle({"hit60", "hit60", "wait", "wait"}, MoonCarp::kId);
  Play(*battle, "hit60", 0);
  Play(*battle, "hit60", 0);
  Play(*battle, "wait");
  Play(*battle, "wait");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.damage, 13);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.damage, 10);
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.hits, 2);
}

TEST(MoonCarp_TwoCardsEachDoNotBreakTheCharge) {
  PlayerSetup setup;
  setup.character_id = LanternKeeper::kId;
  setup.deck_ids = {"paper_press", "paper_press"};
  auto battle = Content().CreateBattle({setup, setup}, {MoonCarp::kId}, 38);
  battle->Start();
  for (int i = 0; i < 2; ++i) {
    Play(*battle, "paper_press", kNoTarget, i);
    Play(*battle, "paper_press", kNoTarget, i);
    EXPECT_EQ(battle->Snapshot().players[i].cards_played, 2);
    EndTurn(*battle, i);
  }
  const EnemySnapshot next = battle->Snapshot().enemies[0];
  EXPECT_EQ(next.block, 12);
  EXPECT_EQ(next.strength, 2);
  EXPECT_EQ(next.intent.damage, 12);
}

TEST(Inkguard_HasDesignHpAndKeepsOneFifthBlock) {
  auto battle = ContentBattle(Inkguard::kId,
                              {"paper_press", "paper_press", "paper_press"}, {},
                              {InkMoth::kId});
  EXPECT_EQ(battle->Snapshot().players[0].max_hp, 75);
  Play(*battle, "paper_press");
  Play(*battle, "paper_press");
  Play(*battle, "paper_press");
  EXPECT_EQ(battle->Snapshot().players[0].block, 15);
  EndTurn(*battle);
  // 墨蠹啃噬 5：护盾 15 → 10；回合开始凝墨保留五分之一 → 2。
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 75);
  EXPECT_EQ(s.players[0].block, 2);
}

TEST(Inkguard_RetainedBlockRoundsDown) {
  auto battle = ContentBattle(Inkguard::kId, {"paper_press", "grind_ink"}, {},
                              {InkMoth::kId});
  Play(*battle, "paper_press");
  Play(*battle, "grind_ink");
  EndTurn(*battle);
  // 11 护盾挨 5 点剩 6，保留 1 点。
  EXPECT_EQ(battle->Snapshot().players[0].block, 1);
  Play(*battle, "paper_press");
  EndTurn(*battle);
  // 1 + 5 = 6，挨 5 点剩 1，不足 5 点，全部清除。
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
}

TEST(Inkguard_RetainsOneBlockForEachFullFive) {
  Inkguard guard;
  guard.GainBlock(4);
  EXPECT_EQ(guard.ClearBlockAtTurnStart(), 0);
  guard.GainBlock(5);
  EXPECT_EQ(guard.ClearBlockAtTurnStart(), 1);
  guard.GainBlock(8);  // 上次保留的 1 点加上 8 点，共 9 点。
  EXPECT_EQ(guard.ClearBlockAtTurnStart(), 1);
}

TEST(Inkguard_GuardStrikeDealsDamageEqualToBlock) {
  auto battle =
      ContentBattle(Inkguard::kId, {"paper_press", "grind_ink", "guard_strike"},
                    {}, {PaperWraith::kId});
  Play(*battle, "paper_press");
  Play(*battle, "grind_ink");
  EXPECT_EQ(Play(*battle, "guard_strike", 0), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 28 - 11);
  EXPECT_EQ(s.players[0].block, 11);  // 不消耗护盾
}

TEST(Inkguard_InkHoldKeepsAllBlockOnce) {
  auto battle = ContentBattle(Inkguard::kId, {"bronze_wall", "ink_hold"}, {},
                              {InkMoth::kId});
  Play(*battle, "bronze_wall");
  Play(*battle, "ink_hold");
  EndTurn(*battle);
  // 14 护盾挨 5 点剩 9，墨守生效，全部保留。
  EXPECT_EQ(battle->Snapshot().players[0].block, 9);
  EndTurn(*battle);
  // 墨守只生效一次。9 挨 5 点剩 4，凝墨不再留盾。
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
}

TEST(Blightscribe_DetonateConsumesAllPoisonForDamage) {
  auto battle = ContentBattle(Blightscribe::kId, {"corrode", "detonate"}, {},
                              {PaperWraith::kId});
  EXPECT_EQ(battle->Snapshot().players[0].max_hp, 72);
  Play(*battle, "corrode", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 3);
  Play(*battle, "detonate", 0);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].poison, 0);
  EXPECT_EQ(s.enemies[0].hp, 28 - 6);
}

TEST(Blightscribe_CatalyzeThenSiphon) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"corrode", "catalyze", "siphon"}, {},
                    {PaperWraith::kId});
  Play(*battle, "corrode", 0);
  Play(*battle, "catalyze", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 6);
  Play(*battle, "siphon", 0);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].poison, 3);  // 最多消耗 3 层
  EXPECT_EQ(s.players[0].block, 9);   // 每层 3 点护盾
  EXPECT_EQ(s.enemies[0].hp, 28);     // 汲取不造成伤害
}

TEST(Blightscribe_TwinNeedleHitsTwice) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"twin_needle"}, {}, {PaperWraith::kId});
  Play(*battle, "twin_needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 22);
  EXPECT_EQ(CountEvents(*battle, EventType::kDamage), 2);
}

TEST(AllyCards_TargetSelfInSinglePlayer) {
  auto battle = ContentBattle(Blightscribe::kId, {"cover_ally", "needle"}, {},
                              {PaperWraith::kId});
  Play(*battle, "cover_ally");
  EXPECT_EQ(battle->Snapshot().players[0].block, 5);
}

// ---- 遗物 ----

TEST(OldBookmark_DrawsTwoExtraCardsOnFirstTurnOnly) {
  auto battle =
      ContentBattle(Inkguard::kId, {}, {OldBookmark::kId}, {InkMoth::kId});
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 7u);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 5u);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(CinnabarSeal_PoisonsTargetOfThirdCardEachTurn) {
  auto battle = ContentBattle(Blightscribe::kId,
                              {"twin_needle", "unroll", "unroll", "unroll"},
                              {CinnabarSeal::kId}, {BlankStele::kId});
  Play(*battle, "unroll");
  Play(*battle, "unroll");
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 0);
  Play(*battle, "twin_needle", 0);  // 本回合第 3 张
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 2);
  Play(*battle, "unroll");  // 第 4 张不再触发
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 2);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);

  EndTurn(*battle);
  // 敌人回合开始结算中毒：2 层 → 1 层。新回合重新计数。
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 1);
  Play(*battle, "unroll");
  Play(*battle, "unroll");
  Play(*battle, "unroll");  // 没有目标的牌：随机选一个敌人（这里只有一个）
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 3);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(CinnabarSeal_DoesNothingWhenThirdCardKillsLastEnemy) {
  auto battle = SealProbeBattle({InkMoth::kId});
  Play(*battle, "wait");
  Play(*battle, "wait");
  Play(*battle, "hit60", 0);  // 第 3 张牌打死唯一的敌人
  EXPECT_TRUE(battle->phase() == BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kPoisonApplied), 0);
}

TEST(CinnabarSeal_PicksAnotherEnemyWhenTargetDied) {
  auto battle = SealProbeBattle({InkMoth::kId, PaperWraith::kId});
  Play(*battle, "wait");
  Play(*battle, "wait");
  Play(*battle, "hit60", 0);  // 第 3 张牌打死墨蠹，中毒改给还活着的纸魅
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_FALSE(s.enemies[0].alive);
  EXPECT_EQ(s.enemies[1].poison, 2);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(PaperweightStone_TurnsLeftoverEnergyIntoBlock) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"sidestep", "needle", "needle"},
                    {PaperweightStone::kId}, {InkMoth::kId});
  Play(*battle, "needle", 0);  // 剩 2 点能量
  EndTurn(*battle);
  // 回合结束获得 6 护盾，墨蠹啃噬 5 点全部被挡；蚀师的护盾回合开始清零。
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, Blightscribe::kMaxHp);
  EXPECT_EQ(s.players[0].block, 0);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);

  // 能量用光时不触发。
  Play(*battle, "needle", 0);
  Play(*battle, "needle", 0);
  Play(*battle, "sidestep");
  EndTurn(*battle);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(PaperweightStone_ComboWithInkguardRetainedBlock) {
  auto battle = ContentBattle(Inkguard::kId, {"paper_press"},
                              {PaperweightStone::kId}, {InkMoth::kId});
  EndTurn(*battle);  // 3 点能量 → 9 护盾，挨 5 点剩 4，不足 5 点。
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
}

TEST(Relics_TriggerAfterTheCardsOwnEffect) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"unroll", "unroll", "venom_edge"},
                    {CinnabarSeal::kId}, {BlankStele::kId});
  Play(*battle, "unroll");
  Play(*battle, "unroll");
  Play(*battle, "venom_edge", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 4);  // 牌 2 层 + 遗物 2 层
  // 日志顺序：打出第 3 张牌 → 伤害 → 牌的中毒 → 朱砂印触发 → 遗物的中毒。
  const auto& events = battle->log().events();
  std::size_t card = 0;
  for (std::size_t i = 0; i < events.size(); ++i) {
    if (events[i].type == EventType::kCardPlayed) {
      card = i;
    }
  }
  EXPECT_EQ(events.size(), card + 5);
  if (events.size() != card + 5) {
    return;
  }
  EXPECT_TRUE(events[card + 1].type == EventType::kDamage);
  EXPECT_TRUE(events[card + 2].type == EventType::kPoisonApplied);
  EXPECT_EQ(events[card + 2].value, 2);
  EXPECT_TRUE(events[card + 3].type == EventType::kRelicTriggered);
  EXPECT_EQ(events[card + 3].detail, std::string("朱砂印"));
  EXPECT_TRUE(events[card + 4].type == EventType::kPoisonApplied);
  EXPECT_EQ(events[card + 4].value, 2);
}

// ---- 扩展遗物 ----

TEST(Relics_AllNineAreRegisteredAndCoverFourTimings) {
  const std::vector<std::string> ids = {
      OldBookmark::kId,  CinnabarSeal::kId, PaperweightStone::kId,
      InkDregsVial::kId, BrokenBrush::kId,  WormeatenPage::kId,
      FellowKnot::kId,   EverLamp::kId,     BookJacket::kId};
  std::set<std::string> names;
  std::set<std::string> timings;
  for (const std::string& id : ids) {
    const auto relic = Content().CreateRelic(id);
    EXPECT_EQ(relic->id(), id);
    names.insert(relic->name());
    // 说明统一写成「触发时机：效果」。
    const std::string& text = relic->description();
    const std::size_t colon = text.find("：");
    EXPECT_TRUE(colon != std::string::npos);
    timings.insert(text.substr(0, colon));
  }
  EXPECT_EQ(names.size(), ids.size());
  EXPECT_TRUE(timings == std::set<std::string>(
                             {"战斗开始", "回合开始", "出牌", "回合结束"}));
}

TEST(InkDregsVial_GivesBlockAtEveryTurnStart) {
  auto battle = ContentBattle(Blightscribe::kId, {"needle"},
                              {InkDregsVial::kId}, {InkMoth::kId});
  // 第 1 回合开始就有 3 点护盾。
  const int initial_hp = battle->Snapshot().players[0].hp;
  EXPECT_EQ(battle->Snapshot().players[0].block, 3);
  EndTurn(*battle);
  // 墨蠹啃噬 5 点，挡下 3 点；新回合先清护盾，再获得 3 点。
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(initial_hp - s.players[0].hp, 2);
  EXPECT_EQ(s.players[0].block, 3);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(BrokenBrush_AddsDamageToTheFirstAttackOfEachTurn) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"sidestep", "needle", "needle"},
                    {BrokenBrush::kId}, {PaperWraith::kId});
  Play(*battle, "sidestep");  // 技能牌不算
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 28);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 0);
  Play(*battle, "needle", 0);  // 第一张攻击牌：5 + 4
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 19);
  Play(*battle, "needle", 0);  // 第二张攻击牌：只有 5
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 14);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);

  // 日志顺序：牌的伤害 → 断笔触发 → 遗物的伤害。
  const auto& events = battle->log().events();
  std::size_t trigger = 0;
  for (std::size_t i = 0; i < events.size(); ++i) {
    if (events[i].type == EventType::kRelicTriggered) {
      trigger = i;
    }
  }
  EXPECT_TRUE(events[trigger - 1].type == EventType::kDamage);
  EXPECT_EQ(events[trigger - 1].value, 5);
  EXPECT_EQ(events[trigger].detail, std::string("断笔"));
  EXPECT_TRUE(events[trigger + 1].type == EventType::kDamage);
  EXPECT_EQ(events[trigger + 1].value, 4);

  // 新回合重新算。
  EndTurn(*battle);
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 5);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(BrokenBrush_PicksAnEnemyWhenTheCardHasNoLivingTarget) {
  // 群体攻击没有指定目标：随机打一个活着的敌人。
  auto sweep = ContentBattle(Inkguard::kId, {"sweep"}, {BrokenBrush::kId},
                             {InkMoth::kId, PaperWraith::kId});
  Play(*sweep, "sweep");
  BattleSnapshot s = sweep->Snapshot();
  EXPECT_EQ(s.enemies[0].hp + s.enemies[1].hp, 22 + 28 - 4 - 4 - 4);

  // 目标被这张牌打死：改打另一个。
  auto kill = RelicProbeBattle(BrokenBrush::kId, {"hit60"},
                               {InkMoth::kId, PaperWraith::kId});
  Play(*kill, "hit60", 0);
  s = kill->Snapshot();
  EXPECT_FALSE(s.enemies[0].alive);
  EXPECT_EQ(s.enemies[1].hp, 24);

  // 最后一个敌人被打死：不触发。
  auto last = RelicProbeBattle(BrokenBrush::kId, {"hit60"}, {InkMoth::kId});
  Play(*last, "hit60", 0);
  EXPECT_TRUE(last->phase() == BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*last, EventType::kRelicTriggered), 0);
}

TEST(WormeatenPage_PoisonsEveryEnemyAtBattleStart) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"detonate"}, {WormeatenPage::kId},
                    {InkMoth::kId, PaperWraith::kId});
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].poison, 5);
  EXPECT_EQ(s.enemies[1].poison, 5);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
  // 联动：蚀师第一回合就能引蚀（消耗全部 5 层，每层 2 点伤害）。
  Play(*battle, "detonate", 0);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 12);
  EXPECT_EQ(s.enemies[0].poison, 0);
  // 敌人回合开始各自结算中毒：纸魅还带着 5 层。
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].hp, 12);
  EXPECT_EQ(s.enemies[1].hp, 23);
  EXPECT_EQ(s.enemies[1].poison, 4);
}

TEST(FellowKnot_ShieldsTheAllyOrTheOwnerWhenAlone) {
  // 单人：没有队友，自己获得 2 点。墨蠹啃噬 5 点，挡下 2 点。
  auto solo = ContentBattle(Blightscribe::kId, {"needle"}, {FellowKnot::kId},
                            {InkMoth::kId});
  const int initial_hp = solo->Snapshot().players[0].hp;
  EndTurn(*solo);
  EXPECT_EQ(initial_hp - solo->Snapshot().players[0].hp, 3);
  EXPECT_EQ(CountEvents(*solo, EventType::kRelicTriggered), 1);

  // 双人：房主结束回合时，客机获得 4 点护盾，房主自己没有。
  PlayerSetup host;
  host.character_id = Blightscribe::kId;
  host.relic_ids = {FellowKnot::kId};
  PlayerSetup guest;
  guest.character_id = Blightscribe::kId;
  auto coop = Content().CreateBattle({host, guest}, {InkMoth::kId}, 9);
  coop->Start();
  EXPECT_EQ(EndTurn(*coop, 0), RejectReason::kNone);
  const BattleSnapshot s = coop->Snapshot();
  EXPECT_EQ(s.players[0].block, 0);
  EXPECT_EQ(s.players[1].block, 4);
  // 客机没有这个遗物，结束回合时什么都不发生。
  EXPECT_EQ(CountEvents(*coop, EventType::kRelicTriggered), 1);
  EXPECT_EQ(EndTurn(*coop, 1), RejectReason::kNone);
  EXPECT_EQ(CountEvents(*coop, EventType::kRelicTriggered), 1);
}

TEST(EverLamp_GivesOneExtraEnergyOnTheFirstTurnOnly) {
  auto battle = ContentBattle(
      Blightscribe::kId, {"needle", "needle", "needle", "needle", "needle"},
      {EverLamp::kId}, {BlankStele::kId});
  EXPECT_EQ(battle->Snapshot().players[0].energy, 4);
  EXPECT_EQ(CountEvents(*battle, EventType::kEnergyGained), 1);
  EXPECT_TRUE(LogText(*battle).find("获得 1 点能量") != std::string::npos);
  // 第一回合能打出 4 张 1 费牌，第 5 张能量不够。
  for (int i = 0; i < 4; ++i) {
    EXPECT_EQ(Play(*battle, "needle", 0), RejectReason::kNone);
  }
  EXPECT_EQ(Play(*battle, "needle", 0), RejectReason::kNotEnoughEnergy);
  // 第二回合回到 3 点，不再触发。
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].energy, 3);
  EXPECT_EQ(CountEvents(*battle, EventType::kEnergyGained), 1);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(BookJacket_GivesOneBlockPerCardPlayed) {
  auto battle =
      ContentBattle(Blightscribe::kId, {"needle", "needle", "sidestep"},
                    {BookJacket::kId}, {PaperWraith::kId});
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().players[0].block, 1);
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().players[0].block, 2);
  Play(*battle, "sidestep");  // 牌自己的 5 点 + 遗物 1 点
  EXPECT_EQ(battle->Snapshot().players[0].block, 8);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 3);
  EndTurn(*battle);  // 纸魅撕咬 6 点，全部挡下
  EXPECT_EQ(battle->Snapshot().players[0].hp, Blightscribe::kMaxHp);

  // 打死最后一个敌人的那张牌不再给护盾。
  auto last = RelicProbeBattle(BookJacket::kId, {"hit60"}, {InkMoth::kId});
  Play(*last, "hit60", 0);
  EXPECT_TRUE(last->phase() == BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*last, EventType::kRelicTriggered), 0);
}

TEST(Relics_SeveralOnTheSameTimingTriggerInAcquisitionOrder) {
  // 断笔和书衣都是「出牌」：先拿到的先触发。
  auto battle =
      ContentBattle(Blightscribe::kId, {"needle"},
                    {BookJacket::kId, BrokenBrush::kId}, {PaperWraith::kId});
  Play(*battle, "needle", 0);
  std::vector<std::string> order;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kRelicTriggered) {
      order.push_back(event.detail);
    }
  }
  EXPECT_TRUE(order == std::vector<std::string>({"书衣", "断笔"}));
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].block, 1);
  EXPECT_EQ(s.enemies[0].hp, 19);
}

// ---- 敌人 ----

TEST(PaperWraith_AlternatesBiteAndCurl) {
  auto battle = ProbeBattle({"wait"}, PaperWraith::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 28);
  EXPECT_EQ(IntentOf(s).name, std::string("撕咬"));
  EXPECT_EQ(IntentOf(s).damage, 6);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 494);
  EXPECT_EQ(IntentOf(s).name, std::string("卷刃"));
  EXPECT_EQ(IntentOf(s).damage, 4);
  EXPECT_EQ(IntentOf(s).block, 5);
  EXPECT_TRUE(IntentOf(s).type == IntentType::kAttackAndDefend);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 490);
  EXPECT_EQ(s.enemies[0].block, 5);
  EXPECT_EQ(IntentOf(s).name, std::string("撕咬"));
}

TEST(InkMoth_MoltsOnceWhenBelowHalfHp) {
  auto battle = ProbeBattle({"hit12"}, InkMoth::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 22);
  EXPECT_EQ(IntentOf(s).name, std::string("啃噬"));
  EXPECT_EQ(IntentOf(s).damage, 5);

  Play(*battle, "hit12", 0);  // 22 → 10，低于一半
  // 意图已经锁定：本回合仍然是啃噬。
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("啃噬"));
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 495);
  EXPECT_EQ(IntentOf(s).name, std::string("蜕壳"));
  EXPECT_TRUE(IntentOf(s).type == IntentType::kBuff);
  EXPECT_EQ(IntentOf(s).block, 8);
  EXPECT_EQ(IntentOf(s).strength, 2);
  EXPECT_EQ(IntentOf(s).damage, 0);

  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 495);  // 蜕壳不攻击
  EXPECT_EQ(s.enemies[0].block, 8);
  EXPECT_EQ(s.enemies[0].strength, 2);
  // 只蜕壳一次：之后回到啃噬，显示的伤害已经加上蓄力。
  EXPECT_EQ(IntentOf(s).name, std::string("啃噬"));
  EXPECT_EQ(IntentOf(s).damage, 7);

  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 488);
  EXPECT_EQ(IntentOf(s).name, std::string("啃噬"));
}

TEST(InkMoth_KeepsAttackingAtExactlyHalfHp) {
  // 22 的一半是 11：正好一半不算「低于一半」。
  std::unique_ptr<PlayerCharacter> hero(new PlainHero("试探者", 500));
  static const CardLibrary* cards = [] {
    auto* library = new CardLibrary();
    library->Add(MakeCard("hit11", 0, TargetType::kSingleEnemy,
                          std::unique_ptr<Effect>(new DamageEffect(11))));
    return library;
  }();
  hero->SetDeck(cards->Resolve({"hit11"}));
  auto battle =
      SoloBattle(std::move(hero), Content().CreateEnemy(InkMoth::kId));
  Play(*battle, "hit11", 0);
  EndTurn(*battle);
  EXPECT_EQ(IntentOf(battle->Snapshot()).name, std::string("啃噬"));
}

TEST(BlankStele_PhaseOneCycle) {
  auto battle = ProbeBattle({"wait"}, BlankStele::kId);
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 120);
  EXPECT_EQ(IntentOf(s).name, std::string("泼墨"));
  EXPECT_EQ(IntentOf(s).damage, 8);
  EXPECT_EQ(IntentOf(s).target_player, kNoTarget);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(IntentOf(s).name, std::string("蓄势"));
  EXPECT_EQ(IntentOf(s).block, 12);
  EXPECT_TRUE(IntentOf(s).type == IntentType::kDefend);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].block, 12);
  EXPECT_EQ(IntentOf(s).name, std::string("倾覆"));
  EXPECT_EQ(IntentOf(s).damage, 20);
  EXPECT_EQ(IntentOf(s).target_player, 0);
  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 500 - 8 - 20);
  EXPECT_EQ(IntentOf(s).name, std::string("泼墨"));
}

TEST(BlankStele_SecondPhaseSkipsGuardAndGainsStrength) {
  auto battle = ProbeBattle({"hit60"}, BlankStele::kId);
  Play(*battle, "hit60", 0);  // 120 → 60，不高于一半
  EndTurn(*battle);           // 已锁定的泼墨照常打出
  BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hp, 492);
  EXPECT_EQ(IntentOf(s).name, std::string("碑裂"));
  EXPECT_TRUE(IntentOf(s).type == IntentType::kBuff);
  EXPECT_EQ(IntentOf(s).strength, 3);

  EndTurn(*battle);
  s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].strength, 3);
  EXPECT_EQ(IntentOf(s).name, std::string("泼墨"));
  EXPECT_EQ(IntentOf(s).damage, 11);  // 8 + 3 层蓄力

  // 之后只在泼墨和倾覆之间循环，不再出现蓄势和碑裂。
  const char* expected[] = {"倾覆", "泼墨", "倾覆", "泼墨"};
  for (const char* name : expected) {
    EndTurn(*battle);
    s = battle->Snapshot();
    EXPECT_EQ(IntentOf(s).name, std::string(name));
  }
  EXPECT_EQ(IntentOf(s).damage, 11);
  EXPECT_EQ(s.enemies[0].block, 0);
}

// ---- 搭建战斗 ----

TEST(CreateBattle_CoopScalesEnemyHpAndSeparatesNames) {
  PlayerSetup host;
  host.character_id = Inkguard::kId;
  PlayerSetup guest;
  guest.character_id = Inkguard::kId;
  auto battle = Content().CreateBattle(
      {host, guest}, {PaperWraith::kId, PaperWraith::kId, InkMoth::kId}, 9);
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 42);  // 28 × 1.5
  EXPECT_EQ(s.enemies[0].hp, 42);
  EXPECT_EQ(s.enemies[2].max_hp, 33);  // 22 × 1.5
  EXPECT_EQ(s.enemies[0].name, std::string("纸魅 1"));
  EXPECT_EQ(s.enemies[1].name, std::string("纸魅 2"));
  EXPECT_EQ(s.enemies[2].name, std::string("墨蠹"));
  EXPECT_EQ(s.players[0].name, std::string("砚卫（房主）"));
  EXPECT_EQ(s.players[1].name, std::string("砚卫（客机）"));
}

TEST(CreateBattle_SoloKeepsBaseHpAndNames) {
  PlayerSetup setup;
  setup.character_id = Blightscribe::kId;
  setup.hp = 40;
  setup.display_name = "阿墨";
  auto battle = Content().CreateBattle({setup}, {BlankStele::kId}, 9);
  battle->Start();
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].max_hp, 120);
  EXPECT_EQ(s.players[0].hp, 40);
  EXPECT_EQ(s.players[0].max_hp, Blightscribe::kMaxHp);
  EXPECT_EQ(s.players[0].name, std::string("阿墨"));
  EXPECT_EQ(s.players[0].hand.size(), 5u);
}

TEST(CreateBattle_CoopAllyCardShieldsTeammate) {
  PlayerSetup host;
  host.character_id = Inkguard::kId;
  host.deck_ids = {"shield_ally"};
  PlayerSetup guest;
  guest.character_id = Blightscribe::kId;
  guest.deck_ids = {"cover_ally"};
  auto battle = Content().CreateBattle({host, guest}, {PaperWraith::kId}, 9);
  battle->Start();
  Play(*battle, "shield_ally", kNoTarget, 0);
  Play(*battle, "cover_ally", kNoTarget, 1);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[1].block, 6);  // 砚卫给蚀师
  EXPECT_EQ(s.players[0].block, 5);  // 蚀师给砚卫
}

// 用一个很笨的打法把每场练习战打到结束：能出就出手里第一张能出的牌。
// 目的不是测强度，而是保证正式内容组合起来不会卡死或抛异常。
TEST(Encounters_PlayToTheEndWithSimpleBot) {
  for (const Encounter& encounter : Content().encounters()) {
    for (const std::string& character_id : Content().character_ids()) {
      PlayerSetup setup;
      setup.character_id = character_id;
      setup.relic_ids = encounter.relic_ids;
      auto battle = Content().CreateBattle({setup}, encounter.enemy_ids, 21);
      battle->Start();
      int commands = 0;
      while (!battle->IsOver() && commands < 5000) {
        const BattleSnapshot s = battle->Snapshot();
        int target = 0;
        for (std::size_t i = 0; i < s.enemies.size(); ++i) {
          if (s.enemies[i].alive) {
            target = static_cast<int>(i);
            break;
          }
        }
        bool played = false;
        for (std::size_t i = 0; i < s.players[0].hand.size(); ++i) {
          const Command command =
              Command::PlayCard(0, static_cast<int>(i), target);
          if (battle->Validate(command) == RejectReason::kNone) {
            battle->Execute(command);
            played = true;
            break;
          }
        }
        if (!played) {
          battle->Execute(Command::EndTurn(0));
        }
        ++commands;
      }
      EXPECT_TRUE(battle->IsOver());
    }
  }
}

TEST(Signature_TrialDrawsSixAndEachVersionCanBePlayed) {
  std::set<std::string> cards;
  std::set<std::string> relics;
  for (const auto& role : Content().character_ids()) {
    const auto setup = Content().SignatureTrial(role);
    EXPECT_EQ(setup.deck_ids.size(), 6u);
    EXPECT_EQ(setup.relic_ids.size(), 4u);
    auto trial = Content().CreateBattle({setup}, {MoonCarp::kId}, 42);
    trial->Start();
    const auto state = trial->Snapshot();
    EXPECT_EQ(state.players[0].hand.size(), 6u);
    EXPECT_EQ(state.players[0].relics.size(), 4u);
    for (const auto& id : setup.relic_ids) {
      if (id == OldBookmark::kId) continue;
      EXPECT_EQ(Content().CreateRelic(id)->owner_id(), role);
      EXPECT_TRUE(relics.insert(id).second);
    }
    for (const auto& id : setup.deck_ids) {
      EXPECT_TRUE(cards.insert(id).second);
      const auto& base = Content().cards().Get(id);
      for (const auto& version : {id, base.upgrade_id()}) {
        const auto& card = Content().cards().Get(version);
        EXPECT_EQ(card.traits().signature, Content().CreateCharacter(role)->name());
        auto battle = ContentBattle(role, {version}, {}, {MoonCarp::kId});
        const int target = card.target_type() == TargetType::kSingleEnemy
                               ? 0 : kNoTarget;
        EXPECT_EQ(Play(*battle, version, target), RejectReason::kNone);
        EXPECT_EQ(battle->Snapshot().players[0].exhaust_pile_size,
                  card.traits().exhaust ? 1 : 0);
      }
    }
  }
  EXPECT_EQ(Content().cards().Get("seal_copy").Description(),
            std::string("按字帖连续补 2 笔"));
  EXPECT_EQ(cards.size(), 24u);
  EXPECT_EQ(relics.size(), 12u);
}

TEST(Signature_GuardRetainsBlockDrawsAndStrikesOnlyOnce) {
  auto battle = ContentBattle(Inkguard::kId,
      {"paper_press", "paper_press", "paper_press", "paper_press",
       "paper_press", "paper_press"},
      {TortoiseStone::kId, CloudClasp::kId}, {MoonCarp::kId});
  Play(*battle, "paper_press");
  Play(*battle, "paper_press");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hand.size(), 6u);
  EXPECT_EQ(battle->Snapshot().players[0].block, 4);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);

  auto echo = ContentBattle(Inkguard::kId,
      {"guard_armor", "guard_iron", "guard_iron"}, {EchoStone::kId},
      {MoonCarp::kId});
  Play(*echo, "guard_armor");
  Play(*echo, "guard_iron", 0);
  Play(*echo, "guard_iron", 0);
  EXPECT_EQ(CountEvents(*echo, EventType::kRelicTriggered), 1);
  EXPECT_EQ(CountEvents(*echo, EventType::kDamage), 3);
}

TEST(Signature_PoisonBonusAppliesToFirstTargetOnly) {
  auto battle = ContentBattle(Blightscribe::kId,
      {"blight_hundred", "corrode"}, {CeladonCup::kId, JadeMortar::kId},
      {MoonCarp::kId, PaperWraith::kId});
  Play(*battle, "blight_hundred");
  const auto state = battle->Snapshot();
  EXPECT_EQ(state.enemies[0].poison, state.enemies[1].poison + 2);
  Play(*battle, "corrode", 1);
  EXPECT_EQ(battle->Snapshot().enemies[1].poison, state.enemies[1].poison + 3);
  EndTurn(*battle);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 2);
}

TEST(Signature_LastPoisonStackTriggersPouch) {
  // 木桩 13 生命。双牙打 4，点刺对中毒目标打 8，最后一层毒击杀。
  PlayerSetup setup;
  setup.character_id = Blightscribe::kId;
  setup.deck_ids = {"blight_fang", "needle"};
  setup.relic_ids = {AntidotePouch::kId};
  setup.hp = 20;
  auto battle = SoloBattle(Content().CreatePlayer(setup), Dummy(13));
  Play(*battle, "blight_fang", 0);
  Play(*battle, "needle", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 1);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 21);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
}

TEST(Signature_LanternCountsEarlierCardsAndTriggersOnFourAndFive) {
  auto battle = ContentBattle(LanternKeeper::kId,
      {"lamp_kindle", "lamp_kindle", "lamp_veil", "paper_press", "paper_press"},
      {LampShade::kId, EverlastingWick::kId, NightFlint::kId}, {MoonCarp::kId});
  Play(*battle, "lamp_kindle");
  Play(*battle, "lamp_kindle");
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 1);
  const int before = battle->Snapshot().players[0].block;
  Play(*battle, "lamp_veil");
  EXPECT_EQ(battle->Snapshot().players[0].block, before + 9);
  Play(*battle, "paper_press");
  EXPECT_EQ(battle->Snapshot().players[0].block, before + 17);
  Play(*battle, "paper_press");
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, MoonCarp::kMaxHp - 5);
  EXPECT_EQ(CountEvents(*battle, EventType::kRelicTriggered), 3);
}

}  // namespace
