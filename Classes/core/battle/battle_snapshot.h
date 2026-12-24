// 战斗快照：某一时刻战斗的全部可见状态，纯数据。
#ifndef CLASSES_CORE_BATTLE_BATTLE_SNAPSHOT_H_
#define CLASSES_CORE_BATTLE_BATTLE_SNAPSHOT_H_

#include <string>
#include <vector>

#include "core/common/types.h"
#include "core/enemy/enemy.h"

namespace deckbuilder {

enum class BattlePhase {
  kNotStarted,
  kPlayerTurn,  // 玩家阶段：两名玩家可同时出牌
  kEnemyTurn,   // 敌方阶段：结算中，不接受命令
  kVictory,
  kDefeat,
};

struct CardSnapshot {
  std::string id;
  std::string name;
  std::string description;
  int cost = 0;
  CardType type = CardType::kAttack;
  TargetType target_type = TargetType::kNone;
  CardRarity rarity = CardRarity::kStarter;
  bool upgraded = false;  // 是不是精修过的版本
  bool playable = true;   // 废牌「污页」不能打出
  PlayerIndex passed_by = kNoTarget;  // 仅在本回合的手牌中有效
  Stroke stroke = Stroke::kNone;  // 「成字」：这张牌带的笔画
};

struct RelicSnapshot {
  std::string id;
  std::string name;
  std::string description;
};

// 一颗还没用掉的墨丸。
struct ItemSnapshot {
  std::string id;
  std::string name;
  std::string description;
  TargetType target_type = TargetType::kNone;
};

struct PlayerSnapshot {
  std::string character_id;
  std::string name;
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  int poison = 0;
  int strength = 0;
  int daze = 0;      // 晕墨层数
  int fracture = 0;  // 纸裂层数
  int energy = 0;
  bool alive = true;
  bool ended_turn = false;  // 本回合是否已点结束
  int cards_played = 0;  // 本人本回合成功打出的牌数，供续灯与衔月的提示使用。
  bool passed_card = false;  // 本回合是否已经递过牌（每回合一次）
  bool assist_used = false;
  std::string pass_skill;
  std::string pass_effect;
  std::vector<CardSnapshot> hand;
  int draw_pile_size = 0;
  int discard_pile_size = 0;
  int exhaust_pile_size = 0;
  // 三个牌堆里每张牌的 id，给「查看牌堆」用。抽牌堆按 id 排过序，
  // 看不出接下来会抽到哪张；弃牌堆和消耗堆按进去的先后。
  std::vector<std::string> draw_pile_ids;
  std::vector<std::string> discard_pile_ids;
  std::vector<std::string> exhaust_pile_ids;
  std::vector<RelicSnapshot> relics;
  std::vector<ItemSnapshot> items;  // 身上的墨丸，按获得顺序
};

struct EnemySnapshot {
  std::string id;
  std::string name;
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  int poison = 0;
  int strength = 0;
  int daze = 0;
  int fracture = 0;
  bool alive = true;
  // 下一步行动，已锁定。intent.damage 是此刻实际会打出的每段伤害：
  // 已经算上敌人的蓄力和晕墨；单体攻击还算上了目标的纸裂。
  Intent intent;
  BossState boss_state = BossState::kNormal;
};

// 字帖上的一个字。
struct GlyphSnapshot {
  std::string name;             // 这个字，例如「永」
  std::vector<Stroke> strokes;  // 笔顺
  std::string effect;           // 写完之后的效果
};

// 「成字」玩法的进度（docs/design.md 3.6）。
struct CopybookSnapshot {
  // 字帖上现在有没有字。这场战斗没有启用「成字」，或者玩家的牌组一个字
  // 都写不出来时为 false，下面几项没有意义。
  bool active = false;
  GlyphSnapshot current;    // 正在写的字
  int progress = 0;         // 已经写了几笔
  GlyphSnapshot next;       // 下一个字
  int completed_count = 0;  // 这场战斗写完了几个字
};

// 界面只根据快照画图，不直接访问 Battle 里的对象。
// 好处：联机客机没有 Battle 对象，它收到主机发来的快照后，
// 可以用和单机完全相同的界面代码显示。
struct BattleSnapshot {
  BattlePhase phase = BattlePhase::kNotStarted;
  int turn_number = 0;
  std::vector<PlayerSnapshot> players;
  std::vector<EnemySnapshot> enemies;
  CopybookSnapshot copybook;
  int last_event_sequence = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_BATTLE_BATTLE_SNAPSHOT_H_
