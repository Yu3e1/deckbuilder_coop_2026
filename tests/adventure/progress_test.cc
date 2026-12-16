// 冒险里跨战斗的几样东西的测试：墨丸、难度阶梯、存档读档、战绩。
// 规则以 docs/design.md 1.7、1.8 为准。
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "adventure/adventure_run.h"
#include "adventure/chapters.h"
#include "adventure/difficulty.h"
#include "adventure/run_records.h"
#include "adventure/run_save.h"
#include "adventure/text_fields.h"
#include "core/card/card_definitions.h"
#include "core/content/game_content.h"
#include "core/item/item_definitions.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

using Ids = std::vector<std::string>;

const GameContent& Content() { return GameContent::Instance(); }

bool Mentions(const std::string& text, const std::string& word) {
  return text.find(word) != std::string::npos;
}

std::unique_ptr<AdventureRun> NewRun(
    std::uint32_t seed, int difficulty = 0,
    const std::string& character = "inkguard") {
  return std::unique_ptr<AdventureRun>(new AdventureRun(
      Content(), GenerateCampaign(seed), character, seed, difficulty));
}

// 一场打赢的战斗的最终快照：剩 hp 点生命，身上还剩 items 这几颗墨丸。
BattleSnapshot Won(int hp, const Ids& items = {}) {
  BattleSnapshot snapshot;
  snapshot.phase = BattlePhase::kVictory;
  snapshot.players.resize(1);
  snapshot.players[0].hp = hp;
  for (const std::string& id : items) {
    ItemSnapshot item;
    item.id = id;
    snapshot.players[0].items.push_back(item);
  }
  return snapshot;
}

// 不真打，按固定的做法把一局往前推一步：战斗直接算赢（墨丸原样带回），
// 其它节点都选第一个选项。
void Step(AdventureRun& run) {
  switch (run.phase()) {
    case RunPhase::kChoosingNode:
      run.EnterNode(run.AvailableNodeIds()[0]);
      break;
    case RunPhase::kInBattle:
      run.CompleteBattle(Won(run.state().hp(), run.state().item_ids()));
      break;
    case RunPhase::kChoosingRelic:
      run.ChooseRelic(0);
      break;
    case RunPhase::kChoosingReward:
      run.ChooseReward(0);
      break;
    case RunPhase::kResting:
      run.RestHeal();
      break;
    case RunPhase::kInEvent: {
      std::size_t option = 0;
      while (!run.CanChooseEventOption(option)) {
        ++option;
      }
      run.ChooseEventOption(option);
      break;
    }
    case RunPhase::kInShop:
      run.LeaveShop();
      break;
    case RunPhase::kVictory:
    case RunPhase::kDefeat:
      break;
  }
}

// 往前推，直到回到地图上并且已经走过 nodes 个节点（或者这一局结束）。
void AdvanceTo(AdventureRun& run, std::size_t nodes) {
  int guard = 0;
  while (!run.IsOver() && guard++ < 1000 &&
         !(run.phase() == RunPhase::kChoosingNode &&
           (run.chapter_index() > 0 || run.path().size() >= nodes))) {
    Step(run);
  }
}

// 一局现在的全部状态写成一段文字，用来比较两局是不是一模一样。
std::string Describe(const AdventureRun& run) {
  std::string text = std::to_string(static_cast<int>(run.phase())) + "|" +
                     std::to_string(run.chapter_index()) + "|" +
                     std::to_string(run.state().hp()) + "/" +
                     std::to_string(run.state().max_hp()) + "|" +
                     std::to_string(run.state().gold()) + "|" +
                     std::to_string(run.battles_won()) + "|";
  for (const Ids* list :
       {&run.path(), &run.state().deck_ids(), &run.state().relic_ids(),
        &run.state().item_ids(), &run.relic_choices(), &run.reward_choices()}) {
    for (const std::string& id : *list) {
      text += id + ",";
    }
    text += "|";
  }
  for (const ShopItem& item : run.shop().cards) {
    text += item.id + ",";
  }
  for (const ShopItem& item : run.shop().items) {
    text += item.id + ",";
  }
  if (run.current_event() != nullptr) {
    text += "|" + run.current_event()->id();
  }
  return text;
}

