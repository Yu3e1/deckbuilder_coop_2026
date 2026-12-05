#include "ui/card_view.h"

#include <algorithm>

#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

// 发灰的牌：纸和字都褪一层色。
const cocos2d::Color3B kFadedPaper(196, 192, 184);
const cocos2d::Color3B kFadedInk(96, 94, 90);
// 写在纸上的「稀有」：比泥金深，浅色的纸上才看得清。
const cocos2d::Color3B kRareOnPaper(156, 110, 24);

// 大牌面各处的尺寸以这个宽度为基准。
constexpr float kBaseWidth = 300.0f;

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          1.0f);
}

// 一张牌的底：圆角的边框，里面一张圆角的纸。
// inset 是纸离边框外沿的距离，footer 是底部留给调用方的那条窄带的高度
// （不含 inset）。返回的面板背景是透明的，仍然可以设成可点击。
constexpr char kGlowName[] = "card_glow";

cocos2d::ui::Layout* MakeCardBase(const cocos2d::Size& size,
                                  const cocos2d::Color3B& frame,
                                  const cocos2d::Color3B& paper, float inset,
                                  float footer, float radius) {
  auto* panel = cocos2d::ui::Layout::create();
  panel->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
  panel->setContentSize(size);

  // 鼠标指着这张牌时亮起来的一圈金色光晕，平时不显示（见 SetCardGlow）。
  auto* glow = cocos2d::Node::create();
  glow->setName(kGlowName);
  glow->setVisible(false);
  for (int layer = 1; layer <= 4; ++layer) {
    const float grow = 2.5f * static_cast<float>(layer);
    cocos2d::DrawNode* ring = MakeRoundedBox(
        cocos2d::Size(size.width + grow * 2, size.height + grow * 2),
        radius + grow, cocos2d::Color4F(1.0f, 0.82f, 0.42f, 0.10f));
    ring->setPosition(-grow, -grow);
    glow->addChild(ring);
  }
  panel->addChild(glow);

  // 牌下面的影子：三层由大到小叠出虚边，牌像是放在桌面上、灯在上方。
  for (int layer = 3; layer >= 1; --layer) {
    const float grow = 1.5f * static_cast<float>(layer);
    cocos2d::DrawNode* shadow = MakeRoundedBox(
        cocos2d::Size(size.width + grow * 2, size.height + grow * 2),
        radius + grow, cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.16f));
    shadow->setPosition(2.0f - grow, -4.0f - grow);
    panel->addChild(shadow);
  }

  panel->addChild(MakeRoundedBox(size, radius, ToColor4F(frame), 1.0f,
                                 ToColor4F(Shade(frame, -45))));
  const cocos2d::Size paper_size(size.width - inset * 2,
                                 size.height - inset * 2 - footer);
  cocos2d::DrawNode* sheet =
      MakeRoundedBox(paper_size, std::max(1.0f, radius - inset),
                     ToColor4F(paper), 1.0f, ToColor4F(Shade(paper, -60)));
  sheet->setPosition(inset, inset + footer);
  panel->addChild(sheet);

  // 纸面的明暗：上面受光偏亮，下面偏暗。圆角矩形只能画一种颜色，所以用
  // 几层高度递减的半透明圆角块叠出渐变，圆角和纸面对得上。
  const float sheet_radius = std::max(1.0f, radius - inset);
  constexpr int kLightLayers = 12;
  for (int layer = 0; layer < kLightLayers; ++layer) {
    const float part = 1.0f - static_cast<float>(layer) / kLightLayers;
    const cocos2d::Size lit(paper_size.width, paper_size.height * 0.42f * part);
    cocos2d::DrawNode* light = MakeRoundedBox(
        lit, sheet_radius, cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.016f));
    light->setPosition(inset, inset + footer + paper_size.height - lit.height);
    panel->addChild(light);
    const cocos2d::Size dark(paper_size.width, paper_size.height * 0.5f * part);
    cocos2d::DrawNode* dusk = MakeRoundedBox(
        dark, sheet_radius, cocos2d::Color4F(0.25f, 0.16f, 0.05f, 0.011f));
    dusk->setPosition(inset, inset + footer);
    panel->addChild(dusk);
  }
  return panel;
}

