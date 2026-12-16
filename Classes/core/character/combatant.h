// 战斗单位的基类：玩家角色和敌人的共同部分。
#ifndef CLASSES_CORE_CHARACTER_COMBATANT_H_
#define CLASSES_CORE_CHARACTER_COMBATANT_H_

#include <map>
#include <string>

#include "core/common/types.h"

namespace deckbuilder {

class BattleContext;

// 封装生命、护盾和状态层数。外部不能直接改这些数值，只能调用下面的方法，
// 这样「伤害先扣护盾」「生命不低于 0」之类的规则只写在一处。
//
// 注意：卡牌效果、遗物、敌人行动不要直接调用这里的修改方法，而是通过
// BattleContext（见 core/battle/battle_context.h）操作，那里会同时写战斗日志。
class Combatant {
 public:
  Combatant(std::string name, int max_hp);
  virtual ~Combatant() = default;

  // 玩家队伍写成一个字后，存活的敌人与角色都收到通知。
  // 只有关心成字的子类才重写，count 是本场已写成的字数。
  virtual void OnTeamGlyph(BattleContext&, int count);

  // 战斗单位有唯一身份，不允许拷贝。
  Combatant(const Combatant&) = delete;
  Combatant& operator=(const Combatant&) = delete;

  const std::string& name() const { return name_; }
  // 战斗日志按名字区分单位。双人联机时两人可能选同一个角色，
  // 进入战斗前用它改成不同的名字。
  void set_name(std::string name);
  int hp() const { return hp_; }
  int max_hp() const { return max_hp_; }
  int block() const { return block_; }
  bool IsAlive() const { return hp_ > 0; }

  // 某种状态的层数，没有该状态时返回 0。
  int GetStatus(StatusType type) const;

  // 受到攻击伤害：先扣护盾，溢出部分再扣生命。返回实际失去的生命值。
  int TakeDamage(int amount);
  // 直接失去生命，绕过护盾（中毒使用）。返回实际失去的生命值。
  int LoseHp(int amount);
  void GainBlock(int amount);
  // 回复生命，不超过上限。返回实际回复量。
  int Heal(int amount);
  // 设置当前生命（冒险中生命跨战斗保留，进入战斗时用它恢复）。
  void set_hp(int hp);
  // 进入战斗前调整生命上限，同时把生命回满（双人联机时敌人生命乘 1.5）。
  // max_hp 小于 1 时按 1 处理。
  void ResetMaxHp(int max_hp);

  // 叠加状态：层数直接相加。
  void AddStatus(StatusType type, int stacks);
  // 移除最多 max_stacks 层，返回实际移除的层数。
  int RemoveStatus(StatusType type, int max_stacks);

  // 自己的回合开始时清除护盾，返回清除后剩余的护盾。
  // 保留多少由 BlockRetainedAtTurnStart() 决定。
  int ClearBlockAtTurnStart();

 protected:
  // 回合开始时保留多少护盾。默认 0（全部清除）。
  // 砚卫重写它实现「凝墨」。有「墨守」状态时由基类处理为全部保留。
  virtual int BlockRetainedAtTurnStart() const;

 private:
  std::string name_;
  int max_hp_;
  int hp_;
  int block_ = 0;
  std::map<StatusType, int> statuses_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CHARACTER_COMBATANT_H_
