// 字帖：「成字」玩法在一场战斗里的进度。
#ifndef CLASSES_CORE_GLYPH_COPYBOOK_H_
#define CLASSES_CORE_GLYPH_COPYBOOK_H_

#include <cstdint>
#include <map>
#include <random>
#include <vector>

#include "core/common/types.h"
#include "core/glyph/glyph.h"

namespace deckbuilder {

// 玩家牌组里每种笔画各有几张牌带着。没有的笔画可以不出现在表里。
using StrokeCounts = std::map<Stroke, int>;

// 一场战斗一本字帖，两名玩家共用。
//
// 规则（docs/design.md 3.6）：
// - 字帖上有一个「正在写的字」和一个「下一个字」。
// - 打出的牌带的笔画正好是正在写的字的下一笔，进度加一；不是就什么都
//   不发生（不罚，也不清进度）。
// - 写完最后一笔，字的效果生效，然后换成下一个字，再随机挑一个新的
//   「下一个字」。
// - 挑字时只挑「写得出来」的：这个字用到几次某种笔画，玩家的牌组里就至少
//   要有几张牌带着它（「火」有两撇，牌组里就得有两张带撇的牌）。
// - 搁笔：连续 kIdleTurnsBeforeSkip 个回合一笔都没写，就换成下一个字，
//   免得卡在一个写不下去的字上。
//
// 本类只管进度，不结算效果、不写日志：那是 Battle 的事。这样规则可以
// 脱离战斗单独测试。
class Copybook {
 public:
  static constexpr int kIdleTurnsBeforeSkip = 2;

  // pool：可能出现的字，不能含空指针。seed：挑字用的随机数种子。
  Copybook(std::vector<const Glyph*> pool, std::uint32_t seed);

  // 开始：挑出第一个字和下一个字。available 是玩家牌组里有的笔画。
  // 没有任何一个字写得出来时字帖是空的（current() 为 nullptr）。
  void Begin(const StrokeCounts& available);

  // 正在写的字和下一个字；字帖是空的时为 nullptr。
  const Glyph* current() const { return current_; }
  const Glyph* next() const { return next_; }
  // 正在写的字已经写了几笔。
  int progress() const { return progress_; }
  // 这场战斗一共写完了几个字。
  int completed_count() const { return completed_count_; }
  // 现在该写哪一笔；字帖是空的时为 Stroke::kNone。
  Stroke NextStroke() const;

  enum class WriteResult {
    kNoMatch,   // 笔画不对，或者字帖是空的：什么都没变
    kAdvanced,  // 写下了一笔
    kCompleted,  // 写下了最后一笔。调用方结算效果后要调用 TurnPage
  };
  // 尝试写一笔。
  WriteResult Write(Stroke stroke);
  // 不论笔画，直接写下该写的那一笔（通用牌「描红」）。
  WriteResult WriteNext();

  // 翻页：正在写的字换成下一个字，进度清零，再挑一个新的下一个字。
  // 写完一个字之后、以及搁笔时调用。
  void TurnPage(const StrokeCounts& available);

  // 玩家阶段开始时调用（第一个回合除外）。上个回合一笔都没写就记一次；
  // 连续记满 kIdleTurnsBeforeSkip 次时翻页并返回 true。
  bool OnTurnStart(const StrokeCounts& available);

 private:
  // 从写得出来的字里随机挑一个，尽量不挑 avoid。没有时返回 nullptr。
  const Glyph* Pick(const StrokeCounts& available, const Glyph* avoid);

  std::vector<const Glyph*> pool_;
  std::mt19937 rng_;
  const Glyph* current_ = nullptr;
  const Glyph* next_ = nullptr;
  int progress_ = 0;
  int completed_count_ = 0;
  bool wrote_this_turn_ = false;
  int idle_turns_ = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_GLYPH_COPYBOOK_H_