cocos2d::Color3B FrameColor(const CardFace& face) {
  if (face.selected) {
    return theme::kGold;
  }
  return face.dimmed ? theme::kAsh : CardColor(face.type);
}

std::string TypeLine(const CardFace& face, bool always_show_rarity) {
  std::string text = CardTypeName(face.type);
  if (always_show_rarity || face.rarity == CardRarity::kRare) {
    text += std::string(" · ") + ToName(face.rarity);
  }
  return text;
}

}  // namespace

void SetCardGlow(cocos2d::Node* card_panel, bool on) {
  if (cocos2d::Node* glow = card_panel->getChildByName(kGlowName)) {
    glow->setVisible(on);
  }
}

CardFace FaceOf(const Card& card) {
  CardFace face;
  face.cost = card.cost();
  face.name = card.name();
  face.description = card.Description();
  face.type = card.type();
  face.rarity = card.rarity();
  face.target_type = card.target_type();
  face.stroke = card.stroke();
  return face;
}

CardFace FaceOf(const CardSnapshot& card) {
  CardFace face;
  face.cost = card.cost;
  face.name = card.name;
  face.description = card.description;
  face.type = card.type;
  face.rarity = card.rarity;
  face.target_type = card.target_type;
  face.stroke = card.stroke;
  return face;
}

cocos2d::Color3B CardColor(CardType type) {
  switch (type) {
    case CardType::kAttack:
      return theme::kCinnabar;
    case CardType::kSkill:
      return theme::kIndigo;
    case CardType::kStatus:
      return theme::kPlum;
  }
  return theme::kIndigo;
}

cocos2d::ui::Layout* MakeCardPanel(const Card& card, const cocos2d::Size& size,
                                   bool dimmed) {
  CardFace face = FaceOf(card);
  face.dimmed = dimmed;
  const float scale = size.width / kBaseWidth;
  const float inset = 7.0f * scale;
  const float footer = 34.0f * scale;
  const cocos2d::Color3B ink = dimmed ? kFadedInk : theme::kInk;
  const cocos2d::Color3B soft = dimmed ? kFadedInk : theme::kInkSoft;
  cocos2d::ui::Layout* panel =
      MakeCardBase(size, FrameColor(face), dimmed ? kFadedPaper : theme::kPaper,
                   inset, footer, 14.0f * scale);

  const float seal_side = 46.0f * scale;
  cocos2d::Node* seal = MakeSeal(std::to_string(face.cost), seal_side,
                                 dimmed ? theme::kAsh : theme::kCinnabar);
  seal->setPosition(18.0f * scale, size.height - 18.0f * scale - seal_side);
  panel->addChild(seal);

  // 右上角：这张牌带的笔画（「成字」玩法）。
  const float badge_side = 40.0f * scale;
  if (face.stroke != Stroke::kNone) {
    cocos2d::ui::Layout* badge =
        MakeStrokeBadge(face.stroke, badge_side, false);
    badge->setPosition(cocos2d::Vec2(size.width - badge_side - 18.0f * scale,
                                     size.height - badge_side - 20.0f * scale));
    panel->addChild(badge);
  }

  auto* name = MakeTitle(face.name, 34.0f * scale, ink);
  name->setPosition(74.0f * scale, size.height - 62.0f * scale);
  FitLabelWidth(name, size.width - (74.0f + 18.0f + 46.0f) * scale);
  panel->addChild(name);

  auto* type = MakeLabel(
      TypeLine(face, true), 15.0f * scale,
      face.rarity == CardRarity::kRare && !dimmed ? kRareOnPaper : soft);
  type->setPosition(20.0f * scale, size.height - 92.0f * scale);
  panel->addChild(type);

  // 名字和说明之间的一道细线。
  auto* rule = cocos2d::DrawNode::create();
  rule->drawSegment(
      cocos2d::Vec2(18.0f * scale, size.height - 98.0f * scale),
      cocos2d::Vec2(size.width - 18.0f * scale, size.height - 98.0f * scale),
      0.6f, ToColor4F(Shade(theme::kPaperShade, -30)));
  panel->addChild(rule);

  auto* description = MakeLabel(face.description, 21.0f * scale, ink,
                                size.width - 40.0f * scale);
  description->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  description->setPosition(20.0f * scale, size.height - 108.0f * scale);
  panel->addChild(description);

  auto* target = MakeLabel(TargetHint(face.target_type), 15.0f * scale, soft);
  target->setPosition(20.0f * scale, inset + footer + 8.0f * scale);
  panel->addChild(target);

  return panel;
}

