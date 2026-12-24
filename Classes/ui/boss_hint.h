// 根据快照给首领意图补充提示，不依赖绘图引擎。
#ifndef CLASSES_UI_BOSS_HINT_H_
#define CLASSES_UI_BOSS_HINT_H_

#include <string>

#include "core/battle/battle_snapshot.h"

namespace deckbuilder {

class BossHint {
 public:
  enum class Sign { kNone, kMoon, kSeal };
  enum class Effect { kNone, kCrack, kSurge, kMoonBreak, kSealBreak };

  static BossHint Read(const EnemySnapshot& enemy,
                       const BattleSnapshot& battle);
  // 只在状态变化时播放。刚进场或重连时直接画当前状态。
  Effect ChangeFrom(const BossHint& old) const;
  bool operator==(const BossHint& other) const;

  bool boss = false;
  bool stele = false;
  bool second = false;
  bool danger = false;
  bool broken = false;
  Sign sign = Sign::kNone;
  int progress = 0;
  int total = 0;
  std::string note;    // 招式旁边的一行短提示
  std::string detail;  // 鼠标悬停时显示
};

}  // namespace deckbuilder
#endif  // CLASSES_UI_BOSS_HINT_H_