// 两份快照里玩家的手牌是不是同样的几张、同样的顺序。
bool SameHand(const BattleSnapshot& a, const BattleSnapshot& b) {
  const std::vector<CardSnapshot>& first = a.players[0].hand;
  const std::vector<CardSnapshot>& second = b.players[0].hand;
  if (first.size() != second.size()) {
    return false;
  }
  for (std::size_t i = 0; i < first.size(); ++i) {
    if (first[i].id != second[i].id) {
      return false;
    }
  }
  return true;
}

// ---- 墨丸 ----

TEST(BuildPath_SaveRestoresPreferenceAndOldSaveUsesFreeChoice) {
  auto run = NewRun(2027);
  const auto old = EncodeRunSave(run->Save());
  EXPECT_FALSE(Mentions(old, "build="));
  RunSave loaded;
  EXPECT_TRUE(DecodeRunSave(old, &loaded));
  EXPECT_EQ(loaded.build_index, 0u);
  EXPECT_FALSE(DecodeRunSave(old + "build=-1\n", &loaded));
  EXPECT_FALSE(DecodeRunSave(old + "build=3\n", &loaded));
  EXPECT_FALSE(DecodeRunSave(old + "build=1\nbuild=2\n", &loaded));
  Step(*run);
  Step(*run);
  EXPECT_TRUE(run->SelectBuildPath(2));
  EXPECT_TRUE(run->ChooseReward(2));
  EXPECT_TRUE(DecodeRunSave(EncodeRunSave(run->Save()), &loaded));
  EXPECT_EQ(loaded.build_index, 2u);
  auto restored = AdventureRun::Restore(Content(), GenerateCampaign(2027), loaded);
  EXPECT_TRUE(restored != nullptr);
  EXPECT_EQ(restored->build_index(), 2u);
  for (int i = 0; i < 100 && !run->IsOver(); ++i) {
    EXPECT_EQ(restored->build_index(), 2u);
    EXPECT_TRUE(restored->phase() == run->phase());
    EXPECT_TRUE(restored->reward_choices() == run->reward_choices());
    if (!run->reward_choices().empty()) {
      EXPECT_TRUE(restored->build_path().Count(restored->reward_choices()) > 0);
    }
    Step(*run);
    Step(*restored);
  }
  EXPECT_TRUE(restored->IsOver());
  loaded.build_index = 3;
  EXPECT_TRUE(AdventureRun::Restore(Content(), GenerateCampaign(2027), loaded) ==
              nullptr);
}

TEST(RunItems_StartWithOneAndCarryAtMostThree) {
  RunState state(Content(), "inkguard");
  EXPECT_TRUE(state.item_ids().empty());
  EXPECT_TRUE(state.AddItem("pill_ink"));
  EXPECT_TRUE(state.AddItem("pill_ink"));
  EXPECT_TRUE(state.AddItem("pill_life"));
  EXPECT_TRUE(state.ItemsFull());
  EXPECT_FALSE(state.AddItem("pill_clear"));
  EXPECT_EQ(state.item_ids().size(), kMaxItems);
  EXPECT_EQ(state.ToPlayerSetup().item_ids.size(), kMaxItems);
  state.set_item_ids({"a", "b", "c", "d"});
  EXPECT_EQ(state.item_ids().size(), kMaxItems);

  // 新开的一局带着一颗续命丸。
  auto run = NewRun(3);
  EXPECT_EQ(run->state().item_ids().size(), 1u);
  EXPECT_EQ(run->state().item_ids()[0],
            std::string(AdventureRun::kStartingItemId));
}

TEST(RunItems_BattleStartsWithThemAndUsedOnesAreGone) {
  auto run = NewRun(3);
  run->EnterNode(run->AvailableNodeIds()[0]);
  auto battle = run->CreateBattle();
  battle->Start();
  EXPECT_EQ(battle->Snapshot().players[0].items.size(), 1u);
  EXPECT_TRUE(battle->Execute(Command::UseItem(0, 0)).ok());

  // 用战斗真实的结束状态结算：把敌人打光太慢，这里直接改成胜利快照，
  // 只留下「墨丸已经用掉」这一点。
  BattleSnapshot result = battle->Snapshot();
  result.phase = BattlePhase::kVictory;
  EXPECT_TRUE(run->CompleteBattle(result));
  // 用掉的没有了；这场战斗可能又掉了一颗，但不会多于一颗。
  EXPECT_TRUE(run->state().item_ids().size() <= 1u);
}

