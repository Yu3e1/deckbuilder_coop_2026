// 一局冒险的流程：选路线 → 战斗 / 休整 / 奇遇 / 墨坊 → 选遗物 / 选牌 →
// …… → 首领 → 下一章 → …… → 最终首领 → 结算。
#ifndef CLASSES_ADVENTURE_ADVENTURE_RUN_H_
#define CLASSES_ADVENTURE_ADVENTURE_RUN_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "adventure/adventure_map.h"
#include "adventure/build_path.h"
#include "adventure/difficulty.h"
#include "adventure/event.h"
#include "adventure/run_save.h"
#include "adventure/run_state.h"
#include "core/battle/battle.h"
#include "core/battle/battle_snapshot.h"
#include "core/content/game_content.h"

namespace deckbuilder {

enum class RunPhase {
  kChoosingNode,    // 在地图上，等玩家选下一个节点
  kInBattle,        // 已进入战斗节点，战斗还没打完
  kChoosingRelic,   // 节点拿出了几个遗物，等玩家挑一个
  kChoosingReward,  // 战斗胜利，等玩家从几张牌里选一张
  kResting,         // 在休整节点，等玩家选回复生命还是精修
  kInEvent,         // 在奇遇里，等玩家选一个选项
  kInShop,          // 在墨坊里，可以一直买到离开为止
  kVictory,         // 打败最终首领，冒险完成
  kDefeat,          // 战斗失败，冒险结束
};

// 墨坊里的一件商品。
struct ShopItem {
  std::string id;  // 卡牌 id 或遗物 id
  int price = 0;
  bool sold = false;
};

// 一间墨坊这次卖的东西。进入墨坊节点时随机生成。
struct ShopStock {
  std::vector<ShopItem> cards;
  std::vector<ShopItem> relics;
  std::vector<ShopItem> items;  // 墨丸
  // 从牌组里删掉一张牌的价钱；每间墨坊只能删一次。
  int removal_price = 0;
  bool removal_used = false;
};

// 玩家在一局冒险里只影响自己的那些操作（挑遗物、选牌、休整、奇遇、墨坊），
// 写成一个小结构体。联机冒险靠它把一名玩家做了什么告诉主机：主机上有
// 这名玩家的同一局（同一个种子），照做一遍，两边的结果就一样。
// 选路（EnterNode）和战斗结果（CompleteBattle）不在里面：那两件事是全队
// 一起的，由主机决定。
enum class RunOpType : std::uint8_t {
  kChooseRelic = 0,   // index：第几个遗物
  kChooseReward,      // index：第几张奖励牌
  kSkipReward,
  kRestHeal,
  kRestUpgrade,       // index：牌组里的第几张
  kChooseEventOption, // index：第几个选项
  kBuyCard,           // index：墨坊里的第几张牌
  kBuyRelic,
  kBuyItem,
  kBuyRemoval,        // index：牌组里的第几张
  kLeaveShop,
  kSelectBuildPath,   // index：0 为自由选牌，其余为本角色的流派编号
};

struct RunOp {
  RunOpType type = RunOpType::kSkipReward;
  int index = 0;
};

// 冒险流程的状态机。和 Battle 的思路一样：界面改不了里面的状态，只能调用
// 下面几个操作；不合法的操作返回 false，并保证状态完全没有变化。
//
//   kChoosingNode ─ EnterNode(战斗) ─► kInBattle
//   kChoosingNode ─ EnterNode(宝箱) ─► kChoosingRelic
//   kChoosingNode ─ EnterNode(休整) ─► kResting
//   kChoosingNode ─ EnterNode(奇遇) ─► kInEvent
//   kChoosingNode ─ EnterNode(墨坊) ─► kInShop
//   kInBattle ─ CompleteBattle(失败) ─► kDefeat
//   kInBattle ─ CompleteBattle(打赢最终首领) ─► kVictory
//   kInBattle ─ CompleteBattle(其它胜利) ─► kChoosingRelic 或 kChoosingReward
//   kChoosingRelic ─ ChooseRelic ─► kChoosingReward（战斗）或 kChoosingNode
//   kChoosingReward ─ ChooseReward / SkipReward ─► kChoosingNode
//   kResting ─ RestHeal / RestUpgrade ─► kChoosingNode
//   kInEvent ─ ChooseEventOption ─► kChoosingNode
//   kInShop ─ BuyCard / BuyRelic / BuyItem / BuyRemoval ─► kInShop
//   kInShop ─ LeaveShop ─► kChoosingNode
//
// 打赢一章的首领（不是最后一章）时，照常挑遗物、选牌，然后进入下一章的
// 地图，并回复一部分生命。
//
// 给遗物的规则对所有节点都一样（MapNode::RelicChoiceCount）：只给一个时
// 直接获得，不经过 kChoosingRelic，精英战就是这样；给多个时先挑遗物，
// 战斗节点挑完遗物再选牌。
//
// 本类不依赖 Cocos2d-x，也不运行战斗：它只负责按当前牌组、遗物和生命
// 搭好一场 Battle 交出去，再接收战斗的最终快照。
//
// 私有继承 EventContext：奇遇的结果拿到的是 EventContext& 而不是
// AdventureRun&，能做的事被限制在那个接口里。
class AdventureRun final : private EventContext {
 public:
  // 每场战斗后给几张牌供选择（docs/design.md 1.5）。
  static constexpr std::size_t kRewardChoices = 3;
  // 墨坊：卖几张普通牌、几张稀有牌、几个遗物，以及各自的价钱。
  static constexpr std::size_t kShopCommonCards = 2;
  static constexpr std::size_t kShopRareCards = 1;
  static constexpr std::size_t kShopRelics = 2;
  static constexpr int kCommonCardPrice = 40;
  static constexpr int kRareCardPrice = 75;
  static constexpr int kRelicPrice = 110;
  static constexpr int kRemovalPrice = 50;
  static constexpr std::size_t kShopItems = 2;
  static constexpr int kItemPrice = 30;
  // 进入下一章时回复生命上限的百分比（难度 3 级起更少，见 difficulty.h）。
  static constexpr int kChapterHealPercent = 40;
  // 开局带的那颗墨丸；普通战斗打赢后掉一颗墨丸的概率（精英和首领一定掉）。
  static constexpr char kStartingItemId[] = "pill_life";
  static constexpr int kBattleItemPercent = 35;

