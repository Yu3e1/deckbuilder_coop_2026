// 回合流程、出牌校验、效果结算、遗物顺序、敌人意图的测试。
#include <stdexcept>

#include "core/battle/local_battle_controller.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

using namespace test;  // NOLINT

// ---------- 回合与出牌 ----------

TEST(Battle_StartDrawsFiveAndRefillsEnergy) {
  auto battle = SoloBattle(Hero({"strike6", "strike6", "strike6", "block5",
                                 "block5", "block5", "block5"}),
                           Dummy(30, AttackIntent(6)));
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(s.turn_number, 1);
  EXPECT_EQ(s.players[0].hand.size(), 5u);
  EXPECT_EQ(s.players[0].draw_pile_size, 2);
  EXPECT_EQ(s.players[0].energy, 3);
  // 玩家行动前就能看到敌人的意图。
  EXPECT_EQ(s.enemies[0].intent.damage, 6);
  EXPECT_EQ(s.enemies[0].intent.name, std::string("攻击"));
}

TEST(Battle_PlayCardSpendsEnergyAndDiscards) {
  auto battle = SoloBattle(Hero({"strike6", "block5"}), Dummy(30));
  EXPECT_EQ(Play(*battle, "strike6", 0), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].energy, 2);
  EXPECT_EQ(s.players[0].hand.size(), 1u);
  EXPECT_EQ(s.players[0].discard_pile_size, 1);
  EXPECT_EQ(s.enemies[0].hp, 24);
}

// 被拒绝的命令不能改变任何状态：比较前后的快照字段和日志长度。
void ExpectRejected(Battle& battle, const Command& command,
                    RejectReason expected) {
  const BattleSnapshot before = battle.Snapshot();
  const std::size_t log_size = battle.log().events().size();
  EXPECT_EQ(battle.Execute(command).reason, expected);
  const BattleSnapshot after = battle.Snapshot();
  EXPECT_EQ(after.players[0].energy, before.players[0].energy);
  EXPECT_EQ(after.players[0].hand.size(), before.players[0].hand.size());
  EXPECT_EQ(after.players[0].discard_pile_size,
            before.players[0].discard_pile_size);
  EXPECT_EQ(after.enemies[0].hp, before.enemies[0].hp);
  EXPECT_EQ(battle.log().events().size(), log_size);
}

TEST(Battle_RejectsWhenNotEnoughEnergy) {
  auto battle = SoloBattle(Hero({"heavy14", "heavy14"}), Dummy(60));
  EXPECT_EQ(Play(*battle, "heavy14", 0), RejectReason::kNone);  // 剩 1 点
  ExpectRejected(*battle, Command::PlayCard(0, 0, 0),
                 RejectReason::kNotEnoughEnergy);
}

TEST(Battle_RejectsCardNotInHand) {
  auto battle = SoloBattle(Hero({"strike6"}), Dummy(30));
  ExpectRejected(*battle, Command::PlayCard(0, 1, 0),
                 RejectReason::kCardNotInHand);
  ExpectRejected(*battle, Command::PlayCard(0, -1, 0),
                 RejectReason::kCardNotInHand);
}

TEST(Battle_RejectsInvalidTarget) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Hero({"strike6", "strike6", "block5"}));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(5));
  enemies.push_back(Dummy(30));
  Battle battle(std::move(players), std::move(enemies), 1);
  battle.Start();

  ExpectRejected(battle, Command::PlayCard(0, HandIndex(battle, "strike6")),
                 RejectReason::kInvalidTarget);  // 没选目标
  ExpectRejected(battle, Command::PlayCard(0, HandIndex(battle, "strike6"), 2),
                 RejectReason::kInvalidTarget);                // 下标越界
  EXPECT_EQ(Play(battle, "strike6", 0), RejectReason::kNone);  // 打死 0 号
  ExpectRejected(battle, Command::PlayCard(0, HandIndex(battle, "strike6"), 0),
                 RejectReason::kInvalidTarget);  // 目标已死亡
  // 不需要目标的牌，随便传什么目标都可以打出。
  EXPECT_EQ(Play(battle, "block5", 7), RejectReason::kNone);
}

TEST(Battle_RejectsUnknownPlayer) {
  auto battle = SoloBattle(Hero({"strike6"}), Dummy(30));
  ExpectRejected(*battle, Command::PlayCard(1, 0, 0),
                 RejectReason::kNotYourTurn);
  ExpectRejected(*battle, Command::EndTurn(-1), RejectReason::kNotYourTurn);
}

