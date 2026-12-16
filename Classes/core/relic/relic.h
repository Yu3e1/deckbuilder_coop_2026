// 遗物：在固定时机自动触发的被动效果。
#ifndef CLASSES_CORE_RELIC_RELIC_H_
#define CLASSES_CORE_RELIC_RELIC_H_

#include <string>

namespace deckbuilder {

class BattleContext;
class Card;
class Enemy;
class PlayerCharacter;

// 遗物基类。八个钩子对应八个触发时机，
// 默认什么都不做，子类只重写自己关心的那个。
//
// 结算顺序（与 docs/design.md 3.3 一致）：
// 同一时机先结算卡牌自身效果，再按遗物的获得顺序依次触发；
// 联机时先结算房主的遗物，再结算客机的。
//
// 遗物可以有自己的计数（例如「本回合第几张牌」），所以钩子不是 const，
// 每场战斗每名玩家各持有一份实例。
class Relic {
 public:
  Relic(std::string id, std::string name, std::string description,
        std::string owner_id = "");
  virtual ~Relic() = default;

  const std::string& id() const { return id_; }
  const std::string& name() const { return name_; }
  const std::string& description() const { return description_; }

  // 空的角色 id 表示通用遗物。
  const std::string& owner_id() const { return owner_id_; }
  bool CanEquip(const std::string& role) const {
    return owner_id_.empty() || owner_id_ == role;
  }

  // 战斗开始，第一次抽牌之前。
  virtual void OnBattleStart(BattleContext& ctx, PlayerCharacter& owner);
  // 持有者的回合开始，抽牌之后。用来重置每回合的计数。
  virtual void OnTurnStart(BattleContext& ctx, PlayerCharacter& owner);
  // 持有者打出一张牌，且牌的效果结算完之后。
  // enemy_target：这张牌指定的敌人；牌没有指定敌人时为 nullptr。
  // 注意它此时可能已经被这张牌打死。
  virtual void OnCardPlayed(BattleContext& ctx, PlayerCharacter& owner,
                            const Card& card, Enemy* enemy_target);
  // 持有者结束回合，弃手牌之前。
  virtual void OnTurnEnd(BattleContext& ctx, PlayerCharacter& owner);
  // 一个敌人倒下（不管是谁打倒的）。持有者自己已经阵亡时不触发。
  virtual void OnEnemyDied(BattleContext& ctx, PlayerCharacter& owner,
                           const Enemy& enemy);
  // 战斗胜利，写下「战斗结束」之前。持有者自己已经阵亡时不触发。
  virtual void OnVictory(BattleContext& ctx, PlayerCharacter& owner);
  // 字帖上写完了一个字（不管最后一笔是谁写的），在字的效果结算之后。
  // 持有者自己已经阵亡时不触发。
  virtual void OnGlyphCompleted(BattleContext& ctx, PlayerCharacter& owner);
  // 持有者成功施毒时，在写入中毒层数之前计算额外层数。
  virtual int BonusPoison(BattleContext& ctx, PlayerCharacter& owner);

 private:
  std::string id_;
  std::string name_;
  std::string description_;
  std::string owner_id_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_RELIC_RELIC_H_