TEST(RunItems_EliteAndBossAlwaysDropNormalBattlesSometimes) {
  int normal_battles = 0;
  int normal_drops = 0;
  int elite_battles = 0;
  for (std::uint32_t seed = 1; seed <= 30; ++seed) {
    auto run = NewRun(seed);
    int guard = 0;
    while (!run->IsOver() && guard++ < 400) {
      if (run->phase() != RunPhase::kInBattle) {
        Step(*run);
        continue;
      }
      const MapNode& node = *run->current_node();
      const bool final_boss = node.next_ids().empty() &&
                              run->chapter_index() + 1 == run->chapter_count();
      // 每场战斗前把墨丸清空，这样掉没掉一眼就能看出来。
      run->CompleteBattle(Won(run->state().hp()));
      const bool dropped = run->state().item_ids().size() == 1u;
      EXPECT_TRUE(run->state().item_ids().size() <= 1u);
      if (final_boss) {
        continue;  // 通关了，不再给东西。
      }
      if (node.type() == NodeType::kBattle) {
        ++normal_battles;
        normal_drops += dropped ? 1 : 0;
      } else {
        ++elite_battles;
        EXPECT_TRUE(dropped);
        EXPECT_TRUE(Mentions(run->last_message(), "捡到墨丸"));
      }
    }
  }
  EXPECT_TRUE(elite_battles >= 30);
  // 普通战斗大约三成五会掉：不要求精确，但不能从来不掉或者每场都掉。
  EXPECT_TRUE(normal_drops * 100 >= normal_battles * 20);
  EXPECT_TRUE(normal_drops * 100 <= normal_battles * 50);
}

TEST(RunItems_FullBagLeavesTheDropBehind) {
  for (std::uint32_t seed = 1; seed <= 40; ++seed) {
    auto run = NewRun(seed);
    int guard = 0;
    while (!run->IsOver() && guard++ < 200) {
      if (run->phase() == RunPhase::kInBattle &&
          run->current_node()->type() == NodeType::kElite) {
        const Ids full = {"pill_ink", "pill_ink", "pill_ink"};
        run->CompleteBattle(Won(run->state().hp(), full));
        EXPECT_TRUE(run->state().item_ids() == full);
        EXPECT_TRUE(Mentions(run->last_message(), "墨丸已经带满"));
        return;
      }
      Step(*run);
    }
  }
  EXPECT_TRUE(false);  // 40 个种子里一场精英战都没遇到，测试本身有问题。
}

// 走到第一间墨坊。找不到时返回空指针。
std::unique_ptr<AdventureRun> RunInShop() {
  for (std::uint32_t seed = 1; seed <= 60; ++seed) {
    auto run = NewRun(seed);
    int guard = 0;
    while (!run->IsOver() && guard++ < 300) {
      if (run->phase() == RunPhase::kInShop) {
        return run;
      }
      // 每一步都挑墨坊走；没有就走第一条路。
      if (run->phase() == RunPhase::kChoosingNode) {
        const Ids nodes = run->AvailableNodeIds();
        std::string pick = nodes[0];
        for (const std::string& id : nodes) {
          if (run->map().Get(id).type() == NodeType::kShop) {
            pick = id;
          }
        }
        run->EnterNode(pick);
      } else {
        Step(*run);
      }
    }
  }
  return nullptr;
}

TEST(RunItems_ShopSellsTwoDifferentPills) {
  auto run = RunInShop();
  EXPECT_TRUE(run != nullptr);
  if (run == nullptr) {
    return;
  }
  const ShopStock& shop = run->shop();
  EXPECT_EQ(shop.items.size(), AdventureRun::kShopItems);
  EXPECT_TRUE(shop.items[0].id != shop.items[1].id);
  for (const ShopItem& item : shop.items) {
    EXPECT_TRUE(Content().items().Contains(item.id));
    EXPECT_EQ(item.price, AdventureRun::kItemPrice);
  }

  const int gold = run->state().gold();
  const std::size_t carried = run->state().item_ids().size();
  if (gold >= AdventureRun::kItemPrice && carried < kMaxItems) {
    EXPECT_TRUE(run->BuyItem(0));
    EXPECT_EQ(run->state().gold(), gold - AdventureRun::kItemPrice);
    EXPECT_EQ(run->state().item_ids().size(), carried + 1);
    EXPECT_EQ(run->state().item_ids().back(), shop.items[0].id);
    EXPECT_FALSE(run->BuyItem(0));  // 已经卖掉了
  }
  EXPECT_FALSE(run->BuyItem(9));  // 下标越界
  EXPECT_EQ(run->phase(), RunPhase::kInShop);
}