TEST(Battle_RejectsEverythingAfterBattleOver) {
  auto battle = SoloBattle(Hero({"strike6", "strike6"}), Dummy(6));
  EXPECT_EQ(Play(*battle, "strike6", 0), RejectReason::kNone);
  EXPECT_EQ(battle->phase(), BattlePhase::kVictory);
  ExpectRejected(*battle, Command::PlayCard(0, 0, 0),
                 RejectReason::kBattleOver);
  ExpectRejected(*battle, Command::EndTurn(0), RejectReason::kBattleOver);
}

TEST(Battle_EndTurnRunsEnemyThenStartsNextTurn) {
  auto battle = SoloBattle(Hero({"strike6", "block5", "block5"}),
                           Dummy(30, AttackIntent(8)));
  EXPECT_EQ(Play(*battle, "block5"), RejectReason::kNone);
  EXPECT_EQ(EndTurn(*battle), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(s.turn_number, 2);
  EXPECT_EQ(s.players[0].hp, 47);    // 8 伤害，5 被护盾挡住
  EXPECT_EQ(s.players[0].block, 0);  // 自己回合开始时护盾清除
  EXPECT_EQ(s.players[0].energy, 3);
  EXPECT_EQ(s.players[0].hand.size(), 3u);  // 弃牌堆洗回后重新抽满
  EXPECT_EQ(CountEvents(*battle, EventType::kDeckShuffled), 1);
}

TEST(Battle_BlockLastsThroughWholeEnemyTurn) {
  // 敌人打两段 4 点，5 点护盾先挡第一段的 4，再挡第二段的 1。
  auto battle = SoloBattle(Hero({"block5"}), Dummy(30, AttackIntent(4, 0, 2)));
  Play(*battle, "block5");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 47);
}

TEST(Battle_SubclassHookRetainsHalfBlock) {
  auto battle =
      SoloBattle(WithDeck(std::unique_ptr<PlayerCharacter>(new HalfBlockHero()),
                          {"block5", "block5"}),
                 Dummy(30));
  Play(*battle, "block5");
  Play(*battle, "block5");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].block, 5);  // 10 的一半
}

TEST(Battle_HoldCardRetainsAllBlockOnce) {
  auto battle = SoloBattle(Hero({"block5", "hold"}), Dummy(30));
  Play(*battle, "block5");
  Play(*battle, "hold");
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].block, 5);
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].block, 0);
}

TEST(Battle_DefeatWhenPlayerDies) {
  auto battle =
      SoloBattle(Hero({"block5"}, "勇者", 10), Dummy(30, AttackIntent(10)));
  EndTurn(*battle);
  EXPECT_EQ(battle->phase(), BattlePhase::kDefeat);
  EXPECT_TRUE(battle->IsOver());
  EXPECT_EQ(battle->log().events().back().type, EventType::kBattleEnd);
}

TEST(Battle_PlayedCardIsNotReshuffledIntoItsOwnDraw) {
  // 牌组只有 draw2 和一张 strike6。打出 draw2 时两个牌堆都是空的，
  // 正在结算的 draw2 不能被洗回来再抽到。
  auto battle = SoloBattle(Hero({"draw2", "strike6"}), Dummy(30));
  EXPECT_EQ(Play(*battle, "draw2"), RejectReason::kNone);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.players[0].hand.size(), 1u);
  EXPECT_EQ(s.players[0].hand[0].id, std::string("strike6"));
  EXPECT_EQ(s.players[0].discard_pile_size, 1);
}

// ---------- 效果结算 ----------

TEST(Effect_MultiHitResolvesBlockPerHit) {
  // 敌人先获得护盾 4：第一段 3 全被挡，第二段 3 中 1 被挡。
  Intent defend = IdleIntent();
  defend.block = 4;
  auto battle = SoloBattle(Hero({"double3"}), Dummy(30, defend));
  EndTurn(*battle);  // 敌人获得 4 护盾
  Play(*battle, "double3", 0);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].block, 0);
  EXPECT_EQ(s.enemies[0].hp, 28);
}

TEST(Effect_EnemyBlockClearsAtItsOwnTurnStart) {
  Intent defend = IdleIntent();
  defend.block = 4;
  auto battle = SoloBattle(Hero({"block5"}), Dummy(30, defend));
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().enemies[0].block, 4);  // 玩家回合内一直在
  EndTurn(*battle);
  // 敌人回合开始清零，然后又获得 4。
  EXPECT_EQ(battle->Snapshot().enemies[0].block, 4);
  EXPECT_EQ(CountEvents(*battle, EventType::kBlockCleared), 1);
}

