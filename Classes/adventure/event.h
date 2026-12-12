// 奇遇：地图上的文字事件。一段描述加几个选项，每个选项有得有失。
#ifndef CLASSES_ADVENTURE_EVENT_H_
#define CLASSES_ADVENTURE_EVENT_H_

#include <memory>
#include <string>
#include <vector>

#include "core/common/types.h"

namespace deckbuilder {

class GameContent;
class RunState;

// 奇遇的结果能对这一局冒险做的全部操作，由 AdventureRun 实现。
//
// 和战斗里的 BattleContext 是同一个思路：结果对象（EventOutcome）不直接
// 改 RunState，而是调用这里的方法，由 AdventureRun 统一完成「改状态 +
// 写一行说明」。需要随机的操作（随机一张牌、随机一个遗物）也在这里，
// 用的是这一局自己的随机数，所以同一个种子结果相同。
class EventContext {
 public:
  virtual ~EventContext() = default;

  virtual const RunState& run_state() const = 0;

  virtual void GainGold(int amount) = 0;
  // 花掉墨锭。不够时花光为止（选项能不能选由 CanApply 提前检查）。
  virtual void PayGold(int amount) = 0;
  // 失去生命，最多扣到剩 1 点。
  virtual void LoseHp(int amount) = 0;
  virtual void Heal(int amount) = 0;
  virtual void GainMaxHp(int amount) = 0;
  virtual void AddCard(const std::string& card_id) = 0;
  // 从这名角色的奖励牌里随机拿一张指定稀有度的牌。
  virtual void AddRandomCard(CardRarity rarity) = 0;
  // 从这一章的遗物池里随机拿一个还没有的遗物；池子空了就什么都得不到。
  virtual void GainRandomRelic() = 0;
  // 随机精修牌组里一张还能精修的牌；没有这样的牌就什么都不发生。
  virtual void UpgradeRandomCard() = 0;
  // 随机拿掉牌组里一张初始牌；没有初始牌就什么都不发生。
  virtual void RemoveRandomStarterCard() = 0;
  // 按百分比掷一次骰子。
  virtual bool Chance(int percent) = 0;
  // 只写一行说明，不改任何状态（例如「这一注输了」）。
  virtual void Note(const std::string& text) = 0;
};

// 选项的一项结果，例如「获得 30 墨锭」「失去 6 点生命」。
// 一个选项由若干项结果组合而成（和卡牌由若干个 Effect 组合是同一个做法），
// 新增一种结果只需要新增一个子类。
class EventOutcome {
 public:
  virtual ~EventOutcome() = default;

  // 现在能不能承担这项结果，例如墨锭够不够付。默认总是可以。
  virtual bool CanApply(const RunState& state) const;
  virtual void Apply(EventContext& ctx) const = 0;
  // 写在选项按钮上的说明。牌名按 id 从内容表里查。
  virtual std::string Describe(const GameContent& content) const = 0;
};

// 奇遇的一个选项：按钮上的名字，加上按顺序结算的一组结果。
class EventOption {
 public:
  EventOption(std::string label,
              std::vector<std::unique_ptr<EventOutcome>> outcomes);

  const std::string& label() const { return label_; }
  // 每一项结果都承担得起才能选。
  bool CanChoose(const RunState& state) const;
  void Apply(EventContext& ctx) const;
  // 各项结果的说明，用逗号连接；一项结果都没有时是「什么也不发生」。
  std::string Describe(const GameContent& content) const;

 private:
  std::string label_;
  std::vector<std::unique_ptr<EventOutcome>> outcomes_;
};

// 一个奇遇。创建后不可修改，整个程序共用一份。
class AdventureEvent {
 public:
  AdventureEvent(std::string id, std::string title, std::string text,
                 std::vector<EventOption> options);

  const std::string& id() const { return id_; }
  const std::string& title() const { return title_; }
  const std::string& text() const { return text_; }
  const std::vector<EventOption>& options() const { return options_; }

 private:
  std::string id_;
  std::string title_;
  std::string text_;
  std::vector<EventOption> options_;
};

// ---- 具体的结果 ----

class GainGoldOutcome : public EventOutcome {
 public:
  explicit GainGoldOutcome(int amount);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int amount_;
};

// 付墨锭。墨锭不够时这个选项不能选。
class PayGoldOutcome : public EventOutcome {
 public:
  explicit PayGoldOutcome(int amount);
  bool CanApply(const RunState& state) const override;
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int amount_;
};

class LoseHpOutcome : public EventOutcome {
 public:
  explicit LoseHpOutcome(int amount);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int amount_;
};

class HealOutcome : public EventOutcome {
 public:
  explicit HealOutcome(int amount);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int amount_;
};

class GainMaxHpOutcome : public EventOutcome {
 public:
  explicit GainMaxHpOutcome(int amount);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int amount_;
};

// 牌组加入一张指定的牌（可以是废牌，作为代价）。
class AddCardOutcome : public EventOutcome {
 public:
  explicit AddCardOutcome(std::string card_id);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  std::string card_id_;
};

class RandomCardOutcome : public EventOutcome {
 public:
  explicit RandomCardOutcome(CardRarity rarity);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  CardRarity rarity_;
};

class RandomRelicOutcome : public EventOutcome {
 public:
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;
};

class UpgradeRandomCardOutcome : public EventOutcome {
 public:
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;
};

class RemoveStarterCardOutcome : public EventOutcome {
 public:
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;
};

// 赌一把：有 win_percent 的机会得到 prize 墨锭，否则什么都没有。
class GambleOutcome : public EventOutcome {
 public:
  GambleOutcome(int win_percent, int prize);
  void Apply(EventContext& ctx) const override;
  std::string Describe(const GameContent& content) const override;

 private:
  int win_percent_;
  int prize_;
};

// 全部奇遇，按定义顺序排列。整个程序共用一份，第一次用到时才创建。
const std::vector<std::unique_ptr<AdventureEvent>>& AllEvents();

// 按 id 查找奇遇。id 不存在时抛出 std::out_of_range。
const AdventureEvent& FindEvent(const std::string& id);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_EVENT_H_
