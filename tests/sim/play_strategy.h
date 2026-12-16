// 只供单人模拟使用。根据玩家当前可见的手牌和预告评分，不读取下一张牌。
#ifndef TESTS_SIM_PLAY_STRATEGY_H_
#define TESTS_SIM_PLAY_STRATEGY_H_

#include <algorithm>
#include <string>

#include "core/battle/battle.h"
#include "core/character/characters.h"
#include "core/enemy/enemies.h"

namespace simulation {
using namespace deckbuilder;

inline std::string BaseId(const std::string& id) {
  return id.substr(0, id.find('+'));
}

class PlayStrategy {
 public:
  explicit PlayStrategy(const BattleSnapshot& state)
      : player_(state.players.front()), book_(state.copybook) {
    int lowest = 0;
    for (std::size_t i = 0; i < state.enemies.size(); ++i) {
      const auto& enemy = state.enemies[i];
      if (!enemy.alive) continue;
      need_ += enemy.intent.damage * enemy.intent.hits;
      if (target_ < 0 || enemy.hp + enemy.block < lowest) {
        target_ = static_cast<int>(i);
        lowest = enemy.hp + enemy.block;
        poison_ = enemy.poison;
      }
      ++living_;
      if (enemy.id == MoonCarp::kId && enemy.intent.type == IntentType::kSpecial)
        charging_ = true;
    }
    need_ -= player_.block;
    low_ = lowest;
    lantern_ = player_.character_id == LanternKeeper::kId &&
               LanternKeeper::IsLanternTurn(state.turn_number) &&
               player_.cards_played < LanternKeeper::kLightAt;
  }

  Command Choose(const Battle& battle) const {
    for (std::size_t i = 0; i < player_.items.size(); ++i) {
      const auto& item = player_.items[i];
      if ((item.id == "pill_life" && player_.hp + 12 > player_.max_hp) ||
          (item.id == "pill_ink" && need_ < 6) ||
          (item.id == "pill_daze" && need_ < 8) ||
          (item.id == "pill_clear" && player_.hand.size() > 3)) continue;
      auto cmd = Command::UseItem(0, static_cast<int>(i), Target(item.target_type));
      if (battle.Validate(cmd) == RejectReason::kNone) return cmd;
    }
    Command best = Command::EndTurn(0);
    int high = 0;
    for (std::size_t i = 0; i < player_.hand.size(); ++i) {
      const auto& card = player_.hand[i];
      auto cmd = Command::PlayCard(0, static_cast<int>(i), Target(card.target_type));
      if (battle.Validate(cmd) != RejectReason::kNone) continue;
      const int score = Score(card);
      if (score > high) {
        high = score;
        best = cmd;
      }
    }
    return best;
  }

  int Target(TargetType type) const {
    return type == TargetType::kSingleEnemy ? target_ : kNoTarget;
  }

  int Score(const CardSnapshot& card) const {
    const std::string id = BaseId(card.id);
    // 一回合已打满一手时，不再反复洗回零费抽牌，优先把能量用在攻击上。
    if (player_.cards_played >= static_cast<int>(Deck::kMaxHandSize) &&
        card.cost == 0 && card.type != CardType::kAttack) return -1;
    int score = card.type == CardType::kAttack ? 9 : 6;
    if (id == "paper_press" || id == "sidestep" || id == "shield_ally" ||
        id == "grind_ink" || id == "ink_screen" || id == "cover_ally" ||
        id == "one_heart") score = need_ > 0 ? 16 : 1;
    if (id == "bronze_wall") score = need_ >= 10 ? 18 : (need_ > 5 ? 12 : 1);
    if (id == "guard_strike") score = player_.block > 5 ? 19 : -2;
    if (id == "refill_ink" && player_.hp < player_.max_hp) score = 25;
    if (id == "corrode" || id == "venom_edge") score = 14;
    if (id == "veil") score = need_ > 0 ? 19 : 1;
    if (id == "miasma" || id == "deep_rot") score = 22;
    if (id == "suffuse") score = living_ > 1 ? 18 : 4;
    if (id == "twin_needle" || id == "flying_white") score = 14;
    if (id == "detonate" && low_ > poison_ * 2 + 2) score = -3;
    if (id == "catalyze" && poison_ < 2) return -1;
    if (id == "guard_iron" || id == "guard_cliff") score = need_ > 0 ? 15 : 8;
    if (id == "guard_rebound") score = player_.block >= 5 ? 19 : 7;
    if (id == "guard_armor" || id == "guard_ridge" || id == "seal_border" ||
        id == "seal_mirror" || id == "lamp_veil") score = need_ > 0 ? 16 : 2;
    if (id == "guard_mountain") score = need_ > 6 ? 18 : 8;
    if (id == "blight_heart" || id == "blight_fang") score = 15;
    if (id == "blight_dew") score = need_ > 0 ? 19 : 12;
    if (id == "blight_hundred" || id == "blight_abyss") score = 21;
    if (id == "blight_mist" && (poison_ == 0 || living_ < 2)) score = 1;
    if (id == "seal_cut") score = player_.block >= 5 ? 18 : 1;
    if (id == "seal_copy" || id == "seal_stamp" || id == "seal_weight") score = 11;
    if (id == "lamp_kindle" || id == "lamp_oil") score = 16;
    if (card.cost == 0) score += 14;
    if (low_ <= 5 && card.type == CardType::kAttack && id != "guard_strike")
      score += 16;

    // 连打牌尽量后出，只有最后一点能量时不要继续等。成字与击杀优先。
    const int played = player_.cards_played;
    if ((id == "lamp_spark" || id == "linked_stroke" ||
         id == "lamp_ember" || id == "lamp_city") && low_ > 5) {
      if (player_.energy > card.cost && played < 3) score -= 4;
      else score += played;
    }
    if (book_.active && static_cast<std::size_t>(book_.progress) <
                            book_.current.strokes.size() &&
        (card.stroke == book_.current.strokes[book_.progress] || id == "trace_copy"))
      score += 10;

    // 衔月要出满四张，续灯前要出满三张。先用低费牌和抽牌找机会。
    const bool interrupt = charging_ && played < MoonCarp::kBreakAt;
    if (interrupt || lantern_) {
      if (card.cost > 1 && player_.energy == card.cost && low_ > 5 &&
          played + 1 < (interrupt ? MoonCarp::kBreakAt : LanternKeeper::kLightAt))
        score = std::max(1, score - 12);
      if (card.cost == 0 || id == "pass_ink") score += 6;
      if (interrupt && (id == "grind_ink" || id == "return_stroke" ||
                        id == "trace_copy")) score += 6;
    }
    return score;
  }

 private:
  const PlayerSnapshot& player_;
  const CopybookSnapshot& book_;
  int target_ = -1;
  int low_ = 0;
  int need_ = 0;
  int living_ = 0;
  int poison_ = 0;
  bool charging_ = false;
  bool lantern_ = false;
};

}  // namespace simulation

#endif  // TESTS_SIM_PLAY_STRATEGY_H_
