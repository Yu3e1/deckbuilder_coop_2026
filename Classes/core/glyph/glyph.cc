#include "core/glyph/glyph.h"

#include <stdexcept>
#include <utility>

#include "core/battle/battle_context.h"
#include "core/character/player_character.h"

namespace deckbuilder {

Glyph::Glyph(std::string id, std::string name, std::vector<Stroke> strokes,
             GlyphScope scope, std::vector<std::unique_ptr<Effect>> effects)
    : id_(std::move(id)),
      name_(std::move(name)),
      strokes_(std::move(strokes)),
      scope_(scope),
      effects_(std::move(effects)) {
  if (strokes_.empty()) {
    throw std::invalid_argument("Glyph: no strokes: " + id_);
  }
  for (const Stroke stroke : strokes_) {
    if (stroke == Stroke::kNone) {
      throw std::invalid_argument("Glyph: empty stroke in: " + id_);
    }
  }
}

std::string Glyph::StrokeText() const {
  std::string text;
  for (const Stroke stroke : strokes_) {
    if (!text.empty()) {
      text += " ";
    }
    text += ToName(stroke);
  }
  return text;
}

std::string Glyph::Description() const {
  std::string text;
  for (const auto& effect : effects_) {
    if (!text.empty()) {
      text += "，";
    }
    text += effect->Describe();
  }
  return text;
}

void Glyph::Complete(BattleContext& ctx, PlayerCharacter& writer) const {
  if (scope_ == GlyphScope::kWriter) {
    for (const auto& effect : effects_) {
      effect->Apply(ctx, writer, nullptr);
    }
    return;
  }
  // AlivePlayers() 返回的是一份列表，效果让某名玩家倒下也不影响遍历。
  for (PlayerCharacter* player : ctx.AlivePlayers()) {
    for (const auto& effect : effects_) {
      effect->Apply(ctx, *player, player);
    }
  }
}

}  // namespace deckbuilder
