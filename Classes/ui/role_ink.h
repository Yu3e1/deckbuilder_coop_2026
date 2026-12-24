// 角色专属笔触。只读战斗事件和上一份快照，不依赖绘图引擎。
#ifndef CLASSES_UI_ROLE_INK_H_
#define CLASSES_UI_ROLE_INK_H_

#include "core/battle/battle_event.h"
#include "core/battle/battle_snapshot.h"
#include "core/character/characters.h"

namespace deckbuilder {

class RoleInk {
 public:
  enum class Mark { kNone, kWard, kVenom, kSeal, kFlame };

  // 角色由 id 识别，事件里的全名区分选择了同一角色的两位玩家。
  static Mark Choose(const PlayerSnapshot& player, const BattleEvent& event) {
    if (!player.alive || event.value <= 0) return Mark::kNone;
    switch (event.type) {
      case EventType::kBlockGained:
        if (player.character_id == Inkguard::kId && event.target == player.name)
          return Mark::kWard;
        break;
      case EventType::kPoisonApplied:
        if (player.character_id == Blightscribe::kId &&
            event.source == player.name)
          return Mark::kVenom;
        break;
      case EventType::kGlyphCompleted:
        // 不论谁落下最后一笔，场上每个存活的刻印师都触发叠印。
        if (player.character_id == SealCarver::kId) return Mark::kSeal;
        break;
      case EventType::kEnergyGained:
        if (player.character_id == LanternKeeper::kId &&
            event.target == player.name)
          return Mark::kFlame;
        break;
      default:
        break;
    }
    return Mark::kNone;
  }

  // 一个显示位置只保留一笔。按排定的播放时间判断，同帧收到的事件也能分开。
  bool Start(Mark mark, float at) {
    if (mark == Mark::kNone || at < until_) return false;
    mark_ = mark;
    until_ = at + Duration();
    return true;
  }

  // 叠印自带加盾，保留数值飘字，省去第二道通用盾光。
  bool ReplacesGuard(float at) const {
    return at < until_ && (mark_ == Mark::kWard || mark_ == Mark::kSeal);
  }

  static constexpr float Duration() { return 0.52f; }

 private:
  Mark mark_ = Mark::kNone;
  float until_ = 0.0f;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_ROLE_INK_H_
