// 效果、遗物、敌人行动能对战斗做的全部操作。
#ifndef CLASSES_CORE_BATTLE_BATTLE_CONTEXT_H_
#define CLASSES_CORE_BATTLE_BATTLE_CONTEXT_H_

#include <string>
#include <vector>

#include "core/common/types.h"

namespace deckbuilder {

class Combatant;
class Enemy;
class PlayerCharacter;

// 抽象接口，由 Battle 实现。
//
// 为什么要有这一层：Effect、Relic、Enemy 不直接修改 Combatant，
// 而是调用这里的方法，由 Battle 统一完成「改状态 + 写日志 + 判定死亡」。
// 这样每条规则只有一个实现位置，战斗日志也不会漏记。
// 另外测试时可以用一个假的 BattleContext 单独测试某个效果。
class BattleContext {
 public:
  virtual ~BattleContext() = default;

  // ---- 修改战斗状态（每个操作都会写一条日志）----

  // 攻击伤害：先扣护盾再扣生命。source 的蓄力加成由调用方算入 amount。
  virtual void DealDamage(Combatant& source, Combatant& target, int amount) = 0;
  virtual void GainBlock(Combatant& target, int amount) = 0;
  // 叠加中毒：层数直接相加。
  virtual void ApplyPoison(Combatant& source, Combatant& target,
                           int stacks) = 0;
  // 消耗目标最多 max_stacks 层中毒，返回实际消耗的层数（蚀师「蚀发」机制）。
  virtual int ConsumePoison(Combatant& target, int max_stacks) = 0;
  virtual void AddStatus(Combatant& target, StatusType type, int stacks) = 0;
  // 移除目标最多 max_stacks 层某种状态，返回实际移除的层数。
  virtual int RemoveStatus(Combatant& target, StatusType type,
                           int max_stacks) = 0;
  // 回复生命，不超过上限。
  virtual void Heal(Combatant& target, int amount) = 0;
  // 直接失去生命，绕过护盾，也不受晕墨和纸裂影响（卡牌的代价）。
  virtual void LoseHp(Combatant& target, int amount) = 0;
  // 立刻按目标当前的中毒层数结算一次伤害，层数不减（蚀师「发作」）。
  virtual void TriggerPoison(Combatant& target) = 0;
  // 抽牌，遵守洗牌和手牌上限规则。
  virtual void DrawCards(PlayerCharacter& player, int count) = 0;
  // 本回合额外获得能量，可以超过每回合的 3 点；下回合开始时照常回到 3 点。
  virtual void GainEnergy(PlayerCharacter& player, int amount) = 0;
  // 把 count 张牌塞进玩家的弃牌堆（敌人塞废牌）。这些牌只在这场战斗里
  // 存在。战斗没有接上内容表（BattleContent）时什么都不做。
  virtual void AddCardsToDiscard(PlayerCharacter& player,
                                 const std::string& card_id, int count) = 0;
  // 召唤一个敌人上场，它从下个敌方阶段开始行动。场上存活的敌人已经达到
  // 上限，或者战斗没有接上内容表时不召唤，返回 nullptr。
  virtual Enemy* SummonEnemy(const std::string& enemy_id) = 0;
  // 「成字」：不论笔画，替 writer 写下字帖上该写的那一笔（通用牌「描红」）。
  // 成功写下一笔才返回 true，未启用字帖时不会消耗合书。
  virtual bool WriteNextStroke(PlayerCharacter& writer) = 0;
  // 记录「某遗物触发了」，在它产生的效果之前调用，保证日志顺序清楚。
  virtual void NoteRelicTriggered(const PlayerCharacter& owner,
                                  const std::string& relic_name) = 0;

  // ---- 查询 ----

  virtual int turn_number() const = 0;
  virtual std::vector<Enemy*> AliveEnemies() = 0;
  // 存活敌人的数量。只读，敌人选择意图时用（例如「场上太挤就不召唤」）。
  virtual int AliveEnemyCount() const = 0;
  virtual std::vector<PlayerCharacter*> AlivePlayers() = 0;
  // 只读版本，敌人选择意图时使用。
  virtual std::vector<const PlayerCharacter*> Players() const = 0;
  // 按编号取玩家；编号无效或该玩家已阵亡时返回 nullptr。
  virtual PlayerCharacter* PlayerAt(PlayerIndex index) = 0;
  // 优先使用本次效果指定的存活队友。若目标是自己或未指定，则找生命最少的队友。
  // 单机或队友都已阵亡时返回 player 自己。
  virtual PlayerCharacter& AllyOf(PlayerCharacter& player,
                                  Combatant* selected = nullptr) = 0;
  // 随机一个存活的敌人，没有时返回 nullptr。使用 Battle 的随机数发生器。
  virtual Enemy* RandomAliveEnemy() = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_CONTEXT_H_
