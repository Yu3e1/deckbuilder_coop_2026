#include "core/battle/battle_event.h"

#include <utility>

namespace deckbuilder {

std::ostream& operator<<(std::ostream& os, const BattleEvent& event) {
  os << '#' << event.sequence << ' ';
  switch (event.type) {
    case EventType::kBattleStart:
      os << "战斗开始";
      break;
    case EventType::kTurnStart:
      os << "—— 第 " << event.value << " 回合 · " << event.detail << " ——";
      break;
    case EventType::kCardPlayed:
      os << event.source << " 打出【" << event.detail << "】（" << event.value
         << " 费）";
      if (!event.target.empty()) {
        os << "，目标 " << event.target;
      }
      break;
    case EventType::kDamage:
      os << event.source << " 对 " << event.target << " 造成 " << event.value
         << " 点伤害";
      if (!event.detail.empty()) {
        os << "（" << event.detail << "）";
      }
      break;
    case EventType::kBlockGained:
      os << event.target << " 获得 " << event.value << " 点护盾";
      break;
    case EventType::kBlockCleared:
      os << event.target << " 的护盾在回合开始时清除，剩余 " << event.value;
      break;
    case EventType::kPoisonApplied:
      os << event.target << " 中毒 +" << event.value;
      break;
    case EventType::kPoisonTick:
      os << event.target << " 受到 " << event.value << " 点中毒伤害";
      break;
    case EventType::kPoisonConsumed:
      os << event.target << " 失去 " << event.value << " 层中毒";
      break;
    case EventType::kStatusApplied:
      os << event.target << " 获得 " << event.value << " 层" << event.detail;
      break;
    case EventType::kCardsDrawn:
      os << event.source << " 抽了 " << event.value << " 张牌";
      if (!event.detail.empty()) {
        os << "（" << event.detail << "）";
      }
      break;
    case EventType::kEnergyGained:
      os << event.target << " 获得 " << event.value << " 点能量";
      break;
    case EventType::kDeckShuffled:
      os << event.source << " 的弃牌堆洗入抽牌堆";
      break;
    case EventType::kRelicTriggered:
      os << event.source << " 的遗物【" << event.detail << "】触发";
      break;
    case EventType::kIntentChosen:
      os << event.source << " 的意图：" << event.detail;
      break;
    case EventType::kEnemyAction:
      os << event.source << " 使用「" << event.detail << "」";
      break;
    case EventType::kUnitDied:
      os << event.target << " 倒下了";
      break;
    case EventType::kTurnEnd:
      os << event.source << " 结束回合";
      break;
    case EventType::kStatusReduced:
      os << event.target << " 失去 " << event.value << " 层" << event.detail;
      break;
    case EventType::kHealed:
      os << event.target << " 回复 " << event.value << " 点生命";
      break;
    case EventType::kHpLost:
      os << event.target << " 失去 " << event.value << " 点生命";
      break;
    case EventType::kCardExhausted:
      os << event.source << " 的【" << event.detail << "】被消耗";
      break;
    case EventType::kCardsAdded:
      os << event.target << " 的弃牌堆被塞入 " << event.value << " 张【"
         << event.detail << "】";
      break;
    case EventType::kEnemySummoned:
      os << event.detail << " 加入战斗";
      break;
    case EventType::kGlyphStroke:
      os << event.source << " 写下一笔：" << event.detail;
      break;
    case EventType::kGlyphCompleted:
      os << event.source << " 写成了「" << event.detail << "」";
      break;
    case EventType::kGlyphChanged:
      if (event.detail.empty()) {
        os << "字帖上没有能写的字了";
      } else if (event.value == 1) {
        os << "搁笔太久，字帖换成「" << event.detail << "」";
      } else {
        os << "字帖：「" << event.detail << "」";
      }
      break;
    case EventType::kAssist:
      os << event.target << " 触发了 " << event.source << " 的「"
         << event.detail << "」";
      break;
    case EventType::kCardPassed:
      os << event.source << " 把【" << event.detail << "】递给 "
         << event.target;
      break;
    case EventType::kItemUsed:
      os << event.source;
      if (!event.target.empty()) {
        os << " 对 " << event.target;
      }
      os << " 用掉【" << event.detail << "】";
      break;
    case EventType::kPlayerLeft:
      os << event.target << " 离开了战斗";
      break;
    case EventType::kBattleEnd:
      os << "战斗结束：" << event.detail;
      break;
  }
  return os;
}

int BattleLog::Add(EventType type, std::string source, std::string target,
                   int value, std::string detail) {
  BattleEvent event;
  event.sequence = last_sequence() + 1;
  event.type = type;
  event.source = std::move(source);
  event.target = std::move(target);
  event.value = value;
  event.detail = std::move(detail);
  events_.push_back(event);
  // 通知时用拷贝 event，而不是 events_.back()：
  // 监听者不会改日志，但这样即使将来有监听者间接追加事件也是安全的。
  for (const auto& listener : listeners_) {
    listener(event);
  }
  return event.sequence;
}

std::vector<BattleEvent> BattleLog::EventsAfter(int sequence) const {
  // 序号从 1 连续递增。同步最近一条命令只复制新增的尾段。
  if (sequence <= 0) return events_;
  if (sequence >= last_sequence()) return {};
  return std::vector<BattleEvent>(events_.begin() + sequence, events_.end());
}

int BattleLog::last_sequence() const {
  return events_.empty() ? 0 : events_.back().sequence;
}

void BattleLog::AddListener(Listener listener) {
  listeners_.push_back(std::move(listener));
}

}  // namespace deckbuilder