TEST(Effect_PoisonStacksTicksDecaysAndBypassesBlock) {
  Intent defend = IdleIntent();
  defend.block = 10;
  auto battle =
      SoloBattle(Hero({"poison4", "poison4", "block5"}), Dummy(30, defend));
  Play(*battle, "poison4", 0);
  Play(*battle, "poison4", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 8);  // 层数相加
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 30);     // 施加时不掉血
  EndTurn(*battle);
  // 敌人回合开始：受到 8 点伤害，层数变 7；随后行动获得 10 护盾。
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 22);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 7);
  EXPECT_EQ(battle->Snapshot().enemies[0].block, 10);
  EndTurn(*battle);
  // 中毒在清护盾之前结算：此时敌人身上还有 10 点护盾，照样掉 7 点生命。
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 15);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 6);
  // 日志顺序：中毒结算在前，清除护盾在后。
  int last_tick = 0;
  int last_clear = 0;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kPoisonTick) last_tick = event.sequence;
    if (event.type == EventType::kBlockCleared) last_clear = event.sequence;
  }
  EXPECT_TRUE(last_tick > 0);
  EXPECT_TRUE(last_tick < last_clear);
}

TEST(Effect_PoisonCanKillAndEndBattle) {
  auto battle = SoloBattle(Hero({"poison4"}), Dummy(4, AttackIntent(50)));
  Play(*battle, "poison4", 0);
  EndTurn(*battle);
  // 敌人在自己回合开始时被毒死，来不及攻击。
  EXPECT_EQ(battle->phase(), BattlePhase::kVictory);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 50);
}

TEST(Effect_ConsumePoisonForDamage) {
  auto battle =
      SoloBattle(Hero({"poison4", "catalyst", "detonate"}), Dummy(40));
  Play(*battle, "poison4", 0);
  Play(*battle, "catalyst", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 8);
  Play(*battle, "detonate", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 24);  // 8 层 × 2
}

TEST(Effect_ConsumePoisonForBlockIsCapped) {
  auto battle = SoloBattle(Hero({"poison4", "siphon", "siphon"}), Dummy(40));
  Play(*battle, "poison4", 0);
  Play(*battle, "siphon", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 1);  // 最多消耗 3 层
  EXPECT_EQ(battle->Snapshot().players[0].block, 9);
  Play(*battle, "siphon", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].poison, 0);
  EXPECT_EQ(battle->Snapshot().players[0].block, 12);  // 只剩 1 层可消耗
}

TEST(Effect_ConsumeWithoutPoisonStillCostsTheCard) {
  auto battle = SoloBattle(Hero({"detonate"}), Dummy(40));
  EXPECT_EQ(Play(*battle, "detonate", 0), RejectReason::kNone);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 40);
  EXPECT_EQ(battle->Snapshot().players[0].energy, 2);
}

TEST(Effect_DamageFromBlockKeepsBlock) {
  auto battle = SoloBattle(Hero({"block5", "block5", "bash"}), Dummy(40));
  Play(*battle, "block5");
  Play(*battle, "block5");
  Play(*battle, "bash", 0);
  EXPECT_EQ(battle->Snapshot().enemies[0].hp, 30);
  EXPECT_EQ(battle->Snapshot().players[0].block, 10);
}

TEST(Effect_AreaEffectsHitAllLivingEnemies) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Hero({"sweep4", "poison_all3"}));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(4, IdleIntent(), "甲"));
  enemies.push_back(Dummy(20, IdleIntent(), "乙"));
  Battle battle(std::move(players), std::move(enemies), 1);
  battle.Start();
  Play(battle, "sweep4");
  EXPECT_FALSE(battle.Snapshot().enemies[0].alive);
  EXPECT_EQ(battle.Snapshot().enemies[1].hp, 16);
  Play(battle, "poison_all3");
  EXPECT_EQ(battle.Snapshot().enemies[0].poison, 0);  // 死亡单位不再中毒
  EXPECT_EQ(battle.Snapshot().enemies[1].poison, 3);
}

TEST(Effect_LaterEffectsSkipDeadTarget) {
  // venom_strike = 3 伤害 + 3 中毒。伤害打死目标后，中毒效果跳过。
  auto battle = SoloBattle(Hero({"venom_strike"}), Dummy(3));
  Play(*battle, "venom_strike", 0);
  EXPECT_EQ(battle->phase(), BattlePhase::kVictory);
  EXPECT_EQ(CountEvents(*battle, EventType::kPoisonApplied), 0);
}

// ---------- 遗物 ----------

