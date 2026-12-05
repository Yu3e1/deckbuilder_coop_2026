#include "ui/pill_view.h"

#include <cstddef>

#include "ui/glossary.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

struct PillColor {
  const char* id;
  cocos2d::Color3B color;
};

// 每种墨丸的颜色。表里没有的（以后新加的）用最后那个灰色。
const PillColor kColors[] = {
    {"pill_cinnabar", cocos2d::Color3B(176, 58, 44)},
    {"pill_ink", cocos2d::Color3B(52, 82, 130)},
    {"pill_life", cocos2d::Color3B(70, 124, 84)},
    {"pill_clear", cocos2d::Color3B(60, 124, 128)},
    {"pill_vigor", cocos2d::Color3B(176, 124, 36)},
    {"pill_blight", cocos2d::Color3B(112, 72, 124)},
    {"pill_crack", cocos2d::Color3B(132, 98, 52)},
    {"pill_daze", cocos2d::Color3B(84, 96, 118)},
    {"pill_stroke", cocos2d::Color3B(58, 54, 50)},
};
const cocos2d::Color3B kUnknownColor(96, 92, 86);

cocos2d::Color3B ColorFor(const std::string& item_id) {
  for (const PillColor& entry : kColors) {
    if (item_id == entry.id) {
      return entry.color;
    }
  }
  return kUnknownColor;
}

// 第一个字占几个字节（UTF-8）。
std::size_t FirstCharBytes(const std::string& text) {
  if (text.empty()) {
    return 0;
  }
  const unsigned char lead = static_cast<unsigned char>(text[0]);
  const std::size_t bytes = lead >= 0xF0   ? 4
                            : lead >= 0xE0 ? 3
                            : lead >= 0xC0 ? 2
                                           : 1;
  return bytes < text.size() ? bytes : text.size();
}

cocos2d::Color4F Shade(const cocos2d::Color3B& color, float factor,
                       float alpha = 1.0f) {
  const auto channel = [factor](unsigned char value) {
    const float scaled = static_cast<float>(value) / 255.0f * factor;
    return scaled > 1.0f ? 1.0f : scaled;
  };
  return cocos2d::Color4F(channel(color.r), channel(color.g), channel(color.b),
                          alpha);
}

}  // namespace

cocos2d::Node* MakePill(const std::string& item_id, const std::string& name,
                        float diameter, bool selected) {
  auto* node = cocos2d::Node::create();
  node->setContentSize(cocos2d::Size(diameter, diameter));
  const float radius = diameter / 2;
  const cocos2d::Vec2 center(radius, radius);
  const cocos2d::Color3B color = ColorFor(item_id);

  auto* body = cocos2d::DrawNode::create();
  // 从下到上：一点影子、深色的边、药丸本身、左上角一块高光。
  body->drawSolidCircle(center + cocos2d::Vec2(1.5f, -2.5f), radius, 0.0f, 32,
                        cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.35f));
  if (selected) {
    body->drawSolidCircle(center, radius + 3.0f, 0.0f, 32,
                          cocos2d::Color4F(0.95f, 0.78f, 0.36f, 1.0f));
  }
  body->drawSolidCircle(center, radius, 0.0f, 32, Shade(color, 0.55f));
  body->drawSolidCircle(center, radius - 2.0f, 0.0f, 32, Shade(color, 1.0f));
  body->drawSolidCircle(center + cocos2d::Vec2(-radius * 0.3f, radius * 0.32f),
                        radius * 0.34f, 0.0f, 20, Shade(color, 1.5f, 0.55f));
  node->addChild(body);

  auto* glyph = MakeTitle(name.substr(0, FirstCharBytes(name)),
                          diameter * 0.52f, cocos2d::Color3B(244, 236, 216));
  glyph->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  glyph->setPosition(center.x, center.y - diameter * 0.02f);
  node->addChild(glyph);
  return node;
}

std::string PillTip(const std::string& name, const std::string& description,
                    const std::string& how_to_use) {
  std::string text = "【" + name + "】" + description;
  const std::string notes = KeywordNotes(description);
  if (!notes.empty()) {
    text += "\n" + notes;
  }
  text += "\n墨丸：用一次就没有了。不花能量，不算出牌，最多带 3 颗";
  if (!how_to_use.empty()) {
    text += "\n" + how_to_use;
  }
  return text;
}

}  // namespace deckbuilder