  // 只有一章的冒险。content 和 map 必须比本对象活得久。
  // seed：随机数种子，决定每次出现哪几张奖励牌、哪几个遗物、哪个奇遇、
  // 墨坊卖什么，以及每场战斗的洗牌。
  // character_id 不存在时抛出 std::out_of_range。
  AdventureRun(const GameContent& content, const AdventureMap& map,
               const std::string& character_id, std::uint32_t seed);

  // 连续好几章的冒险，地图由本对象持有（正式游戏里每一局的地图都是随机
  // 生成的）。chapters 为空或包含空指针时抛出 std::invalid_argument。
  // difficulty：难度阶梯的级数（adventure/difficulty.h），超出范围的会被
  // 截到范围内。
  AdventureRun(const GameContent& content,
               std::vector<std::unique_ptr<AdventureMap>> chapters,
               const std::string& character_id, std::uint32_t seed,
               int difficulty = 0);

  // ---- 存档 ----

  // 现在能不能存档：只有停在地图上（kChoosingNode）时可以。别的阶段都有
  // 做到一半的事（打到一半的战斗、逛到一半的墨坊），不存。
  bool CanSave() const { return phase_ == RunPhase::kChoosingNode; }
  // 把现在的状态写成存档。不能存档时抛出 std::logic_error。
  RunSave Save() const;
  // 读档：chapters 必须是用存档里的种子生成的同一套地图
  // （GenerateCampaign(save.seed)）。存档和地图对不上、里面有不认识的
  // id、数值不合理时返回空指针。
  static std::unique_ptr<AdventureRun> Restore(
      const GameContent& content,
      std::vector<std::unique_ptr<AdventureMap>> chapters, const RunSave& save);

  AdventureRun(const AdventureRun&) = delete;
  AdventureRun& operator=(const AdventureRun&) = delete;

  RunPhase phase() const { return phase_; }
  bool IsOver() const {
    return phase_ == RunPhase::kVictory || phase_ == RunPhase::kDefeat;
  }
  const RunState& state() const { return state_; }
  // 这一局的难度（0 ~ kMaxDifficulty）和它对应的数值。
  int difficulty() const { return difficulty_; }
  const DifficultyRules& rules() const { return rules_; }
  // 当前这一章的地图。
  const AdventureMap& map() const { return *chapters_[chapter_index_]; }
  // 开局时传进来的种子。用同一个种子、同一个角色再开一局并做同样的选择，
  // 整局的经过完全一样。
  std::uint32_t seed() const { return seed_; }

  // 现在在第几章（从 0 开始）和一共几章。
  std::size_t chapter_index() const { return chapter_index_; }
  std::size_t chapter_count() const { return chapters_.size(); }

  // 当前所在的节点。刚进入一章、还没进第一个节点时为 nullptr。
  const MapNode* current_node() const { return current_; }
  // 这一章里已经进入过的节点 id，按先后顺序。
  const std::vector<std::string>& path() const { return path_; }
  bool HasVisited(const std::string& node_id) const;
  int battles_won() const { return battles_won_; }
  // 最近发生的事，例如「休整：回复 22 点生命」「获得遗物【朱砂印】…」。
  // 可能有好几行。没有时为空。
  const std::string& last_message() const { return last_message_; }

