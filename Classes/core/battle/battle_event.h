// 战斗事件与战斗日志。
#ifndef CLASSES_CORE_BATTLE_BATTLE_EVENT_H_
#define CLASSES_CORE_BATTLE_BATTLE_EVENT_H_

#include <functional>
#include <ostream>
#include <string>
#include <vector>

namespace deckbuilder {

enum class EventType {
  kBattleStart,
  kTurnStart,  // 玩家阶段或敌方阶段开始
  kCardPlayed,
  kDamage,  // 攻击伤害，value 是实际失去的生命，detail 记录被护盾挡下多少
  kBlockGained,
  kBlockCleared,  // 回合开始清除护盾，value 是清除后剩余的护盾
  kPoisonApplied,
  kPoisonTick,  // 中毒结算，value 是伤害
  kPoisonConsumed,
  kStatusApplied,
  kCardsDrawn,
  kEnergyGained,  // 回合内额外获得能量，value 是点数
  kDeckShuffled,
  kRelicTriggered,
  kIntentChosen,
  kEnemyAction,
  kUnitDied,
  kTurnEnd,
  kStatusReduced,  // 状态层数减少，value 是减少的层数，detail 是状态名
  kHealed,  // 回复生命，value 是实际回复量
  kHpLost,  // 直接失去生命（绕过护盾），value 是实际失去量
  kCardExhausted,  // 一张牌被消耗，detail 是牌名
  kCardsAdded,     // 牌被塞进弃牌堆，value 是张数，detail 是牌名
  kEnemySummoned,  // 新的敌人上场，detail 是它的名字
  // 「成字」：source 写下了一笔，value 是写完这一笔后的进度，
  // detail 形如「横，「永」2/5」。
  kGlyphStroke,
  kGlyphCompleted,  // source 写完了一个字，detail 是这个字
  // 字帖换了一个字，detail 是新的字（没有能写的字时为空）；
  // value 为 1 表示是因为搁笔太久换的。
  kGlyphChanged,
  kAssist,  // source 递给 target 的牌触发援助，detail 为技能名，value 为接牌者座位。
  kCardPassed,  // 递牌：source 把一张牌交给 target，detail 是牌名
  // 用掉一颗墨丸：source 是使用者，detail 是墨丸名；指定了敌人时 target
  // 是那个敌人。
  kItemUsed,
  // 一名玩家离开了战斗（联机时掉线），target 是他的角色。之后他的角色
  // 倒下，其余的人接着打。
  kPlayerLeft,
  // 新的事件类型加在这一行上面：联机解码用最后一项检查取值范围。
  kBattleEnd,  // detail 为「胜利」或「失败」
};

// kTurnStart 事件的 detail：这个回合的哪个阶段开始了。
constexpr char kPlayerPhaseText[] = "玩家阶段";
constexpr char kEnemyPhaseText[] = "敌方阶段";

// 一条战斗事件。战斗中的每次状态变化都对应一条，按 sequence 严格递增。
// 界面的日志面板、动画播放顺序、联机同步读的都是同一份事件流。
struct BattleEvent {
  int sequence = 0;
  EventType type = EventType::kBattleStart;
  std::string source;  // 发起者名字，可为空
  std::string target;  // 承受者名字，可为空
  int value = 0;
  std::string detail;  // 补充说明，例如牌名、遗物名
};

// 把事件格式化成一行日志，例如「#12 蚀师 → 纸魅：中毒 +4」。
// 重载 << 是为了让格式只写一处：日志面板、测试输出、调试打印都用它。
std::ostream& operator<<(std::ostream& os, const BattleEvent& event);

// 战斗日志：只能追加，不能修改或删除已有事件。
class BattleLog {
 public:
  using Listener = std::function<void(const BattleEvent&)>;

  // 追加一条事件并自动编号，随后通知所有监听者。返回分配的序号。
  int Add(EventType type, std::string source, std::string target, int value,
          std::string detail);

  const std::vector<BattleEvent>& events() const { return events_; }
  // 序号大于 sequence 的全部事件。联机时主机用它取出「上次广播之后的新事件」。
  std::vector<BattleEvent> EventsAfter(int sequence) const;
  // 最后一条事件的序号，没有事件时为 0。
  int last_sequence() const;

  // 注册监听者（观察者模式）。Battle 不认识界面，界面自己来订阅。
  void AddListener(Listener listener);

 private:
  std::vector<BattleEvent> events_;
  std::vector<Listener> listeners_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_EVENT_H_
