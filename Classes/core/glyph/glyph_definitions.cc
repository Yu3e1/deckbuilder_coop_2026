// 全部的字（数据）。笔顺是简化过的：只取横、竖、撇、捺、点五种基本笔画，
// 钩、折、提并入相近的一种，所以和真实的笔顺不完全一样。
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/effect/effects.h"
#include "core/glyph/glyph.h"

namespace deckbuilder {

namespace {

using EffectList = std::vector<std::unique_ptr<Effect>>;

template <typename EffectT, typename... Args>
std::unique_ptr<Effect> Make(Args&&... args) {
  return std::unique_ptr<Effect>(new EffectT(std::forward<Args>(args)...));
}

template <typename... Ts>
EffectList Effects(Ts... effects) {
  EffectList list;
  const int expand[] = {0, (list.push_back(std::move(effects)), 0)...};
  (void)expand;
  return list;
}

const Stroke kHeng = Stroke::kHeng;
const Stroke kShu = Stroke::kShu;
const Stroke kPie = Stroke::kPie;
const Stroke kNa = Stroke::kNa;
const Stroke kDian = Stroke::kDian;
const GlyphScope kEach = GlyphScope::kEachPlayer;
const GlyphScope kWriter = GlyphScope::kWriter;

std::unique_ptr<const Glyph> Define(const char* id, const char* name,
                                    std::vector<Stroke> strokes,
                                    GlyphScope scope, EffectList effects) {
  return std::unique_ptr<const Glyph>(
      new Glyph(id, name, std::move(strokes), scope, std::move(effects)));
}

std::vector<std::unique_ptr<const Glyph>> BuildGlyphs() {
  std::vector<std::unique_ptr<const Glyph>> glyphs;

  // 不需要「竖」的六个字：只带初始牌组也写得出来。
  glyphs.push_back(
      Define("ren", "人", {kPie, kNa}, kEach, Effects(Make<DrawEffect>(1))));
  glyphs.push_back(Define("da", "大", {kHeng, kPie, kNa}, kWriter,
                          Effects(Make<DamageAllEffect>(5))));
  glyphs.push_back(Define("zhi", "之", {kDian, kHeng, kNa}, kWriter,
                          Effects(Make<PoisonAllEffect>(3))));
  glyphs.push_back(Define("wen", "文", {kDian, kHeng, kPie, kNa}, kEach,
                          Effects(Make<DrawEffect>(2))));
  glyphs.push_back(Define("huo", "火", {kDian, kPie, kPie, kNa}, kWriter,
                          Effects(Make<DamageAllEffect>(9))));
  glyphs.push_back(
      Define("tai", "太", {kHeng, kPie, kNa, kDian}, kEach,
             Effects(Make<GainEnergyEffect>(1), Make<DrawEffect>(1))));

  // 需要「竖」的六个字：牌组里有了带竖的牌才会出现。
  glyphs.push_back(
      Define("shi", "十", {kHeng, kShu}, kEach, Effects(Make<BlockEffect>(5))));
  glyphs.push_back(
      Define("xia", "下", {kHeng, kShu, kDian}, kWriter,
             Effects(Make<ApplyStatusAllEffect>(StatusType::kDaze, 1))));
  glyphs.push_back(Define("tu", "土", {kHeng, kShu, kHeng}, kEach,
                          Effects(Make<BlockEffect>(9))));
  glyphs.push_back(Define("mu", "木", {kHeng, kShu, kPie, kNa}, kEach,
                          Effects(Make<BlockEffect>(6), Make<DrawEffect>(1))));
  glyphs.push_back(
      Define("wang", "王", {kHeng, kHeng, kShu, kHeng}, kWriter,
             Effects(Make<ApplyStatusAllEffect>(StatusType::kFracture, 2))));
  glyphs.push_back(Define("yong", "永", {kDian, kHeng, kShu, kPie, kNa}, kEach,
                          Effects(Make<GainStatusEffect>(StatusType::kStrength,
                                                         2, "获得 2 层蓄力"))));
  return glyphs;
}

}  // namespace

const std::vector<std::unique_ptr<const Glyph>>& AllGlyphs() {
  // 函数内的静态对象：第一次用到时才创建，C++11 起保证只创建一次。
  static const std::vector<std::unique_ptr<const Glyph>> glyphs = BuildGlyphs();
  return glyphs;
}

std::vector<const Glyph*> AllGlyphPointers() {
  std::vector<const Glyph*> pointers;
  for (const auto& glyph : AllGlyphs()) {
    pointers.push_back(glyph.get());
  }
  return pointers;
}

}  // namespace deckbuilder
