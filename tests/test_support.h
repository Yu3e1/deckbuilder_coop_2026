// 测试专用的角色、敌人、遗物和搭建战斗的小工具。
// 正式内容（砚卫、纸魅、旧书签等）还没写的时候，核心规则也能先测。
#ifndef TESTS_TEST_SUPPORT_H_
#define TESTS_TEST_SUPPORT_H_

#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/battle/battle.h"
#include "core/battle/battle_context.h"
#include "core/card/card.h"
#include "core/character/player_character.h"
#include "core/effect/effects.h"
#include "core/enemy/enemy.h"
#include "core/relic/relic.h"

namespace test {

using namespace deckbuilder;  // NOLINT: 只在测试代码里使用。

// 没有专属机制的普通角色。
class PlainHero : public PlayerCharacter {
 public:
  explicit PlainHero(std::string name = "勇者", int max_hp = 50)
      : PlayerCharacter("plain_hero", std::move(name), max_hp) {}
  std::vector<std::string> StarterDeckIds() const override { return {}; }
  std::vector<std::string> RewardPoolIds() const override { return {}; }
  std::string MechanicDescription() const override { return ""; }
};

// 用固定的半盾规则单独测试基类的虚函数调用，不依赖正式角色的数值。
class HalfBlockHero : public PlainHero {
 public:
  HalfBlockHero() : PlainHero("守卫", 50) {}

 protected:
  int BlockRetainedAtTurnStart() const override { return block() / 2; }
};

// 每回合都用同一个意图的敌人。
class FixedEnemy : public Enemy {
 public:
  FixedEnemy(std::string name, int max_hp, Intent intent)
      : Enemy("fixed_enemy", std::move(name), max_hp),
        fixed_intent_(std::move(intent)) {}

 protected:
  Intent ChooseIntent(const BattleContext& /*ctx*/) override {
    return fixed_intent_;
  }

 private:
  Intent fixed_intent_;
};

// 生命不低于一半时攻击，低于一半时改为防御并蓄力：
// 用来测试「根据战斗状态改变意图」。
class CowardEnemy : public Enemy {
 public:
  CowardEnemy() : Enemy("coward", "胆小鬼", 20) {}

 protected:
  Intent ChooseIntent(const BattleContext& /*ctx*/) override {
    Intent intent;
    if (hp() * 2 < max_hp()) {
      intent.type = IntentType::kBuff;
      intent.name = "蜷缩";
      intent.block = 8;
      intent.strength = 2;
    } else {
      intent.type = IntentType::kAttack;
      intent.name = "啃咬";
      intent.damage = 5;
    }
    return intent;
  }
};

inline Intent AttackIntent(int damage, PlayerIndex target = 0, int hits = 1) {
  Intent intent;
  intent.type = IntentType::kAttack;
  intent.name = "攻击";
  intent.damage = damage;
  intent.hits = hits;
  intent.target_player = target;
  return intent;
}

inline Intent IdleIntent() {
  Intent intent;
  intent.type = IntentType::kDefend;
  intent.name = "发呆";
  return intent;
}

// 把每次触发记到一个共享的列表里，用来检查触发时机和先后顺序。
class RecordingRelic : public Relic {
 public:
  RecordingRelic(std::string name, std::vector<std::string>* record)
      : Relic(name, name, ""), record_(record) {}

  void OnBattleStart(BattleContext& ctx, PlayerCharacter& owner) override {
    ctx.NoteRelicTriggered(owner, name());
    record_->push_back(name() + ":battle_start:hand=" +
                       std::to_string(owner.deck().hand().size()));
  }
  void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                    const Card& card, Enemy* /*enemy_target*/) override {
    ctx.NoteRelicTriggered(owner, name());
    record_->push_back(name() + ":card:" + card.id());
  }
  void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner) override {
    ctx.NoteRelicTriggered(owner, name());
    record_->push_back(name() + ":turn_end:hand=" +
                       std::to_string(owner.deck().hand().size()));
  }

 private:
  std::vector<std::string>* record_;
};

// 用一个或两个效果快速拼一张牌。
inline std::unique_ptr<const Card> MakeCard(
    const std::string& id, int cost, TargetType target_type,
    std::unique_ptr<Effect> first, std::unique_ptr<Effect> second = nullptr) {
  std::vector<std::unique_ptr<Effect>> effects;
  effects.push_back(std::move(first));
  if (second != nullptr) {
    effects.push_back(std::move(second));
  }
  return std::unique_ptr<const Card>(new Card(id, id, cost, CardType::kAttack,
                                              target_type, std::move(effects)));
}

