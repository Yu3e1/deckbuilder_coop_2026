#include "ui/card_view.h"

#include <algorithm>

#include "core/content/game_content.h"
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
  if (auto* paper_art = MakeJadePart(JadePart::Paper, paper_size)) {
    paper_art->setPosition(size.width / 2, (size.height + footer) / 2);
    if (paper == kFadedPaper) paper_art->setColor({207, 209, 213});
    panel->addChild(paper_art);
    return panel;
  }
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
  return face.dimmed ? theme::kAsh : CardColor(face);
}

// 独立于规则层的攻击、技能和废牌分类。精修版沿用基础牌的标识。
enum class Role { Attack, Guard, Both, Support, Poison, Junk };

Role RoleOf(const CardFace& face) {
  const auto id = face.id.substr(0, face.id.find('+'));
  if (face.type == CardType::kStatus) return Role::Junk;
  if (id == "press_strike" || id == "guard_iron" || id == "guard_rebound" ||
      id == "guard_cliff" || id == "lamp_ember") return Role::Both;
  if (face.type == CardType::kAttack) return Role::Attack;
  if (id == "guard_armor" || id == "guard_ridge" || id == "guard_mountain" ||
      id == "seal_border" || id == "seal_mirror" || id == "lamp_kindle" ||
      id == "lamp_veil" || id == "lamp_oil") return Role::Guard;
  if (id == "paper_press" || id == "grind_ink" || id == "bronze_wall" ||
      id == "shield_ally" || id == "ink_screen" || id == "ink_hold" ||
      id == "amass" || id == "gather_force" || id == "sidestep" ||
      id == "siphon" || id == "cover_ally" || id == "veil" ||
      id == "blank_space" || id == "clean_hands" || id == "one_heart" ||
      (id == "unroll" && face.id != id)) return Role::Guard;
  if (id == "corrode" || id == "suffuse" || id == "seep" ||
      id == "catalyze" || id == "flare_up" || id == "deep_rot" ||
      id == "miasma" || id == "blight_dew" || id == "blight_mist" ||
      id == "blight_hundred" || id == "blight_abyss") return Role::Poison;
  return Role::Support;
}

const char* RoleName(const CardFace& face) {
  switch (RoleOf(face)) {
    case Role::Attack: return "攻击";
    case Role::Guard: return "防御";
    case Role::Both: return "攻防";
    case Role::Support: return "辅助";
    case Role::Poison: return "施毒";
    case Role::Junk: return "废牌";
  }
  return "";
}

void DrawBadge(cocos2d::Node* panel, const CardFace& face, float y) {
  const auto role = RoleOf(face);
  const auto color = ToColor4F(face.dimmed ? kFadedInk : CardColor(face));
  auto* mark = cocos2d::DrawNode::create();
  mark->setPosition(17, y);
  using V = cocos2d::Vec2;
  if (role == Role::Guard || role == Role::Both) {
    const V shield[] = {{-6,4},{0,6},{6,4},{5,-2},{0,-7},{-5,-2}};
    mark->drawSolidPoly(shield, 6, color);
    mark->drawSegment(V(0,3),V(0,-4),0.75f,ToColor4F(theme::kPaper));
  }
  if (role == Role::Attack || role == Role::Both) {
    mark->drawSegment(V(-5,-5),V(5,5),1.4f,color);
    mark->drawSegment(V(-6,0),V(0,-6),1.1f,color);
    mark->drawTriangle(V(6,6),V(2,5),V(5,2),color);
  } else if (role == Role::Poison) {
    mark->drawSolidCircle(V(0,-2),4,0,16,color);
    mark->drawTriangle(V(0,7),V(-4,-1),V(4,-1),color);
  } else if (role == Role::Support) {
    mark->drawSegment(V(-5,0),V(5,0),1.7f,color);
    mark->drawSegment(V(0,5),V(0,-5),1.7f,color);
  } else if (role == Role::Junk) {
    mark->drawSegment(V(-4,4),V(4,-4),1.4f,color);
    mark->drawSegment(V(-4,-4),V(4,4),1.4f,color);
  }
  panel->addChild(mark);
}

