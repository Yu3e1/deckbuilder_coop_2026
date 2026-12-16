// 一场战斗：回合状态机、命令校验与结算。
#ifndef CLASSES_CORE_BATTLE_BATTLE_H_
#define CLASSES_CORE_BATTLE_BATTLE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "core/battle/battle_content.h"
#include "core/battle/battle_context.h"
#include "core/battle/battle_event.h"
#include "core/battle/battle_snapshot.h"
#include "core/battle/command.h"
#include "core/character/player_character.h"
#include "core/enemy/enemy.h"
#include "core/glyph/copybook.h"

namespace deckbuilder {

// Battle 是规则的唯一执行者。
//
// 对外只有两类入口：
//   - Execute(command)：提交命令，校验通过才结算；
//   - 只读查询：phase()、Snapshot()、log()。
// 界面和网络层都改不了战斗状态，只能提交命令。
//
// 对内，Battle 私有继承 BattleContext：效果、遗物、敌人拿到的是
// BattleContext& 而不是 Battle&，它们能做的事被限制在那个接口里，
// 例如没有办法替玩家结束回合。
//
// 回合流程（与 docs/design.md 3.1 一致）：
//   1. 玩家阶段开始：每名存活玩家依次结算中毒、清护盾、纸裂减 1 层、
//      能量回满、抽 5 张牌，然后触发角色与遗物的回合开始钩子。
//   2. 玩家阶段：接受 PlayCard、PassCard、UseItem 和 EndTurn，各名玩家的
//      命令按到达顺序处理。打出的牌结算完后，按它的笔画推进字帖（「成字」）。
//   3. 玩家结束回合：触发遗物的回合结束钩子，结算留在手里的废牌，
//      晕墨减 1 层，然后弃手牌。所有存活玩家都结束后进入敌方阶段。
//   4. 敌方阶段：每个存活敌人依次结算中毒、清护盾、纸裂减 1 层、
//      执行意图、晕墨减 1 层、决定下一个意图。
//   5. 任何时刻一方全灭，立即进入 kVictory 或 kDefeat。
class Battle final : private BattleContext {
 public:
  // seed：随机数种子。相同的参数、种子和命令序列一定得到相同的结果。
  Battle(std::vector<std::unique_ptr<PlayerCharacter>> players,
         std::vector<std::unique_ptr<Enemy>> enemies, std::uint32_t seed);
  ~Battle() override;

  // 场上同时存活的敌人上限，以及一场战斗里先后出场的敌人总数上限
  // （召唤类敌人不能无限召唤）。
  static constexpr std::size_t kMaxEnemiesAlive = 4;
  static constexpr std::size_t kMaxEnemiesTotal = 12;

  // 接上内容表，敌人才能塞废牌和召唤。必须在 Start() 之前调用。
  // content 必须比这场战斗活得久；summon_hp_percent 是召唤出来的敌人的
  // 生命百分比（多人联机时和开场的敌人一样放大）。
  void SetContent(const BattleContent* content, int summon_hp_percent = 100);

  // 启用「成字」玩法：这场战斗有一本字帖，字从 glyphs 里挑。必须在
  // Start() 之前调用。不调用就没有字帖，打出的牌不会触发任何字。
  void EnableCopybook(std::vector<const Glyph*> glyphs);

  // 开始战斗：洗牌，触发遗物的战斗开始钩子，敌人决定首个意图，
  // 然后进入第一个玩家阶段。
  void Start();

  // 提交一条命令。非法时返回原因，并保证能量、牌堆等状态完全没有变化。
  CommandResult Execute(const Command& command);

  // 只校验不执行。界面可以用它把打不出的牌置灰。
  RejectReason Validate(const Command& command) const;

  // 一名玩家离开了战斗（联机时掉线）：他的角色立刻倒下，其余的人接着打；
  // 如果剩下的人都已经结束回合，轮到敌人行动。战斗已经结束、编号无效或
  // 这名玩家已经倒下时什么都不做。
  void Forfeit(PlayerIndex player);

  BattlePhase phase() const { return phase_; }
  bool IsOver() const;
  BattleSnapshot Snapshot() const;
  const BattleLog& log() const { return log_; }
  // 订阅事件用。
  BattleLog& mutable_log() { return log_; }

  // 战斗结束后，冒险模式读取玩家剩余生命。
  const std::vector<std::unique_ptr<PlayerCharacter>>& players() const {
    return players_;
  }

 private:
  // ---- BattleContext 的实现 ----
  void DealDamage(Combatant& source, Combatant& target, int amount) override;
  void GainBlock(Combatant& target, int amount) override;
  void ApplyPoison(Combatant& source, Combatant& target, int stacks) override;
  int ConsumePoison(Combatant& target, int max_stacks) override;
  void AddStatus(Combatant& target, StatusType type, int stacks) override;
  int RemoveStatus(Combatant& target, StatusType type,
                   int max_stacks) override;
  void Heal(Combatant& target, int amount) override;
  void LoseHp(Combatant& target, int amount) override;
  void TriggerPoison(Combatant& target) override;
  void DrawCards(PlayerCharacter& player, int count) override;
  void GainEnergy(PlayerCharacter& player, int amount) override;
  void AddCardsToDiscard(PlayerCharacter& player, const std::string& card_id,
                         int count) override;
  Enemy* SummonEnemy(const std::string& enemy_id) override;
  void WriteNextStroke(PlayerCharacter& writer) override;
  void NoteRelicTriggered(const PlayerCharacter& owner,
                          const std::string& relic_name) override;
  int turn_number() const override { return turn_number_; }
  std::vector<Enemy*> AliveEnemies() override;
  int AliveEnemyCount() const override;
  std::vector<PlayerCharacter*> AlivePlayers() override;
  std::vector<const PlayerCharacter*> Players() const override;
  PlayerCharacter* PlayerAt(PlayerIndex index) override;
  PlayerCharacter& AllyOf(PlayerCharacter& player) override;
  Enemy* RandomAliveEnemy() override;