// 测试用牌库。id 就是牌名，数值写在 id 里方便阅读。
inline const CardLibrary& TestCards() {
  static const CardLibrary* library = [] {
    auto* cards = new CardLibrary();
    cards->Add(MakeCard("strike6", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(6))));
    cards->Add(MakeCard("heavy14", 2, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(14))));
    cards->Add(MakeCard("double3", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(3, 2))));
    cards->Add(MakeCard("sweep4", 1, TargetType::kAllEnemies,
                        std::unique_ptr<Effect>(new DamageAllEffect(4))));
    cards->Add(MakeCard("block5", 1, TargetType::kSelf,
                        std::unique_ptr<Effect>(new BlockEffect(5))));
    cards->Add(MakeCard("bash", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageFromBlockEffect())));
    cards->Add(MakeCard("poison4", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new PoisonEffect(4))));
    cards->Add(MakeCard("poison_all3", 2, TargetType::kAllEnemies,
                        std::unique_ptr<Effect>(new PoisonAllEffect(3))));
    cards->Add(MakeCard("catalyst", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new MultiplyPoisonEffect(2))));
    cards->Add(
        MakeCard("detonate", 1, TargetType::kSingleEnemy,
                 std::unique_ptr<Effect>(new ConsumePoisonForDamageEffect(2))));
    cards->Add(MakeCard(
        "siphon", 1, TargetType::kSingleEnemy,
        std::unique_ptr<Effect>(new ConsumePoisonForBlockEffect(3, 3))));
    cards->Add(MakeCard("draw2", 0, TargetType::kNone,
                        std::unique_ptr<Effect>(new DrawEffect(2))));
    cards->Add(MakeCard("guard_ally7", 1, TargetType::kAlly,
                        std::unique_ptr<Effect>(new TargetBlockEffect(7))));
    cards->Add(MakeCard(
        "hold", 1, TargetType::kSelf,
        std::unique_ptr<Effect>(new GainStatusEffect(
            StatusType::kRetainBlock, 1, "下个回合开始时护盾全部保留"))));
    cards->Add(MakeCard("venom_strike", 1, TargetType::kSingleEnemy,
                        std::unique_ptr<Effect>(new DamageEffect(3)),
                        std::unique_ptr<Effect>(new PoisonEffect(3))));
    return cards;
  }();
  return *library;
}

inline std::unique_ptr<PlayerCharacter> WithDeck(
    std::unique_ptr<PlayerCharacter> hero,
    const std::vector<std::string>& card_ids) {
  hero->SetDeck(TestCards().Resolve(card_ids));
  return hero;
}

inline std::unique_ptr<PlayerCharacter> Hero(
    const std::vector<std::string>& card_ids, const std::string& name = "勇者",
    int max_hp = 50) {
  return WithDeck(std::unique_ptr<PlayerCharacter>(new PlainHero(name, max_hp)),
                  card_ids);
}

inline std::unique_ptr<Enemy> Dummy(int max_hp, Intent intent = IdleIntent(),
                                    const std::string& name = "木桩") {
  return std::unique_ptr<Enemy>(new FixedEnemy(name, max_hp, intent));
}

// 一名玩家、一个敌人的战斗，已经 Start。
inline std::unique_ptr<Battle> SoloBattle(std::unique_ptr<PlayerCharacter> hero,
                                          std::unique_ptr<Enemy> enemy,
                                          std::uint32_t seed = 1) {
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  players.push_back(std::move(hero));
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(std::move(enemy));
  std::unique_ptr<Battle> battle(
      new Battle(std::move(players), std::move(enemies), seed));
  battle->Start();
  return battle;
}

// 某张牌在玩家手牌里的下标，没有时返回 -1。
inline int HandIndex(const Battle& battle, const std::string& card_id,
                     PlayerIndex player = 0) {
  const BattleSnapshot snapshot = battle.Snapshot();
  const auto& hand = snapshot.players[static_cast<std::size_t>(player)].hand;
  for (std::size_t i = 0; i < hand.size(); ++i) {
    if (hand[i].id == card_id) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

// 打出手里的某张牌，返回被拒绝的原因（kNone 表示成功）。
inline RejectReason Play(Battle& battle, const std::string& card_id,
                         int target = kNoTarget, PlayerIndex player = 0) {
  return battle
      .Execute(
          Command::PlayCard(player, HandIndex(battle, card_id, player), target))
      .reason;
}

inline RejectReason EndTurn(Battle& battle, PlayerIndex player = 0) {
  return battle.Execute(Command::EndTurn(player)).reason;
}

// 日志里某种事件出现的次数。
inline int CountEvents(const Battle& battle, EventType type) {
  int count = 0;
  for (const BattleEvent& event : battle.log().events()) {
    if (event.type == type) {
      ++count;
    }
  }
  return count;
}

// 整份日志的文字，用来比较两场战斗是否完全一样。
inline std::string LogText(const Battle& battle) {
  std::ostringstream os;
  for (const BattleEvent& event : battle.log().events()) {
    os << event << "\n";
  }
  return os.str();
}

}  // namespace test

#endif  // TESTS_TEST_SUPPORT_H_