TEST(RunState_RaisedMaxHpCarriesIntoBattle) {
  // 奇遇加过生命上限之后，战斗里的上限和生命也要跟着变，不能被截回
  // 角色本来的上限。
  RunState state(Content(), "inkguard");
  const int base = state.max_hp();
  state.IncreaseMaxHp(5);
  EXPECT_EQ(state.hp(), base + 5);
  auto battle =
      Content().CreateBattle({state.ToPlayerSetup()}, {"paper_wraith"}, 3);
  EXPECT_EQ(battle->Snapshot().players[0].max_hp, base + 5);
  EXPECT_EQ(battle->Snapshot().players[0].hp, base + 5);

  state.set_hp(20);
  auto hurt =
      Content().CreateBattle({state.ToPlayerSetup()}, {"paper_wraith"}, 3);
  EXPECT_EQ(hurt->Snapshot().players[0].max_hp, base + 5);
  EXPECT_EQ(hurt->Snapshot().players[0].hp, 20);
}

// ---- 难度阶梯 ----

TEST(Difficulty_EachLevelAddsOneRule) {
  EXPECT_EQ(RulesFor(0).enemy_hp_percent, 100);
  EXPECT_EQ(RulesFor(0).battle_gold_percent, 100);
  EXPECT_EQ(RulesFor(0).chapter_heal_percent,
            AdventureRun::kChapterHealPercent);
  EXPECT_EQ(RulesFor(0).elite_strength, 0);
  EXPECT_EQ(RulesFor(0).starting_blot_pages, 0);

  EXPECT_EQ(RulesFor(1).enemy_hp_percent, 115);
  EXPECT_EQ(RulesFor(1).battle_gold_percent, 100);
  EXPECT_EQ(RulesFor(2).battle_gold_percent, 75);
  EXPECT_EQ(RulesFor(2).chapter_heal_percent, 40);
  EXPECT_EQ(RulesFor(3).chapter_heal_percent, 20);
  EXPECT_EQ(RulesFor(3).elite_strength, 0);
  EXPECT_EQ(RulesFor(4).elite_strength, 2);
  EXPECT_EQ(RulesFor(4).starting_blot_pages, 0);
  EXPECT_EQ(RulesFor(5).starting_blot_pages, 1);
  // 高一级包含低一级的全部规则。
  EXPECT_EQ(RulesFor(5).enemy_hp_percent, 115);
  EXPECT_EQ(RulesFor(5).battle_gold_percent, 75);

  // 超出范围的截到范围内。
  EXPECT_EQ(ClampDifficulty(-3), 0);
  EXPECT_EQ(ClampDifficulty(99), kMaxDifficulty);
  EXPECT_EQ(RulesFor(99).starting_blot_pages, 1);

  for (int level = 0; level <= kMaxDifficulty; ++level) {
    EXPECT_EQ(DifficultyRuleTexts(level).size(),
              static_cast<std::size_t>(level));
  }
  EXPECT_TRUE(Mentions(DifficultyRuleText(1), "15%"));
  EXPECT_EQ(DifficultyName(3), std::string("墨重 3"));
}

