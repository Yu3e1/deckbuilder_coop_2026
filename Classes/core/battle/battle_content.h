// 战斗进行中需要「按 id 现造东西」时用的接口。
#ifndef CLASSES_CORE_BATTLE_BATTLE_CONTENT_H_
#define CLASSES_CORE_BATTLE_BATTLE_CONTENT_H_

#include <memory>
#include <string>

namespace deckbuilder {

class Card;
class Enemy;

// 有些敌人会在战斗中途往玩家牌堆里塞废牌，或者召唤别的敌人。这时
// Battle 需要按 id 找到卡牌定义、创建敌人对象。
//
// Battle 不直接依赖内容总表 GameContent（那样两个类会互相包含），
// 只依赖这个小接口，由 GameContent 实现它（依赖倒置）。
// 测试里直接用 new Battle(...) 搭的战斗可以不接，这时塞牌和召唤都不发生。
class BattleContent {
 public:
  virtual ~BattleContent() = default;

  // 按 id 查卡牌定义。id 不存在时抛出 std::out_of_range。
  virtual const Card& CardById(const std::string& id) const = 0;
  // 按 id 创建一个新的敌人。id 不存在时抛出 std::out_of_range。
  virtual std::unique_ptr<Enemy> CreateEnemy(const std::string& id) const = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_CONTENT_H_
