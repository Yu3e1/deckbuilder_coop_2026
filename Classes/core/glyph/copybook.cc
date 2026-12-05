#include "core/glyph/copybook.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace deckbuilder {

constexpr int Copybook::kIdleTurnsBeforeSkip;

namespace {

// 牌组里的笔画够不够写这个字：字里用到几次，牌组里就要有几张。
bool Writable(const Glyph& glyph, const StrokeCounts& available) {
  StrokeCounts needed;
  for (const Stroke stroke : glyph.strokes()) {
    ++needed[stroke];
  }
  for (const auto& entry : needed) {
    const auto found = available.find(entry.first);
    if (found == available.end() || found->second < entry.second) {
      return false;
    }
  }
  return true;
}

}  // namespace

Copybook::Copybook(std::vector<const Glyph*> pool, std::uint32_t seed)
    : pool_(std::move(pool)), rng_(seed) {
  for (const Glyph* glyph : pool_) {
    if (glyph == nullptr) {
      throw std::invalid_argument("Copybook: null glyph in pool");
    }
  }
}

void Copybook::Begin(const StrokeCounts& available) {
  progress_ = 0;
  completed_count_ = 0;
  wrote_this_turn_ = false;
  idle_turns_ = 0;
  current_ = Pick(available, nullptr);
  next_ = current_ == nullptr ? nullptr : Pick(available, current_);
}

Stroke Copybook::NextStroke() const {
  if (current_ == nullptr) {
    return Stroke::kNone;
  }
  return current_->strokes()[static_cast<std::size_t>(progress_)];
}

Copybook::WriteResult Copybook::Write(Stroke stroke) {
  if (current_ == nullptr || stroke == Stroke::kNone ||
      stroke != NextStroke()) {
    return WriteResult::kNoMatch;
  }
  return WriteNext();
}

Copybook::WriteResult Copybook::WriteNext() {
  if (current_ == nullptr) {
    return WriteResult::kNoMatch;
  }
  ++progress_;
  wrote_this_turn_ = true;
  if (static_cast<std::size_t>(progress_) < current_->strokes().size()) {
    return WriteResult::kAdvanced;
  }
  ++completed_count_;
  return WriteResult::kCompleted;
}

void Copybook::TurnPage(const StrokeCounts& available) {
  progress_ = 0;
  idle_turns_ = 0;
  // 「下一个字」是之前挑好的，轮到它时可能已经写不出来了（带那种笔画的
  // 牌被消耗了），这时重新挑。
  if (next_ != nullptr && Writable(*next_, available)) {
    current_ = next_;
  } else {
    current_ = Pick(available, current_);
  }
  next_ = current_ == nullptr ? nullptr : Pick(available, current_);
}

bool Copybook::OnTurnStart(const StrokeCounts& available) {
  const bool wrote = wrote_this_turn_;
  wrote_this_turn_ = false;
  if (current_ == nullptr) {
    return false;
  }
  if (wrote) {
    idle_turns_ = 0;
    return false;
  }
  ++idle_turns_;
  if (idle_turns_ < kIdleTurnsBeforeSkip) {
    return false;
  }
  TurnPage(available);
  return true;
}

const Glyph* Copybook::Pick(const StrokeCounts& available, const Glyph* avoid) {
  std::vector<const Glyph*> candidates;
  for (const Glyph* glyph : pool_) {
    if (glyph != avoid && Writable(*glyph, available)) {
      candidates.push_back(glyph);
    }
  }
  if (candidates.empty()) {
    // 只有 avoid 一个字写得出来时，只好再用它。
    return avoid != nullptr && Writable(*avoid, available) ? avoid : nullptr;
  }
  // 直接取模，不用 std::uniform_int_distribution：同一个种子在任何编译器
  // 下都挑出同样的字。
  return candidates[static_cast<std::size_t>(rng_() % candidates.size())];
}

}  // namespace deckbuilder