  // 现在可以进入的节点。不在 kChoosingNode 阶段时为空。
  std::vector<std::string> AvailableNodeIds() const;
  bool CanEnter(const std::string& node_id) const;

  // 进入一个节点，之后的阶段见上面的图。节点不可进入时返回 false。
  bool EnterNode(const std::string& node_id);

  // ---- 战斗 ----

  // 按当前的牌组、遗物和生命搭建当前节点的战斗（还没有 Start）。
  // 不在 kInBattle 阶段时抛出 std::logic_error。
  std::unique_ptr<Battle> CreateBattle();
  // 单人和联机冒险共享当前节点的难度规则。
  BattleTuning CurrentBattleTuning() const;

  // 战斗打完后交回最终快照：读取胜负和玩家剩余生命。
  // 不在 kInBattle 阶段，或者快照里的战斗还没结束时返回 false。
  // player_index：快照里的第几名玩家是这一局的主人。单人冒险是 0；联机
  // 冒险里几个人打同一场战斗，各自的那一局读各自的那一名。打赢时已经倒下
  // 的人留 1 点生命站起来；快照里没有这名玩家时返回 false。
  bool CompleteBattle(const BattleSnapshot& final_snapshot,
                      std::size_t player_index = 0);

  // ---- 遗物和奖励牌 ----

  // 供挑选的遗物 id，互不相同，都是玩家还没有的。只在 kChoosingRelic
  // 阶段非空。
  const std::vector<std::string>& relic_choices() const {
    return relic_choices_;
  }
  // 拿走第 index 个遗物。不在选遗物阶段或下标越界时返回 false。
  // 遗物没有坏处，所以不提供「不拿」。
  bool ChooseRelic(std::size_t index);

  const std::vector<BuildPath>& build_paths() const {
    return BuildPathsFor(state_.character_id());
  }
  std::size_t build_index() const { return build_index_; }
  const BuildPath& build_path() const { return build_paths()[build_index_]; }
  bool SelectBuildPath(std::size_t index);
  bool replaced_reward() const { return original_rewards_ != reward_choices_; }

  // 供选择的奖励牌 id，互不相同。只在 kChoosingReward 阶段非空。
  const std::vector<std::string>& reward_choices() const {
    return reward_choices_;
  }
  // 选第 index 张加入牌组。不在选牌阶段或下标越界时返回 false。
  bool ChooseReward(std::size_t index);
  // 一张都不要。不在选牌阶段时返回 false。
  bool SkipReward();

  // ---- 休整 ----

  // 牌组里现在可以精修的牌的下标。
  std::vector<std::size_t> UpgradableCardIndices() const;
  // 回复生命。不在 kResting 阶段时返回 false。
  bool RestHeal();
  // 精修牌组里的第 deck_index 张牌。不在 kResting 阶段、下标越界或这张牌
  // 不能精修时返回 false。
  bool RestUpgrade(std::size_t deck_index);

  // ---- 奇遇 ----

  // 正在进行的奇遇。只在 kInEvent 阶段非空。
  const AdventureEvent* current_event() const { return event_; }
  // 第 index 个选项现在能不能选（例如墨锭够不够）。
  bool CanChooseEventOption(std::size_t index) const;
  // 选第 index 个选项。不在奇遇里、下标越界或选不了时返回 false。
  bool ChooseEventOption(std::size_t index);

  // ---- 墨坊 ----

  // 这间墨坊卖的东西。只在 kInShop 阶段有内容。
  const ShopStock& shop() const { return shop_; }
  // 买第 index 张牌 / 第 index 个遗物。不在墨坊里、下标越界、已经卖掉
  // 或墨锭不够时返回 false。
  bool BuyCard(std::size_t index);
  bool BuyRelic(std::size_t index);
  // 买第 index 颗墨丸。身上已经带满时也返回 false。
  bool BuyItem(std::size_t index);
  // 花墨锭从牌组里删掉第 deck_index 张牌，每间墨坊一次。
  bool BuyRemoval(std::size_t deck_index);
  // 离开墨坊。不在 kInShop 阶段时返回 false。
  bool LeaveShop();

  // ---- 联机冒险用 ----

  // 按 op 调用上面对应的那个操作，返回它的结果。下标为负时返回 false。
  bool Apply(const RunOp& op);
  // 上面那些「只影响自己」的操作每成功一次，就把它告诉 listener
  // （观察者）。联机时客机用它把操作发给主机。传空的取消。
  using OpListener = std::function<void(const RunOp& op)>;
  void set_op_listener(OpListener listener) {
    op_listener_ = std::move(listener);
  }