TEST(Difficulty_ChangesBattlesGoldAndStartingDeck) {
  const std::uint32_t seed = 21;
  auto easy = NewRun(seed, 0);
  auto hard = NewRun(seed, 5);
  EXPECT_EQ(easy->difficulty(), 0);
  EXPECT_EQ(hard->difficulty(), 5);
  // 5 级：开局牌组多一张污页。
  EXPECT_EQ(hard->state().deck_ids().size(),
            easy->state().deck_ids().size() + 1);
  EXPECT_EQ(hard->state().deck_ids().back(), std::string(kBlotPageId));

  // 同一个种子，地图一样，第一场战斗的敌人一样，只是生命多 15%。
  easy->EnterNode(easy->AvailableNodeIds()[0]);
  hard->EnterNode(hard->AvailableNodeIds()[0]);
  const BattleSnapshot easy_battle = easy->CreateBattle()->Snapshot();
  const BattleSnapshot hard_battle = hard->CreateBattle()->Snapshot();
  EXPECT_EQ(easy_battle.enemies.size(), hard_battle.enemies.size());
  for (std::size_t i = 0; i < easy_battle.enemies.size(); ++i) {
    EXPECT_EQ(hard_battle.enemies[i].max_hp,
              easy_battle.enemies[i].max_hp * 115 / 100);
    // 普通战斗的敌人不带蓄力。
    EXPECT_EQ(hard_battle.enemies[i].strength, 0);
  }

  // 墨锭少四分之一（向下取整）。
  easy->CompleteBattle(Won(50));
  hard->CompleteBattle(Won(50));
  EXPECT_TRUE(easy->state().gold() > 0);
  EXPECT_EQ(hard->state().gold(), easy->state().gold() * 75 / 100);
}

TEST(Difficulty_ElitesAndBossesStartWithStrengthFromLevelFour) {
  int checked = 0;
  for (std::uint32_t seed = 1; seed <= 20 && checked < 4; ++seed) {
    auto run = NewRun(seed, 4);
    int guard = 0;
    while (!run->IsOver() && guard++ < 300 && run->chapter_index() == 0) {
      if (run->phase() == RunPhase::kInBattle) {
        const NodeType type = run->current_node()->type();
        const BattleSnapshot s = run->CreateBattle()->Snapshot();
        for (const EnemySnapshot& enemy : s.enemies) {
          EXPECT_EQ(enemy.strength, type == NodeType::kBattle ? 0 : 2);
        }
        checked += type == NodeType::kBattle ? 0 : 1;
      }
      Step(*run);
    }
  }
  EXPECT_TRUE(checked >= 4);
}

TEST(Difficulty_LevelThreeHealsLessBetweenChapters) {
  for (const int level : {0, 3}) {
    auto run = NewRun(8, level);
    int guard = 0;
    int hp_before = 0;
    while (!run->IsOver() && guard++ < 400 && run->chapter_index() == 0) {
      if (run->phase() == RunPhase::kInBattle) {
        run->CompleteBattle(Won(10, run->state().item_ids()));  // 每场只剩 10
        hp_before = 10;
        continue;
      }
      if (run->phase() == RunPhase::kResting) {
        run->RestUpgrade(run->UpgradableCardIndices()[0]);  // 不回血
        continue;
      }
      Step(*run);
    }
    EXPECT_EQ(run->chapter_index(), 1u);
    const int expected =
        hp_before + run->state().max_hp() * (level == 0 ? 40 : 20) / 100;
    // 打完首领后挑的遗物、选的牌都不改生命，所以进第二章时的生命正好是
    // 10 加上回复的那一部分（奇遇在首领之前，已经被每场战斗重置成 10）。
    EXPECT_EQ(run->state().hp(), expected);
  }
}

// ---- 存档 ----

TEST(Save_TextRoundTripKeepsEveryField) {
  RunSave save;
  save.seed = 123456789;
  save.character_id = "blightscribe";
  save.difficulty = 3;
  save.chapter_index = 1;
  save.path = {"c2_n1", "c2_n4"};
  save.hp = 37;
  save.max_hp = 70;
  save.gold = 145;
  save.deck_ids = {"needle", "needle+", "sidestep"};
  save.relic_ids = {"old_bookmark"};
  save.item_ids = {"pill_ink", "pill_life"};
  save.rng_draws = 42;
  save.seen_event_ids = {"a", "b"};
  save.battles_won = 9;

  const std::string text = EncodeRunSave(save);
  RunSave loaded;
  EXPECT_TRUE(DecodeRunSave(text, &loaded));
  EXPECT_EQ(EncodeRunSave(loaded), text);
  EXPECT_EQ(loaded.seed, 123456789u);
  EXPECT_EQ(loaded.character_id, std::string("blightscribe"));
  EXPECT_EQ(loaded.chapter_index, 1u);
  EXPECT_EQ(loaded.deck_ids.size(), 3u);
  EXPECT_EQ(loaded.deck_ids[1], std::string("needle+"));
  EXPECT_EQ(loaded.rng_draws, 42u);

  // 空列表也能读回来；Windows 的换行也认。
  save.path.clear();
  save.relic_ids.clear();
  save.item_ids.clear();
  save.seen_event_ids.clear();
  std::string windows_text;
  for (const char c : EncodeRunSave(save)) {
    windows_text += c == '\n' ? std::string("\r\n") : std::string(1, c);
  }
  EXPECT_TRUE(DecodeRunSave(windows_text, &loaded));
  EXPECT_TRUE(loaded.path.empty());
  EXPECT_TRUE(loaded.item_ids.empty());
}