cocos2d::ui::Layout* MakeHandCard(const CardFace& face,
                                  const cocos2d::Size& size) {
  const float inset = 4.0f;
  const cocos2d::Color3B ink = face.dimmed ? kFadedInk : theme::kInk;
  const cocos2d::Color3B soft = face.dimmed ? kFadedInk : theme::kInkSoft;
  cocos2d::ui::Layout* panel = MakeCardBase(
      size, FrameColor(face), face.dimmed ? kFadedPaper : theme::kPaper, inset,
      0.0f, 9.0f);

  const float seal_side = 26.0f;
  cocos2d::Node* seal = MakeSeal(std::to_string(face.cost), seal_side,
                                 face.dimmed ? theme::kAsh : theme::kCinnabar);
  seal->setPosition(9.0f, size.height - 9.0f - seal_side);
  panel->addChild(seal);

  auto* name = MakeTitle(face.name, 21.0f, ink);
  name->setPosition(39.0f, size.height - 34.0f);
  FitLabelWidth(name, size.width - 39.0f - 8.0f);
  panel->addChild(name);

  auto* type = MakeLabel(
      TypeLine(face, false), 12.0f,
      face.rarity == CardRarity::kRare && !face.dimmed ? kRareOnPaper : soft);
  type->setPosition(10.0f, size.height - 56.0f);
  panel->addChild(type);

  // 这张牌带的笔画；正好是字帖的下一笔时变成金色。
  if (face.stroke != Stroke::kNone) {
    cocos2d::ui::Layout* badge =
        MakeStrokeBadge(face.stroke, 22.0f, face.stroke_wanted);
    badge->setPosition(cocos2d::Vec2(size.width - 31.0f, size.height - 61.0f));
    panel->addChild(badge);
  }

  auto* description =
      MakeLabel(face.description, 13.0f, ink, size.width - 20.0f);
  description->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  description->setPosition(10.0f, size.height - 66.0f);
  panel->addChild(description);

  auto* target = MakeLabel(TargetHint(face.target_type), 11.0f, soft);
  target->setPosition(10.0f, 9.0f);
  panel->addChild(target);

  return panel;
}

cocos2d::ui::Layout* MakeSmallCard(const Card& card, const cocos2d::Size& size,
                                   const cocos2d::Color3B& frame) {
  cocos2d::ui::Layout* panel =
      MakeCardBase(size, frame, theme::kPaper, 3.0f, 0.0f, 7.0f);

  const float seal_side = 20.0f;
  cocos2d::Node* seal =
      MakeSeal(std::to_string(card.cost()), seal_side, theme::kCinnabar);
  seal->setPosition(7.0f, size.height - 7.0f - seal_side);
  panel->addChild(seal);

  const bool has_stroke = card.stroke() != Stroke::kNone;
  auto* name = MakeTitle(card.name(), 18.0f, theme::kInk);
  name->setPosition(31.0f, size.height - 27.0f);
  FitLabelWidth(name, size.width - 31.0f - (has_stroke ? 30.0f : 8.0f));
  panel->addChild(name);

  if (has_stroke) {
    cocos2d::ui::Layout* badge = MakeStrokeBadge(card.stroke(), 20.0f, false);
    badge->setPosition(cocos2d::Vec2(size.width - 27.0f, size.height - 27.0f));
    panel->addChild(badge);
  }

  auto* description =
      MakeLabel(card.Description(), 12.0f, theme::kInk, size.width - 16.0f);
  description->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  description->setPosition(8.0f, size.height - 31.0f);
  panel->addChild(description);

  return panel;
}

}  // namespace deckbuilder
