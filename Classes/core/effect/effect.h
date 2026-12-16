// 效果：卡牌的最小结算动作。
#ifndef CLASSES_CORE_EFFECT_EFFECT_H_
#define CLASSES_CORE_EFFECT_EFFECT_H_

#include <memory>
#include <string>
#include <vector>

namespace deckbuilder {

class BattleContext;
class Combatant;
class PlayerCharacter;

// 一张牌由若干个 Effect 组合而成（组合优于继承）：
// 例如「压纸」= 伤害效果(4) + 护盾效果(4)。
// 新增一种结算方式时只需要新增一个 Effect 子类，Card 和 Battle 不用改。
//
// Effect 对象没有状态，只保存数值参数，所以 Apply 是 const：
// 同一张牌的定义可以被多个牌堆共享。
class Effect {
 public:
  virtual ~Effect() = default;

  // 执行效果。
  //   source：出牌者。
  //   target：由牌的目标类型决定。指定敌人的牌是那个敌人，
  //           作用于自己的牌是出牌者，作用于队友的牌是队友，
  //           其余为 nullptr。群体效果忽略它，自己向 ctx 要全部存活敌人。
  // 所有对战斗状态的修改都通过 ctx 完成，由它负责写日志。
  virtual void Apply(BattleContext& ctx, PlayerCharacter& source,
                     Combatant* target) const = 0;

  // 效果的文字描述，例如「造成 6 点伤害」。牌面文字由各效果的描述拼接而成，
  // 这样数值和文字不会对不上。
  virtual std::string Describe() const = 0;
};

// 一张牌或一个字拥有自己的效果列表，按放入的先后顺序结算。
using EffectList = std::vector<std::unique_ptr<Effect>>;

// 当前内容表中常见的组合是一个或两个效果。空列表直接写 EffectList{}。
EffectList Effects(std::unique_ptr<Effect> first,
                   std::unique_ptr<Effect> second = nullptr);

}  // namespace deckbuilder

#endif  // CLASSES_CORE_EFFECT_EFFECT_H_
