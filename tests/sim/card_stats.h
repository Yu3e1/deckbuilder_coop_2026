// 只记录模拟中的可见手牌和正式战斗日志，不修改战斗状态。
#ifndef TESTS_SIM_CARD_STATS_H_
#define TESTS_SIM_CARD_STATS_H_

#include <map>
#include <ostream>
#include <string>
#include "core/card/card_definitions.h"
#include "core/content/game_content.h"
#include "play_strategy.h"

namespace simulation {

struct CardTotals {
  int seen = 0;
  int used = 0;
  int plays = 0;
  int energy = 0;
  int damage = 0;
  int block = 0;
  int heal = 0;
  int poison = 0;
  int drawn = 0;
  int refund = 0;
  int glyphs = 0;
  int last_seen = -1;
  int last_used = -1;
};

class CardStats {
 public:
  CardStats() {
    const auto& content = GameContent::Instance();
    for (const auto& role : content.character_ids()) {
      auto hero = content.CreateCharacter(role);
      for (const auto& id : hero->StarterDeckIds()) cards_[id];
      for (const auto& id : content.RewardPoolFor(role)) cards_[id];
    }
    cards_[kBlotPageId];
    cards_[kInkStainId];
  }

  void BeginBattle() { ++battle_; }

  // 同一场中反复查看、抽到多张同名牌，都只记一次见过。
  void Observe(const PlayerSnapshot& player) {
    for (const auto& card : player.hand) {
      auto& totals = cards_.at(BaseId(card.id));
      if (totals.last_seen != battle_) {
        totals.last_seen = battle_;
        ++totals.seen;
      }
    }
  }

  // 同一条出牌命令内的即时总收益，包含成字、遗物和角色连带效果。
  // 敌方回合的中毒、持续增益等不倒推给某张牌。
  void Record(const CardSnapshot& card, const std::string& player,
              const BattleLog& log, std::size_t first) {
    auto& totals = cards_.at(BaseId(card.id));
    if (totals.last_used != battle_) {
      totals.last_used = battle_;
      ++totals.used;
    }
    ++totals.plays;
    totals.energy += card.cost;
    for (std::size_t i = first; i < log.events().size(); ++i) {
      const auto& event = log.events()[i];
      const bool self = event.target == player;
      switch (event.type) {
        case EventType::kDamage:
        case EventType::kPoisonTick:
          if (!self) totals.damage += event.value;
          break;
        case EventType::kBlockGained:
          if (self) totals.block += event.value;
          break;
        case EventType::kHealed:
          if (self) totals.heal += event.value;
          break;
        case EventType::kPoisonApplied:
          if (!self) totals.poison += event.value;
          break;
        case EventType::kCardsDrawn:
          if (event.source == player) totals.drawn += event.value;
          break;
        case EventType::kEnergyGained:
          if (self) totals.refund += event.value;
          break;
        case EventType::kGlyphCompleted:
          ++totals.glyphs;
          break;
        default: break;
      }
    }
  }

  const CardTotals& Get(const std::string& id) const { return cards_.at(id); }

  void Write(std::ostream& out) const {
    out << "id,name,seen_fights,used_fights,plays,energy,damage,block,heal,"
           "poison,drawn,refund,glyphs\n";
    for (const auto& entry : cards_) {
      const auto& t = entry.second;
      out << entry.first << ',' << GameContent::Instance().CardById(entry.first).name()
          << ',' << t.seen << ',' << t.used << ',' << t.plays << ',' << t.energy
          << ',' << t.damage << ',' << t.block << ',' << t.heal << ',' << t.poison
          << ',' << t.drawn << ',' << t.refund << ',' << t.glyphs << '\n';
    }
  }

 private:
  int battle_ = 0;
  std::map<std::string, CardTotals> cards_;
};

}  // namespace simulation

#endif  // TESTS_SIM_CARD_STATS_H_