void AddIllustration(cocos2d::Node* panel, const CardFace& face,
                     float center_x, float top, float bottom) {
  if (top - bottom < 17) return;
  const auto id = face.id.substr(0, face.id.find('+'));
  int tile = 6;
  switch (RoleOf(face)) {
    case Role::Attack: tile = 5; break;
    case Role::Guard: tile = 4; break;
    case Role::Both: tile = 3; break;
    case Role::Poison: tile = 7; break;
    case Role::Junk: tile = 8; break;
    case Role::Support: break;
  }
  if (id == "paper_press") tile = 0;
  if (id == "needle" || id == "brushstroke") tile = 1;
  if (id == "grind_ink") tile = 2;
  if (id == "guard_strike") tile = 3;
  // 九幅插画共用一张透明纹理，坐标按原画宽度归一化。
  const cocos2d::Rect cells[] = {
    {10,110,404,224},{430,5,410,414},{844,46,402,338},
    {4,426,390,391},{416,423,421,396},{851,423,400,395},
    {8,870,400,350},{416,831,416,420},{844,851,409,390}};
  auto* tex = cocos2d::Director::getInstance()->getTextureCache()->addImage(
      "images/card_inks.png");
  if (!tex) return;
  const float unit = tex->getContentSize().width / 1254.0f;
  const auto& rect = cells[tile];
  auto* art = cocos2d::Sprite::createWithTexture(tex, cocos2d::Rect(
      rect.origin.x*unit, rect.origin.y*unit, rect.size.width*unit, rect.size.height*unit));
  if (!art) return;
  const auto size = art->getContentSize();
  art->setScale(std::min((center_x*2-24)/size.width,(top-bottom)/size.height));
  art->setPosition(center_x, (top+bottom)*0.5f);
  art->setOpacity(face.dimmed ? 115 : 255);
  panel->addChild(art);
}

std::string TypeLine(const CardFace& face, bool always_show_rarity) {
  std::string text = RoleName(face);
  if (always_show_rarity || face.rarity == CardRarity::kRare) {
    text += std::string(" · ") + ToName(face.rarity);
  }
  if (always_show_rarity) {
    const auto& library = GameContent::Instance().cards();
    if (library.Contains(face.id)) {
      const auto& owner = library.Get(face.id).traits().signature;
      if (!owner.empty()) text += " · " + owner + "专属";
    }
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
  face.id = card.id();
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
  face.id = card.id;
  face.cost = card.cost;
  face.name = card.name;
  face.description = card.description;
  face.type = card.type;
  face.rarity = card.rarity;
  face.target_type = card.target_type;
  face.stroke = card.stroke;
  return face;
}

cocos2d::Color3B CardColor(const CardFace& face) {
  switch (RoleOf(face)) {
    case Role::Attack: return {163, 41, 27};
    case Role::Guard: return {18, 100, 83};
    case Role::Both: return {138, 77, 14};
    case Role::Support: return {43, 76, 129};
    case Role::Poison: return {103, 52, 124};
    case Role::Junk: return {78, 73, 67};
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
                                 dimmed ? theme::kAsh : CardColor(face));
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
  FitLabelWidth(type, size.width - 40.0f * scale);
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
  const float top = size.height - 108.0f * scale;
  const float text_y = std::min(top, std::max(size.height * 0.43f,
      description->getContentSize().height + inset + footer + 34 * scale));
  AddIllustration(panel, face, size.width / 2, top, text_y + 4);
  description->setPosition(20.0f * scale, text_y);
  panel->addChild(description);

  auto* target = MakeLabel(TargetHint(face.target_type), 15.0f * scale, soft);
  target->setPosition(24.0f * scale, inset + footer + 12.0f * scale);
  panel->addChild(target);

  return panel;
}

cocos2d::ui::Layout* MakeHandCard(const CardFace& face,
                                  const cocos2d::Size& size) {
  const float inset = 2.5f;
  const cocos2d::Color3B ink = face.dimmed ? kFadedInk : theme::kInk;
  const cocos2d::Color3B soft = face.dimmed ? kFadedInk : theme::kInkSoft;
  cocos2d::ui::Layout* panel = MakeCardBase(
      size, FrameColor(face), face.dimmed ? kFadedPaper : theme::kPaper, inset,
      0.0f, 9.0f);

  const float seal_side = 25.0f;
  cocos2d::Node* seal = MakeSeal(std::to_string(face.cost), seal_side,
                                 face.dimmed ? theme::kAsh : CardColor(face));
  // 费用印略有偏转，文字与牌名之间留出间距。
  seal->setRotation(-4.0f);
  seal->setPosition(10.0f, size.height - 11.0f - seal_side);
  panel->addChild(seal);

  auto* name = MakeTitle(face.name, 21.0f, ink);
  name->setPosition(39.0f, size.height - 34.0f);
  FitLabelWidth(name, size.width - 39.0f - 8.0f);
  panel->addChild(name);

  auto* type = MakeLabel(
      TypeLine(face, false), 12.0f,
      face.dimmed ? soft : CardColor(face));
  DrawBadge(panel, face, size.height - 48.0f);
  type->setPosition(27.0f, size.height - 56.0f);
  FitLabelWidth(type, size.width - 61.0f);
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
  const float top = size.height - 65;
  const float room = top - 29;
  const float h = description->getContentSize().height;
  const float text_top = std::min(top, std::max(78.0f, h + 30.0f));
  if (h > room) description->setScale(room / h);
  AddIllustration(panel, face, size.width / 2, top, text_top + 3);
  description->setPosition(10.0f, text_top);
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
      MakeSeal(std::to_string(card.cost()), seal_side, CardColor(FaceOf(card)));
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