TEST(Save_BadTextIsRejectedAndLeavesTheOutputAlone) {
  RunSave good;
  good.character_id = "inkguard";
  good.hp = 10;
  good.max_hp = 10;
  good.deck_ids = {"brushstroke"};
  const std::string text = EncodeRunSave(good);

  RunSave out;
  out.gold = 777;
  const auto rejected = [&out](const std::string& bad) {
    return !DecodeRunSave(bad, &out) && out.gold == 777;
  };
  EXPECT_TRUE(rejected(""));
  EXPECT_TRUE(rejected("随便写的一段话"));
  EXPECT_TRUE(
      rejected("moyuan-run-save 2\n" + text.substr(text.find('\n') + 1)));
  // 少一项。
  std::string missing = text;
  missing.erase(
      missing.find("gold="),
      missing.find('\n', missing.find("gold=")) - missing.find("gold=") + 1);
  EXPECT_TRUE(rejected(missing));
  // 数字写坏、写成负数、写得太大。
  const auto with = [&text](const std::string& from, const std::string& to) {
    std::string changed = text;
    changed.replace(changed.find(from), from.size(), to);
    return changed;
  };
  EXPECT_TRUE(rejected(with("hp=10", "hp=abc")));
  EXPECT_TRUE(rejected(with("hp=10", "hp=-5")));
  EXPECT_TRUE(rejected(with("hp=10", "hp=99999999999999")));
  EXPECT_TRUE(rejected(with("deck=brushstroke", "deck=brushstroke,,x")));
  EXPECT_TRUE(rejected(text + "hp=3\n"));  // 同一项写了两遍
  EXPECT_TRUE(rejected(text + "没有等号的一行\n"));
}

TEST(Save_RebalancedCharactersKeepTheirSavedHpAndMaxHp) {
  for (const std::string& id : Ids{"blightscribe", "seal_carver"}) {
    auto fresh = NewRun(38, 0, id);
    EXPECT_EQ(fresh->state().max_hp(), 72);
    RunSave save = fresh->Save();
    save.hp = 37;
    save.max_hp = id == "blightscribe" ? 70 : 77;  // 旧版蚀师或提高过上限的刻印师。
    auto restored =
        AdventureRun::Restore(Content(), GenerateCampaign(save.seed), save);
    EXPECT_TRUE(restored != nullptr);
    if (!restored) continue;
    EXPECT_EQ(restored->state().hp(), 37);
    EXPECT_EQ(restored->state().max_hp(), save.max_hp);
    EXPECT_EQ(EncodeRunSave(restored->Save()), EncodeRunSave(save));
  }
}

TEST(Save_OnlyOnTheMap) {
  auto run = NewRun(5);
  EXPECT_TRUE(run->CanSave());
  run->EnterNode(run->AvailableNodeIds()[0]);
  EXPECT_FALSE(run->CanSave());
  EXPECT_THROW(run->Save(), std::logic_error);
}

