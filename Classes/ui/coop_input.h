#ifndef CLASSES_UI_COOP_INPUT_H_
#define CLASSES_UI_COOP_INPUT_H_

#include <cstddef>
#include <string>

#include "core/battle/battle_event.h"
#include "core/battle/battle_snapshot.h"
#include "core/battle/command.h"
#include "core/card/deck.h"
#include "net/message.h"

namespace deckbuilder {

// 队友选角、准备时，本人的按钮仍然有效。换玩法、增减成员时要重新确认。
inline bool SameLobbyChoices(const LobbyState& before, const LobbyState& after,
                             std::size_t me) {
  if (me >= before.slots.size() || before.encounter_id != after.encounter_id)
    return false;
  for (std::size_t i = 0; i < before.slots.size(); ++i) {
    if (before.slots[i].connected != after.slots[i].connected) return false;
  }
  const auto& a = before.slots[me];
  const auto& b = after.slots[me];
  return a.connected && a.character_id == b.character_id && a.ready == b.ready;
}

// 在按下和松开之间收到新的战斗快照时，核对本人仍在操作同一手牌。
inline bool SameBattleChoices(const BattleSnapshot& before,
                              const BattleSnapshot& after, std::size_t me) {
  if (before.phase != BattlePhase::kPlayerTurn || after.phase != before.phase ||
      before.turn_number != after.turn_number ||
      me >= before.players.size() || me >= after.players.size()) return false;
  const auto& a = before.players[me];
  const auto& b = after.players[me];
  if (!a.alive || !b.alive || a.ended_turn || b.ended_turn ||
      a.energy != b.energy || a.passed_card != b.passed_card ||
      a.cards_played != b.cards_played || a.character_id != b.character_id ||
      a.hand.size() != b.hand.size() || a.items.size() != b.items.size())
    return false;
  for (std::size_t i = 0; i < a.hand.size(); ++i) {
    const auto& x = a.hand[i];
    const auto& y = b.hand[i];
    if (x.id != y.id || x.upgraded != y.upgraded || x.passed_by != y.passed_by ||
        x.cost != y.cost || x.playable != y.playable ||
        x.target_type != y.target_type) return false;
  }
  for (std::size_t i = 0; i < a.items.size(); ++i) {
    if (a.items[i].id != b.items[i].id) return false;
  }
  return true;
}

// 按下时只有一名目标，松开时仍是同一名，才允许自动选定。
// 例如按住攻击牌时队友击败了其中一个敌人，不能替玩家攻击另一个。
class AimOptions {
 public:
  AimOptions(const BattleSnapshot& view, std::size_t me, TargetType type) {
    if (type == TargetType::kSingleEnemy) {
      for (std::size_t i = 0; i < view.enemies.size(); ++i) {
        if (view.enemies[i].alive) Add(i);
      }
    } else if (type == TargetType::kAlly) {
      for (std::size_t i = 0; i < view.players.size(); ++i) {
        if (i != me && view.players[i].alive) Add(i);
      }
    }
  }

  int only_target() const { return count_ == 1 ? target_ : kNoTarget; }

  bool empty() const { return count_ == 0; }

  bool needs_choice(int shown_target) const {
    return count_ > 1 || (count_ == 1 && target_ != shown_target);
  }

 private:
  void Add(std::size_t index) {
    ++count_;
    target_ = static_cast<int>(index);
  }

  int count_ = 0;
  int target_ = kNoTarget;
};

inline bool DimHandCard(const CardSnapshot& card, int energy, bool passing) {
  // 递牌不扣自己的能量，废牌也能转交。退出递牌后再按自己的费用着色。
  return !passing && (!card.playable || card.cost < 0 || card.cost > energy);
}

inline std::string PassHint(const PlayerSnapshot& me, int selected,
                            const std::string& receiver = "") {
  if (selected >= 0 && static_cast<std::size_t>(selected) < me.hand.size()) {
    const auto& card = me.hand[static_cast<std::size_t>(selected)];
    if (!receiver.empty()) {
      return "点击" + receiver + "，递出【" + card.name + "】（右键取消）";
    }
    return "把【" + card.name + "】递给谁？点一名队友（右键取消）";
  }
  if (me.pass_skill.empty()) return "选一张牌递给队友，不耗能量（右键取消）";
  return "递牌 · " + me.pass_skill + "　选牌不耗能量，队友打出后" +
         me.pass_effect;
}

// 常驻信息只保留一行。递牌时优先解释能否接牌，受援次数由接牌者记录。
inline std::string AllyCaption(const PlayerSnapshot& player,
                               const std::string& seat, bool passing) {
  const std::string who = seat.empty() ? "队友" : seat;
  if (!player.alive) return who + " · 已倒下";
  if (player.ended_turn) return who + " · 已结束";
  if (passing && player.hand.size() >= Deck::kMaxHandSize) return who + " · 手牌满";
  return who + " " + std::to_string(player.hand.size()) + "张 " +
         (player.assist_used ? "已受援" : "可受援");
}

// 能量不足与已经受援都不禁止递牌。这里给出建议，规则仍由战斗类判断。
inline std::string PassAdvice(const CardSnapshot& card,
                              const PlayerSnapshot& receiver) {
  if (!card.playable) return "此牌无法打出";
  if (receiver.energy < card.cost) return "对方暂时付不起费用";
  if (receiver.assist_used) return "本回合已受援，仍可接牌";
  return "";
}

inline std::string CoopNotice(const BattleEvent& event,
                              const std::string& local) {
  if (event.type == EventType::kCardPassed) {
    if (event.target == local) return event.source + " 递给你【" + event.detail + "】";
    if (event.source == local) return "已将【" + event.detail + "】递给 " + event.target;
  }
  if (event.type == EventType::kAssist &&
      (event.target == local || event.source == local)) {
    const auto target = event.target == local ? "你" : event.target;
    return event.detail + " 生效 · " + target + " 获得援助";
  }
  if (event.type == EventType::kTurnEnd && event.source != local)
    return event.source + " 已结束回合";
  return "";
}

// 只判断当前画面能选谁。真正的递牌仍由 Battle::ValidatePass 检查和结算。
class PassOptions {
 public:
  PassOptions(const BattleSnapshot& snapshot, std::size_t me) {
    for (std::size_t i = 0; i < snapshot.players.size(); ++i) {
      if (i == me) continue;
      const auto reason = Check(snapshot.players[i]);
      if (reason == RejectReason::kNone) {
        ++count_;
        only_ = static_cast<int>(i);
      } else if (reason == RejectReason::kTeammateHandFull) {
        full_ = true;
      } else if (reason == RejectReason::kTeammateTurnEnded) {
        ended_ = true;
      }
    }
  }

  static RejectReason Check(const PlayerSnapshot& player) {
    if (!player.alive) return RejectReason::kNoTeammate;
    if (player.ended_turn) return RejectReason::kTeammateTurnEnded;
    if (player.hand.size() >= Deck::kMaxHandSize)
      return RejectReason::kTeammateHandFull;
    return RejectReason::kNone;
  }

  int count() const { return count_; }
  int only_target() const { return count_ == 1 ? only_ : kNoTarget; }

  const char* label() const {
    if (count_ > 0) return "递牌";
    if (full_ && ended_) return "无人可接牌";
    if (full_) return "队友手牌已满";
    if (ended_) return "队友已结束";
    return "无人可接牌";
  }

 private:
  int count_ = 0;
  int only_ = kNoTarget;
  bool full_ = false;
  bool ended_ = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_COOP_INPUT_H_