 private:
  // 两个公开的构造函数共用的部分。single_map 不为空时是单章冒险，
  // 否则用 owned_chapters。
  AdventureRun(const GameContent& content,
               std::vector<std::unique_ptr<AdventureMap>> owned_chapters,
               const AdventureMap* single_map, const std::string& character_id,
               std::uint32_t seed, int difficulty);
  // 把存档里的进度套到刚建好的这一局上。对不上时返回 false。
  bool ApplySave(const RunSave& save);

  // ---- EventContext 的实现 ----
  const RunState& run_state() const override { return state_; }
  void GainGold(int amount) override;
  void PayGold(int amount) override;
  void LoseHp(int amount) override;
  void Heal(int amount) override;
  void GainMaxHp(int amount) override;
  void AddCard(const std::string& card_id) override;
  void AddRandomCard(CardRarity rarity) override;
  void GainRandomRelic() override;
  void UpgradeRandomCard() override;
  void RemoveRandomStarterCard() override;
  bool Chance(int percent) override;
  void Note(const std::string& text) override;

  bool IsLastChapter() const { return chapter_index_ + 1 == chapters_.size(); }
  // 当前节点完成了（宝箱是进入时，休整是选了回复生命时，战斗是打赢时）：
  // 结算收益，决定接下来是挑遗物、选牌、回到地图还是通关。
  void FinishCurrentNode();
  // 遗物的事处理完了：战斗节点接着选牌，其它节点回到地图。
  void ContinueAfterRelics();
  // 回到地图。刚打完一章的首领时，这里换成下一章的地图。
  void ReturnToMap();
  // 把遗物交给玩家，并把说明写进 last_message_（接在已有内容后面）。
  void GrantRelic(const std::string& relic_id);
  // 在 last_message_ 后面另起一行写一句话。
  void AppendMessage(const std::string& line);
  // 遗物池里玩家还没有的遗物，按池子里的顺序。
  std::vector<std::string> UnownedRelicIds() const;
  // 奖励牌池里某个稀有度的全部牌。
  std::vector<std::string> RewardCardsOf(CardRarity rarity) const;
  // 抽 kRewardChoices 张互不相同的奖励牌；每一张有 rare_percent% 的
  // 概率是稀有牌。
  std::vector<std::string> PickRewardCards(int rare_percent);
  // 当前节点要触发哪个奇遇。
  const AdventureEvent& PickEvent();
  ShopStock GenerateShop();
  // 从 pool 里随机取最多 count 个，互不相同。
  std::vector<std::string> PickDistinct(std::vector<std::string> pool,
                                        std::size_t count);
  // 0 到 bound - 1 之间的随机整数。bound 必须大于 0。
  std::size_t RandomBelow(std::size_t bound);
  // 这一局的随机数都从这里取，顺便数用掉了几个（存档要记）。
  std::uint32_t NextRandom();
  // 按种子、章节、步数与用途计算。墨丸掉落和流派预览互不影响。
  std::uint32_t NodeRoll(std::uint32_t salt) const;
  void RefreshRewards();
  // 战斗打赢后可能掉一颗墨丸。
  void MaybeDropItem();
  // 给玩家一颗墨丸并写一行说明；带满了就说明没拿。
  void GrantItem(const std::string& item_id);
  // 一次个人操作成功了：告诉 op_listener_。返回 true，方便直接 return。
  bool Done(RunOpType type, std::size_t index = 0);

  const GameContent& content_;
  // 多章冒险的地图由本对象持有；单章的构造函数里这个列表为空。
  std::vector<std::unique_ptr<AdventureMap>> owned_chapters_;
  // 按顺序排列的各章地图，指向 owned_chapters_ 或外部的地图。
  std::vector<const AdventureMap*> chapters_;
  std::size_t chapter_index_ = 0;
  RunState state_;
  std::vector<std::string> reward_pool_;
  std::uint32_t seed_;
  std::mt19937 rng_;
  std::uint32_t rng_draws_ = 0;
  int difficulty_ = 0;
  DifficultyRules rules_;

  RunPhase phase_ = RunPhase::kChoosingNode;
  const MapNode* current_ = nullptr;
  std::vector<std::string> path_;
  std::vector<std::string> relic_choices_;
  std::size_t build_index_ = 0;
  std::vector<std::string> original_rewards_;
  std::vector<std::string> reward_choices_;
  const AdventureEvent* event_ = nullptr;
  // 这一局已经遇到过的奇遇，尽量不重复。
  std::vector<std::string> seen_event_ids_;
  ShopStock shop_;
  int battles_won_ = 0;
  std::string last_message_;
  OpListener op_listener_;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_ADVENTURE_RUN_H_
