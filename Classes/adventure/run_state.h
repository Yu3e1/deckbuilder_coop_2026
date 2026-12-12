// 一局冒险里跨战斗保留的东西：角色、生命、牌组、遗物、墨丸、墨锭。
#ifndef CLASSES_ADVENTURE_RUN_STATE_H_
#define CLASSES_ADVENTURE_RUN_STATE_H_

#include <cstddef>
#include <string>
#include <vector>

#include "adventure/run_save.h"
#include "core/content/game_content.h"
#include "core/item/item_definitions.h"

namespace deckbuilder {

// 只保存字符串 id 和几个整数，不持有任何战斗对象。每场战斗开始时用
// ToPlayerSetup() 交给 GameContent 现造一名玩家，战斗结束后只把剩余生命
// 写回来。这样一场战斗里发生的事（护盾、中毒、弃牌堆）不会带到下一场。
//
// 生命、牌组和墨锭只能通过下面的方法修改，「生命不超过上限」「遗物不重复」
// 「墨锭不为负」这些约束只写在这一处。
class RunState {
 public:
  // 新开一局：满血、初始牌组、没有遗物、没有墨锭。
  // character_id 不存在时抛出 std::out_of_range。
  RunState(const GameContent& content, const std::string& character_id);

  // 读档：按存档里的数值重建。角色、牌、遗物、墨丸里有任何一个 id 不
  // 存在时抛出 std::out_of_range；生命或牌组不合理（上限不是正数、生命
  // 不在 1 到上限之间、牌组是空的、遗物重复、墨丸太多）时抛出
  // std::invalid_argument。
  RunState(const GameContent& content, const RunSave& save);

  const std::string& character_id() const { return character_id_; }
  const std::string& character_name() const { return character_name_; }
  int hp() const { return hp_; }
  int max_hp() const { return max_hp_; }
  bool IsAlive() const { return hp_ > 0; }
  // 墨锭：战斗胜利和奇遇里获得，在墨坊花掉。
  int gold() const { return gold_; }

  // 牌组的卡牌 id，按获得顺序排列，允许重复。
  const std::vector<std::string>& deck_ids() const { return deck_ids_; }
  // 按获得顺序排列，这也是战斗中同一时机的触发顺序。
  const std::vector<std::string>& relic_ids() const { return relic_ids_; }
  bool HasRelic(const std::string& relic_id) const;
  // 身上的墨丸（一次性道具）的 id，最多 kMaxItems 颗，按获得顺序。
  const std::vector<std::string>& item_ids() const { return item_ids_; }
  bool ItemsFull() const { return item_ids_.size() >= kMaxItems; }

  // 回复生命，不超过上限。返回实际回复量。amount 不大于 0 时什么都不做。
  int Heal(int amount);
  // 战斗结束后写回剩余生命。超出 [0, 上限] 的值会被截到范围内。
  void set_hp(int hp);

  // 战斗之外失去生命（奇遇的代价）。最多扣到剩 1 点：奇遇不会让这一局
  // 直接结束。返回实际失去的生命。
  int LoseHp(int amount);
  // 生命上限加 amount，当前生命也加同样多。amount 不大于 0 时什么都不做。
  void IncreaseMaxHp(int amount);

  // amount 不大于 0 时什么都不做。
  void AddGold(int amount);
  // 花掉 amount 墨锭。不够（或 amount 为负）时返回 false，一个都不扣。
  bool SpendGold(int amount);

  void AddCard(const std::string& card_id);
  // 从牌组里拿掉第 index 张牌。下标越界，或者牌组只剩 1 张时返回 false。
  bool RemoveCardAt(std::size_t index);
  // 第 index 张牌能不能精修。下标越界时返回 false。
  bool CanUpgradeCardAt(const GameContent& content, std::size_t index) const;
  // 把第 index 张牌换成精修版。不能精修时返回 false。
  bool UpgradeCardAt(const GameContent& content, std::size_t index);
  // 已经有这个遗物时不重复添加，返回 false。
  bool AddRelic(const std::string& relic_id);

  // 得到一颗墨丸。已经带满时返回 false，不拿。
  bool AddItem(const std::string& item_id);
  // 战斗结束后写回还剩哪几颗。多于 kMaxItems 的部分丢掉。
  void set_item_ids(std::vector<std::string> item_ids);

  // 进入下一场战斗时带什么。只在还活着的时候有意义。
  PlayerSetup ToPlayerSetup() const;

 private:
  std::string character_id_;
  std::string character_name_;
  int max_hp_;
  int hp_;
  int gold_ = 0;
  std::vector<std::string> deck_ids_;
  std::vector<std::string> relic_ids_;
  std::vector<std::string> item_ids_;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_RUN_STATE_H_