std::unique_ptr<PlayerCharacter> HeroWithRelics(
    const std::vector<std::string>& card_ids,
    const std::vector<std::string>& relic_names,
    std::vector<std::string>* record, const std::string& hero_name = "勇者") {
  std::unique_ptr<PlayerCharacter> hero = Hero(card_ids, hero_name);
  for (const std::string& name : relic_names) {
    hero->AddRelic(std::unique_ptr<Relic>(new RecordingRelic(name, record)));
  }
  return hero;
}

TEST(Relic_TriggersInAcquisitionOrderAtAllThreeTimings) {
  std::vector<std::string> record;
  auto battle = SoloBattle(
      HeroWithRelics({"strike6", "block5"}, {"先得", "后得"}, &record),
      Dummy(30));
  // 战斗开始钩子在第一次抽牌之前：手牌还是 0 张。
  EXPECT_EQ(record.size(), 2u);
  EXPECT_EQ(record[0], std::string("先得:battle_start:hand=0"));
  EXPECT_EQ(record[1], std::string("后得:battle_start:hand=0"));

  Play(*battle, "strike6", 0);
  EXPECT_EQ(record.size(), 4u);
  EXPECT_EQ(record[2], std::string("先得:card:strike6"));
  EXPECT_EQ(record[3], std::string("后得:card:strike6"));

  // 回合结束钩子在弃手牌之前：还能看到剩下的 1 张手牌。
  EndTurn(*battle);
  EXPECT_EQ(record[4], std::string("先得:turn_end:hand=1"));
  EXPECT_EQ(record[5], std::string("后得:turn_end:hand=1"));
}

TEST(Relic_CardEffectResolvesBeforeRelics) {
  std::vector<std::string> record;
  auto battle =
      SoloBattle(HeroWithRelics({"strike6"}, {"印章"}, &record), Dummy(30));
  Play(*battle, "strike6", 0);
  // 日志顺序：打出牌 → 伤害 → 遗物触发。
  int played = 0;
  int damage = 0;
  int relic = 0;
  for (const BattleEvent& event : battle->log().events()) {
    if (event.type == EventType::kCardPlayed) played = event.sequence;
    if (event.type == EventType::kDamage) damage = event.sequence;
    if (event.type == EventType::kRelicTriggered && event.sequence > played &&
        played > 0) {
      relic = event.sequence;
    }
  }
  EXPECT_TRUE(played > 0);
  EXPECT_TRUE(played < damage);
  EXPECT_TRUE(damage < relic);
}

// ---------- 敌人意图 ----------

TEST(Enemy_IntentChangesWithBattleState) {
  auto battle = SoloBattle(Hero({"strike6", "strike6", "block5"}),
                           std::unique_ptr<Enemy>(new CowardEnemy()));
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("啃咬"));
  Play(*battle, "strike6", 0);
  Play(*battle, "strike6", 0);  // 20 → 8，低于一半
  // 意图已经锁定：本回合仍然显示并执行「啃咬」。
  EXPECT_EQ(battle->Snapshot().enemies[0].intent.name, std::string("啃咬"));
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 45);
  // 行动之后重新决定：生命低于一半，改为「蜷缩」。
  const Intent next = battle->Snapshot().enemies[0].intent;
  EXPECT_EQ(next.name, std::string("蜷缩"));
  EXPECT_EQ(next.type, IntentType::kBuff);
  EXPECT_EQ(next.block, 8);
}

// 第一次行动蓄力 3，之后每回合攻击 5。
class ChargingEnemy : public Enemy {
 public:
  ChargingEnemy() : Enemy("charger", "蓄力怪", 30) {}

 protected:
  Intent ChooseIntent(const BattleContext& /*ctx*/) override {
    Intent intent;
    if (actions_taken() == 0) {
      intent.type = IntentType::kBuff;
      intent.name = "蓄力";
      intent.strength = 3;
    } else {
      intent.name = "重击";
      intent.damage = 5;
    }
    return intent;
  }
};

TEST(Enemy_StrengthIsShownAndDealt) {
  auto battle =
      SoloBattle(Hero({"block5"}), std::unique_ptr<Enemy>(new ChargingEnemy()));
  EndTurn(*battle);
  const BattleSnapshot s = battle->Snapshot();
  EXPECT_EQ(s.enemies[0].strength, 3);
  EXPECT_EQ(s.enemies[0].intent.damage, 8);  // 显示的就是实际会打的数值
  EndTurn(*battle);
  EXPECT_EQ(battle->Snapshot().players[0].hp, 42);
}

// ---------- 日志、可复现性、控制器 ----------

