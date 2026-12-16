// 卡牌定义与牌库。
#ifndef CLASSES_CORE_CARD_CARD_H_
#define CLASSES_CORE_CARD_CARD_H_

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/common/types.h"
#include "core/effect/effect.h"

namespace deckbuilder {

// 牌面上除了效果之外的特殊规则。多数牌使用默认值。
struct CardTraits {
  // 消耗：打出后不进弃牌堆，这场战斗里不会再抽到。
  bool exhaust = false;
  // 不能打出：只占手牌的位置（废牌「污页」）。
  bool unplayable = false;
  // 回合结束时如果还在手牌里，持有者失去这么多生命（废牌「墨渍」）。
  int end_turn_hp_loss = 0;
  // 有专属标记的卡牌在奖励和单人试牌界面显示所属角色。
  std::string signature;
};

// 一张牌的定义：基本数据 + 一组效果。创建后不可修改。
// 牌堆里保存的是指向定义的 const Card*，同名的多张牌共享同一个定义。
//
// 精修（升级）后的牌是另一份定义，id 是原来的 id 加上 "+"，名字也加 "+"。
// 牌组里只存 id，所以精修一张牌就是把牌组里的那个 id 换掉。
class Card {
 public:
  Card(std::string id, std::string name, int cost, CardType type,
       TargetType target_type, EffectList effects,
       CardRarity rarity = CardRarity::kStarter, CardTraits traits = {},
       std::string upgrade_id = "", Stroke stroke = Stroke::kNone);

  const std::string& id() const { return id_; }
  const std::string& name() const { return name_; }
  int cost() const { return cost_; }
  CardType type() const { return type_; }
  TargetType target_type() const { return target_type_; }
  CardRarity rarity() const { return rarity_; }
  const CardTraits& traits() const { return traits_; }
  // 这张牌带的笔画（「成字」玩法）。精修版和原版相同；废牌是 kNone。
  Stroke stroke() const { return stroke_; }

  // 精修后变成哪张牌。为空表示不能精修（已经精修过，或者是废牌）。
  const std::string& upgrade_id() const { return upgrade_id_; }
  bool CanUpgrade() const { return !upgrade_id_.empty(); }
  // 这张牌是不是精修后的版本。
  bool IsUpgraded() const;

  // 牌面效果文字，由各效果的 Describe() 拼接，最后加上特殊规则。
  std::string Description() const;

  // 按顺序执行全部效果。调用前 Battle 已完成校验并扣除能量。
  void Play(BattleContext& ctx, PlayerCharacter& source,
            Combatant* target) const;

 private:
  std::string id_;
  std::string name_;
  int cost_;
  CardType type_;
  TargetType target_type_;
  EffectList effects_;
  CardRarity rarity_;
  CardTraits traits_;
  std::string upgrade_id_;
  Stroke stroke_;
};

// 精修版的 id：原 id 加 "+"。
std::string UpgradedId(const std::string& base_id);

// 牌库：拥有全部卡牌定义，按 id 查找。整个程序只需要一份。
class CardLibrary {
 public:
  // 加入一张牌。id 重复时抛出 std::invalid_argument。
  void Add(std::unique_ptr<const Card> card);

  // 按 id 查找。id 不存在时抛出 std::out_of_range。
  const Card& Get(const std::string& id) const;
  bool Contains(const std::string& id) const;

  // 把一组 id 转成牌堆使用的指针列表（进入战斗时用）。
  std::vector<const Card*> Resolve(const std::vector<std::string>& ids) const;

 private:
  std::unordered_map<std::string, std::unique_ptr<const Card>> cards_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_CARD_CARD_H_