  // ---- 命令校验和执行（battle_commands.cc）----
  // 效果接收基类指针；遗物只关心这次是否指定了单个敌人。
  struct ActionTarget {
    Combatant* unit = nullptr;
    Enemy* enemy = nullptr;
    std::string name;  // 日志省略自己、群体和无目标。
  };
  RejectReason ValidatePass(std::size_t player_index, int target_index) const;
  RejectReason ValidateTarget(TargetType type, std::size_t player_index,
                              int target_index) const;
  ActionTarget SelectTarget(const Command& command, TargetType type);
  void ClearAllySelection();
  void PlayCard(const Command& command);
  void PassCard(const Command& command);
  // 用掉一颗墨丸：不花能量，不算出牌，不带笔画，不触发遗物。
  void UseItem(const Command& command);
  // 敌人下标是不是指向一个还活着的敌人。
  bool IsAliveEnemyIndex(int index) const;
  // player_index 的存活队友里当前生命最少的一名（相同时取编号小的），
  // 没有存活的队友时返回 -1。
  int DefaultTeammateIndex(std::size_t player_index) const;
  // 一条命令实际指向的队友：target_index 为 kNoTarget 时是
  // DefaultTeammateIndex；指定了就必须是一名存活的、不是自己的玩家。
  // 没有队友可选时返回 -1，指定得不对时返回 kBadTeammate。
  int ResolveTeammate(std::size_t player_index, int target_index) const;
  static constexpr int kBadTeammate = -2;

  // ---- 回合流程 ----
  void BeginPlayerPhase();
  void RunEnemyPhase();
  void EndTurn(PlayerIndex player);

  // ---- 成字 ----
  // writer 写一笔：any_stroke 为 false 时只有 stroke 正好是该写的那一笔才
  // 算数；为 true 时不论笔画直接写下。写完一个字就结算它的效果、触发
  // 遗物的「写完一个字」钩子，然后翻到下一个字。
  void WriteStroke(PlayerCharacter& writer, Stroke stroke, bool any_stroke);
  // 存活玩家的牌组里（不含消耗堆）每种笔画各有几张。字帖只挑写得出来的字。
  StrokeCounts AvailableStrokes() const;
  // 把字帖现在的字写进日志。skipped：是不是因为搁笔换的。
  void LogCurrentGlyph(bool skipped);
  // 单位自己的回合开始：先结算中毒，再清护盾，最后纸裂减 1 层。
  void StartOfTurnUpkeep(Combatant& unit);
  // 检查是否有一方全灭，是则切换到结束阶段并返回 true。
  bool CheckBattleEnd();
  // 所有存活玩家是否都已结束回合。
  bool AllPlayersEnded() const;
  // 某单位刚刚受到伤害后调用：如果它因此倒下，记录下来；倒下的是敌人时
  // 再触发它的 OnDeath 和各玩家遗物的「敌人倒下」钩子。
  void HandleDeath(Combatant& unit);

  // ---- 只读快照（battle_snapshot.cc）----
  PlayerSnapshot DescribePlayer(std::size_t index) const;
  EnemySnapshot DescribeEnemy(const Enemy& enemy) const;
  GlyphSnapshot DescribeGlyph(const Glyph* glyph) const;

  // 敌人此刻实际会打出的每段伤害，界面和日志预告用（规则见 EnemySnapshot）。
  int PreviewIntentDamage(const Enemy& enemy) const;
  // 把敌人的意图写成一行日志。
  std::string DescribeIntent(const Enemy& enemy) const;

  std::vector<std::unique_ptr<PlayerCharacter>> players_;
  std::vector<std::unique_ptr<Enemy>> enemies_;
  std::vector<bool> ended_turn_;  // 每名玩家本回合是否已结束
  std::vector<bool> passed_card_;  // 每名玩家本回合是否已经递过牌
  // 正在结算的这张牌（或墨丸）是谁打的、指定给了哪名队友。只在结算期间
  // 有值，AllyOf 靠它知道「队友」是哪一个。
  const PlayerCharacter* ally_chooser_ = nullptr;
  PlayerCharacter* chosen_ally_ = nullptr;
  std::mt19937 rng_;
  // 字帖挑字用的种子。和洗牌分开，启用字帖不会改变洗牌的结果。
  std::uint32_t copybook_seed_;
  std::unique_ptr<Copybook> copybook_;
  const BattleContent* content_ = nullptr;
  int summon_hp_percent_ = 100;
  BattleLog log_;
  BattlePhase phase_ = BattlePhase::kNotStarted;
  int turn_number_ = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_H_