TEST(Save_RestoredRunContinuesExactlyLikeTheOriginal) {
  // 各角色、几个种子、几种难度，各在不同的地方存一次档；读出来的那一局
  // 和原来那一局照同样的做法往下走，每一步的状态都必须一模一样（奖励牌、
  // 遗物、奇遇、墨坊货物都由随机数决定，所以这同时检查了随机数接得上）。
  int compared_steps = 0;
  for (const std::string& character : Content().character_ids()) {
    for (std::uint32_t seed = 2; seed <= 7; ++seed) {
      const int difficulty = static_cast<int>(seed % 6);
      const std::size_t stop_after = seed % 6;  // 走过几个节点后存档
      auto original = NewRun(seed, difficulty, character);
      AdvanceTo(*original, stop_after);
      if (original->IsOver()) {
        continue;
      }
      EXPECT_TRUE(original->CanSave());
      const std::string text = EncodeRunSave(original->Save());

      RunSave save;
      EXPECT_TRUE(DecodeRunSave(text, &save));
      auto restored =
          AdventureRun::Restore(Content(), GenerateCampaign(save.seed), save);
      EXPECT_TRUE(restored != nullptr);
      if (restored == nullptr) {
        continue;
      }
      EXPECT_EQ(restored->difficulty(), difficulty);
      EXPECT_EQ(restored->seed(), seed);
      EXPECT_EQ(Describe(*restored), Describe(*original));
      EXPECT_TRUE(restored->AvailableNodeIds() == original->AvailableNodeIds());
      // 读出来之后马上再存，内容不变。
      EXPECT_EQ(EncodeRunSave(restored->Save()), text);

      for (int step = 0; step < 60 && !original->IsOver(); ++step) {
        if (original->phase() == RunPhase::kInBattle) {
          // 两边的战斗用的是同一个洗牌种子：开局的手牌一样。
          auto a = original->CreateBattle();
          auto b = restored->CreateBattle();
          a->Start();
          b->Start();
          EXPECT_TRUE(SameHand(a->Snapshot(), b->Snapshot()));
          original->CompleteBattle(
              Won(original->state().hp(), original->state().item_ids()));
          restored->CompleteBattle(
              Won(restored->state().hp(), restored->state().item_ids()));
        } else {
          Step(*original);
          Step(*restored);
        }
        EXPECT_EQ(Describe(*restored), Describe(*original));
        ++compared_steps;
      }
    }
  }
  EXPECT_TRUE(compared_steps > 300);
}

TEST(Save_RestoreRejectsSavesThatDoNotFit) {
  auto run = NewRun(4, 2);
  AdvanceTo(*run, 3);
  const RunSave good = run->Save();
  const auto restores = [](const RunSave& save) {
    return AdventureRun::Restore(Content(), GenerateCampaign(save.seed),
                                 save) != nullptr;
  };
  EXPECT_TRUE(restores(good));

  RunSave bad = good;
  bad.character_id = "nobody";
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.deck_ids.push_back("no_such_card");
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.deck_ids.clear();
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.relic_ids.push_back("no_such_relic");
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.relic_ids.push_back(bad.relic_ids[0]);  // 遗物重复
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.item_ids = {"pill_ink", "pill_ink", "pill_ink", "pill_ink"};
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.item_ids = {"no_such_pill"};
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.hp = 0;
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.hp = bad.max_hp + 1;
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.chapter_index = 7;
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.path.push_back("no_such_node");
  EXPECT_FALSE(restores(bad));
  bad = good;
  std::swap(bad.path[0], bad.path[1]);  // 不是从起点出发的一条路
  EXPECT_FALSE(restores(bad));
  bad = good;
  bad.seen_event_ids.push_back("no_such_event");
  EXPECT_FALSE(restores(bad));
  // 种子不对：地图换了一张，走过的路对不上（节点 id 相同但连法不同时
  // 也可能碰巧对上，所以只要求「对得上就一定是合法的一局」）。
  bad = good;
  bad.seed = good.seed + 1;
  auto other =
      AdventureRun::Restore(Content(), GenerateCampaign(bad.seed), bad);
  if (other != nullptr) {
    EXPECT_FALSE(other->AvailableNodeIds().empty());
  }
}

// ---- 战绩 ----

RunOutcome Outcome(const std::string& character, int difficulty, bool won,
                   int battles) {
  RunOutcome outcome;
  outcome.character_id = character;
  outcome.difficulty = difficulty;
  outcome.won = won;
  outcome.battles_won = battles;
  return outcome;
}

TEST(Records_CountRunsWinsAndBestPerCharacter) {
  RunRecords records;
  EXPECT_EQ(records.total_runs(), 0);
  EXPECT_EQ(records.highest_unlocked_difficulty(), 0);
  EXPECT_EQ(records.RecordFor("inkguard").best_difficulty, -1);

  EXPECT_FALSE(records.Record(Outcome("inkguard", 0, false, 5)));
  EXPECT_TRUE(records.Record(Outcome("inkguard", 0, true, 14)));
  EXPECT_FALSE(records.Record(Outcome("blightscribe", 0, false, 9)));
  EXPECT_EQ(records.total_runs(), 3);
  EXPECT_EQ(records.total_wins(), 1);
  const CharacterRecord guard = records.RecordFor("inkguard");
  EXPECT_EQ(guard.runs, 2);
  EXPECT_EQ(guard.wins, 1);
  EXPECT_EQ(guard.best_difficulty, 0);
  EXPECT_EQ(guard.most_battles_won, 14);
  EXPECT_EQ(records.RecordFor("blightscribe").most_battles_won, 9);
  EXPECT_EQ(records.RecordFor("blightscribe").best_difficulty, -1);
  EXPECT_EQ(records.characters().size(), 2u);
}