TEST(Log_SequenceIsStrictlyIncreasing) {
  auto battle = SoloBattle(Hero({"strike6", "poison4", "block5"}),
                           Dummy(30, AttackIntent(3)));
  Play(*battle, "poison4", 0);
  Play(*battle, "strike6", 0);
  EndTurn(*battle);
  int previous = 0;
  for (const BattleEvent& event : battle->log().events()) {
    EXPECT_EQ(event.sequence, previous + 1);
    previous = event.sequence;
  }
  EXPECT_EQ(battle->log().last_sequence(), previous);
  EXPECT_EQ(battle->log().EventsAfter(previous - 2).size(), 2u);
}

TEST(Log_FormatsReadableLines) {
  auto battle = SoloBattle(Hero({"strike6"}), Dummy(30));
  Play(*battle, "strike6", 0);
  const std::string text = LogText(*battle);
  EXPECT_TRUE(text.find("勇者 打出【strike6】（1 费），目标 木桩") !=
              std::string::npos);
  EXPECT_TRUE(text.find("勇者 对 木桩 造成 6 点伤害") != std::string::npos);
}

std::string PlayScriptedBattle(std::uint32_t seed) {
  auto battle =
      SoloBattle(Hero({"strike6", "strike6", "strike6", "block5", "block5",
                       "block5", "poison4", "heavy14", "draw2", "sweep4"}),
                 Dummy(60, AttackIntent(7)), seed);
  for (int turn = 0; turn < 4 && !battle->IsOver(); ++turn) {
    // 每回合从左到右把能打的牌都打掉。
    bool played = true;
    while (played && !battle->IsOver()) {
      played = false;
      const std::size_t hand = battle->Snapshot().players[0].hand.size();
      for (std::size_t i = 0; i < hand; ++i) {
        const Command command = Command::PlayCard(0, static_cast<int>(i), 0);
        if (battle->Execute(command).ok()) {
          played = true;
          break;
        }
      }
    }
    EndTurn(*battle);
  }
  return LogText(*battle);
}

TEST(Battle_SameSeedAndCommandsGiveSameLog) {
  EXPECT_EQ(PlayScriptedBattle(7), PlayScriptedBattle(7));
  EXPECT_TRUE(PlayScriptedBattle(7) != PlayScriptedBattle(8));
}

class RecordingObserver : public BattleObserver {
 public:
  void OnBattleEvent(const BattleEvent& event) override {
    sequences.push_back(event.sequence);
  }
  void OnSnapshot(const BattleSnapshot& snapshot) override {
    ++snapshots;
    last_enemy_hp = snapshot.enemies[0].hp;
  }
  void OnCommandRejected(RejectReason reason) override {
    rejections.push_back(reason);
  }

  std::vector<int> sequences;
  std::vector<RejectReason> rejections;
  int snapshots = 0;
  int last_enemy_hp = 0;
};

TEST(LocalController_ForwardsEventsSnapshotsAndRejections) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(Hero({"strike6", "heavy14", "heavy14"}));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(40));
  LocalBattleController controller(std::unique_ptr<Battle>(
      new Battle(std::move(players), std::move(enemies), 1)));
  RecordingObserver observer;
  controller.set_observer(&observer);

  controller.Start();
  EXPECT_EQ(observer.snapshots, 1);
  EXPECT_FALSE(observer.sequences.empty());
  EXPECT_EQ(observer.sequences.front(), 1);

  const std::size_t events_before = observer.sequences.size();
  controller.Submit(Command::PlayCard(0, 0, 5));  // 目标不存在
  EXPECT_EQ(observer.rejections.size(), 1u);
  EXPECT_EQ(observer.rejections[0], RejectReason::kInvalidTarget);
  EXPECT_EQ(observer.sequences.size(), events_before);
  EXPECT_EQ(observer.snapshots, 1);

  controller.Submit(Command::PlayCard(0, 0, 0));
  EXPECT_EQ(observer.snapshots, 2);
  EXPECT_TRUE(observer.sequences.size() > events_before);
  EXPECT_TRUE(observer.last_enemy_hp < 40);
  EXPECT_EQ(controller.snapshot().enemies[0].hp, observer.last_enemy_hp);
  // 事件按序号连续送达，没有重复也没有遗漏。
  for (std::size_t i = 0; i < observer.sequences.size(); ++i) {
    EXPECT_EQ(observer.sequences[i], static_cast<int>(i) + 1);
  }
}

TEST(Battle_ConstructorRejectsBadSetup) {
  std::vector<std::unique_ptr<PlayerCharacter>> no_players;
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(10));
  EXPECT_THROW(Battle(std::move(no_players), std::move(enemies), 1),
               std::invalid_argument);
}

}  // namespace
