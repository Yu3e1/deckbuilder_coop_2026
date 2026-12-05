// 「成字」玩法里的一个字：笔顺，以及写完之后触发的效果。
#ifndef CLASSES_CORE_GLYPH_GLYPH_H_
#define CLASSES_CORE_GLYPH_GLYPH_H_

#include <memory>
#include <string>
#include <vector>

#include "core/common/types.h"
#include "core/effect/effect.h"

namespace deckbuilder {

// 写完一个字之后，它的效果落在谁身上。
enum class GlyphScope {
  // 每名存活的玩家各结算一次（护盾、抽牌、能量这类给自己的好处）。
  // 双人合作时两个人都受益，所以谁来写最后一笔不用争。
  kEachPlayer,
  // 只结算一次，算在写下最后一笔的玩家头上（打敌人、给敌人上状态）。
  kWriter,
};

// 一个字的定义。创建后不可修改，整个程序共用一份（和 Card 一样）。
//
// 效果直接复用卡牌的 Effect：字和牌一样是「一组按顺序结算的效果」，
// 所以写完「火」对所有敌人造成伤害，走的就是 DamageAllEffect 那段代码，
// 蓄力、晕墨、纸裂的规则自然一致。新增一个字不需要新的结算代码。
class Glyph {
 public:
  // strokes 不能为空，也不能含 Stroke::kNone，否则抛出
  // std::invalid_argument。效果必须是不需要指定敌人的那几种（群体效果
  // 或者作用在自己身上的效果）。
  Glyph(std::string id, std::string name, std::vector<Stroke> strokes,
        GlyphScope scope, std::vector<std::unique_ptr<Effect>> effects);

  const std::string& id() const { return id_; }
  // 这个字本身，例如「永」。
  const std::string& name() const { return name_; }
  // 笔顺：必须按这个顺序一笔一笔写。
  const std::vector<Stroke>& strokes() const { return strokes_; }
  GlyphScope scope() const { return scope_; }

  // 笔顺写成一行，例如「点 横 竖 撇 捺」。
  std::string StrokeText() const;
  // 写完之后的效果，由各 Effect 的描述拼成，例如「获得 5 点护盾」。
  std::string Description() const;

  // 写完了：结算效果。writer 是写下最后一笔的玩家。
  void Complete(BattleContext& ctx, PlayerCharacter& writer) const;

 private:
  std::string id_;
  std::string name_;
  std::vector<Stroke> strokes_;
  GlyphScope scope_;
  std::vector<std::unique_ptr<Effect>> effects_;
};

// 全部的字（docs/design.md 1.6）。整个程序共用一份。
const std::vector<std::unique_ptr<const Glyph>>& AllGlyphs();

// 同一份列表的指针形式，交给 Battle::EnableCopybook 用。
std::vector<const Glyph*> AllGlyphPointers();

}  // namespace deckbuilder

#endif  // CLASSES_CORE_GLYPH_GLYPH_H_