TEST(Records_WinningTheHighestUnlockedLevelUnlocksTheNext) {
  RunRecords records;
  // 输了不解锁。
  EXPECT_FALSE(records.Record(Outcome("inkguard", 0, false, 3)));
  EXPECT_EQ(records.highest_unlocked_difficulty(), 0);
  // 赢了 0 级解锁 1 级；再赢一次 0 级不会再解锁。
  EXPECT_TRUE(records.Record(Outcome("inkguard", 0, true, 14)));
  EXPECT_EQ(records.highest_unlocked_difficulty(), 1);
  EXPECT_FALSE(records.Record(Outcome("blightscribe", 0, true, 14)));
  EXPECT_EQ(records.highest_unlocked_difficulty(), 1);
  // 一级一级往上，到顶为止。
  for (int level = 1; level <= kMaxDifficulty; ++level) {
    const bool unlocked = records.Record(Outcome("inkguard", level, true, 14));
    EXPECT_EQ(unlocked, level < kMaxDifficulty);
  }
  EXPECT_EQ(records.highest_unlocked_difficulty(), kMaxDifficulty);
  EXPECT_EQ(records.RecordFor("inkguard").best_difficulty, kMaxDifficulty);
}

TEST(Records_TextRoundTripAndBadTextRejected) {
  RunRecords records;
  records.Record(Outcome("inkguard", 0, true, 14));
  records.Record(Outcome("inkguard", 1, false, 6));
  records.Record(Outcome("blightscribe", 1, true, 15));
  const std::string text = records.Encode();

  RunRecords loaded;
  EXPECT_TRUE(RunRecords::Decode(text, &loaded));
  EXPECT_EQ(loaded.Encode(), text);
  EXPECT_EQ(loaded.total_runs(), 3);
  EXPECT_EQ(loaded.total_wins(), 2);
  EXPECT_EQ(loaded.highest_unlocked_difficulty(), 2);
  EXPECT_EQ(loaded.RecordFor("blightscribe").best_difficulty, 1);
  EXPECT_EQ(loaded.RecordFor("inkguard").best_difficulty, 0);

  // 空的战绩也能来回。
  RunRecords empty;
  EXPECT_TRUE(RunRecords::Decode(RunRecords().Encode(), &empty));
  EXPECT_EQ(empty.total_runs(), 0);

  RunRecords out;
  out.Record(Outcome("inkguard", 0, false, 1));
  EXPECT_FALSE(RunRecords::Decode("", &out));
  EXPECT_FALSE(RunRecords::Decode("moyuan-records 9\nunlocked=0\n", &out));
  std::string broken = text;
  broken.replace(broken.find("inkguard.wins=1"), 15, "inkguard.wins=9");
  EXPECT_FALSE(RunRecords::Decode(broken, &out));  // 赢的比玩的还多
  EXPECT_EQ(out.total_runs(), 1);                  // 没被改动
}

TEST(TextFields_ParsesAndValidates) {
  TextFields fields;
  EXPECT_TRUE(fields.Parse("head 1\na=5\nlist=x,y\nempty=\n\n", "head 1"));
  int number = 0;
  EXPECT_TRUE(fields.GetInt("a", 10, &number));
  EXPECT_EQ(number, 5);
  EXPECT_FALSE(fields.GetInt("a", 4, &number));  // 超过上限
  EXPECT_FALSE(fields.GetInt("missing", 10, &number));
  Ids list;
  EXPECT_TRUE(fields.GetList("list", &list));
  EXPECT_EQ(list.size(), 2u);
  EXPECT_TRUE(fields.GetList("empty", &list));
  EXPECT_TRUE(list.empty());
  EXPECT_FALSE(fields.Parse("other\na=5\n", "head 1"));
  EXPECT_FALSE(fields.Parse("head 1\n=5\n", "head 1"));
}

}  // namespace
