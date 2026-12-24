#include "ui/unit_view.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>
#include <vector>

#include "core/common/types.h"
#include "ui/boss_ink.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

constexpr float kPi = 3.14159265f;
// 普通大小的形象的半径。
constexpr float kBaseRadius = 62.0f;
// 形象的圆心比「脚」高出半径再加这么多。
constexpr float kFootGap = 8.0f;
// 人物图的高度是半径的这么多倍（宽度是高度的四分之三，和圆牌差不多宽）。
constexpr float kArtHeightPerRadius = 2.7f;
// 脚下那一列（血条、名字、状态、小字）从原点往下占的高度。
constexpr float kColumnDepth = 96.0f;
// 意图图标的边长，和图标右边数字的字号。
constexpr float kIconSide = 26.0f;
constexpr float kIconFont = 19.0f;
// 换内容的延时动作用这个标记，新的内容来了可以把旧的取消掉。
constexpr int kFaceActionTag = 101;

const cocos2d::Color3B kIntentText(240, 210, 110);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kPoisonChip(74, 112, 62);
const cocos2d::Color3B kStrengthChip(160, 96, 40);
const cocos2d::Color3B kDebuffChip(104, 78, 118);
const cocos2d::Color3B kBladeColor(236, 228, 212);
const cocos2d::Color3B kEnergyColor(168, 118, 36);
// 脚下那圈光的颜色：我方暖、敌方冷。
const cocos2d::Color3B kAllySide(206, 96, 60);
const cocos2d::Color3B kEnemySide(70, 128, 150);

// 敌人的墨色从这几种里按名字挑一种，同一种敌人每次颜色相同。
const cocos2d::Color3B kEnemyTints[] = {
    cocos2d::Color3B(150, 52, 42),  cocos2d::Color3B(74, 112, 62),
    cocos2d::Color3B(56, 86, 132),  cocos2d::Color3B(110, 76, 132),
    cocos2d::Color3B(150, 110, 44), cocos2d::Color3B(44, 112, 112),
};

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color, float alpha = 1.0f) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          alpha);
}

// 两种颜色按比例混合，amount 为 0 是 a，为 1 是 b。
cocos2d::Color3B Mix(const cocos2d::Color3B& a, const cocos2d::Color3B& b,
                     float amount) {
  const auto channel = [amount](int from, int to) {
    return static_cast<uint8_t>(static_cast<float>(from) +
                                static_cast<float>(to - from) * amount);
  };
  return cocos2d::Color3B(channel(a.r, b.r), channel(a.g, b.g),
                          channel(a.b, b.b));
}

// 由名字算出一个固定的数：同一个名字每次得到同样的颜色和墨迹形状。
unsigned Hash(const std::string& text) {
  unsigned hash = 2166136261u;
  for (unsigned char c : text) {
    hash = (hash ^ c) * 16777619u;
  }
  return hash;
}

// 把一段 UTF-8 文字拆成一个个字。
std::vector<std::string> SplitChars(const std::string& text) {
  std::vector<std::string> chars;
  for (std::size_t i = 0; i < text.size();) {
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    std::size_t length = 1;
    if (lead >= 0xF0) {
      length = 4;
    } else if (lead >= 0xE0) {
      length = 3;
    } else if (lead >= 0xC0) {
      length = 2;
    }
    chars.push_back(text.substr(i, length));
    i += length;
  }
  return chars;
}

// 形象上写的那个大字。玩家取名字的第一个字（砚、蚀）；敌人一般取最后
// 一个字（魅、蠹、碑），下面几个取最后一个字不好认，单独指定。
std::string GlyphFor(const std::string& base_name, bool is_enemy) {
  static const struct {
    const char* name;
    const char* glyph;
  } kOverrides[] = {
      {"封条", "封"}, {"拓影", "拓"}, {"禁书", "禁"}, {"渊影", "渊"}};
  if (is_enemy) {
    for (const auto& entry : kOverrides) {
      if (base_name == entry.name) {
        return entry.glyph;
      }
    }
  }
  const std::vector<std::string> chars = SplitChars(base_name);
  if (chars.empty()) {
    return "？";
  }
  return is_enemy ? chars.back() : chars.front();
}

cocos2d::Color3B TintFor(const std::string& base_name, bool is_enemy,
                         const std::string& glyph) {
  if (!is_enemy) {
    return glyph == "蚀" ? theme::kMoss : theme::kIndigo;
  }
  const std::size_t count = sizeof(kEnemyTints) / sizeof(kEnemyTints[0]);
  return kEnemyTints[Hash(base_name) % count];
}

// ---- 意图图标 ----

enum class IconKind { kAttack, kBlock, kBuff, kDebuff, kSpecial };

// 在 side × side 的方格里画一个图标，左下角在原点。
cocos2d::DrawNode* MakeIcon(IconKind kind, float side) {
  auto* icon = cocos2d::DrawNode::create();
  const float s = side / 28.0f;  // 下面的坐标按 28 像素的格子写
  const auto at = [s](float x, float y) { return cocos2d::Vec2(x * s, y * s); };
  switch (kind) {
    case IconKind::kAttack: {
      // 一把斜着的剑：后面一团朱红，剑身是骨白色，护手是金色。
      icon->drawSolidCircle(at(14.0f, 14.0f), 13.0f * s, 0.0f, 28,
                            ToColor4F(theme::kCinnabar, 0.55f));
      const cocos2d::Vec2 blade[] = {at(6.4f, 9.6f), at(20.6f, 23.8f),
                                     at(25.0f, 25.0f), at(23.8f, 20.6f),
                                     at(9.6f, 6.4f)};
      icon->drawPolygon(blade, 5, ToColor4F(kBladeColor), 0.0f,
                        cocos2d::Color4F::BLACK);
      icon->drawSegment(at(5.0f, 14.5f), at(14.5f, 5.0f), 1.5f * s,
                        ToColor4F(theme::kGold));
      icon->drawSegment(at(3.5f, 3.5f), at(8.0f, 8.0f), 1.7f * s,
                        ToColor4F(Shade(theme::kGold, -50)));
      break;
    }
    case IconKind::kBlock: {
      const cocos2d::Vec2 shield[] = {at(4.0f, 25.0f), at(24.0f, 25.0f),
                                      at(24.0f, 13.0f), at(14.0f, 2.0f),
                                      at(4.0f, 13.0f)};
      icon->drawPolygon(shield, 5, ToColor4F(theme::kIndigo), 1.2f * s,
                        ToColor4F(Shade(theme::kIndigo, 90)));
      break;
    }
    case IconKind::kBuff:
    case IconKind::kDebuff: {
      // 强化是朝上的金色箭头，削弱是朝下的紫色箭头。
      const bool up = kind == IconKind::kBuff;
      const cocos2d::Color4F color =
          ToColor4F(up ? theme::kGold : Shade(theme::kPlum, 60));
      const auto flip = [&](float x, float y) {
        return at(x, up ? y : 28.0f - y);
      };
      const cocos2d::Vec2 head[] = {flip(14.0f, 26.0f), flip(25.0f, 14.0f),
                                    flip(3.0f, 14.0f)};
      icon->drawPolygon(head, 3, color, 0.0f, color);
      const cocos2d::Vec2 shaft[] = {flip(10.0f, 14.5f), flip(18.0f, 14.5f),
                                     flip(18.0f, 3.0f), flip(10.0f, 3.0f)};
      icon->drawPolygon(shaft, 4, color, 0.0f, color);
      break;
    }
    case IconKind::kSpecial: {
      const cocos2d::Vec2 diamond[] = {at(14.0f, 26.0f), at(25.0f, 14.0f),
                                       at(14.0f, 2.0f), at(3.0f, 14.0f)};
      icon->drawPolygon(diamond, 4, ToColor4F(theme::kMoss), 1.2f * s,
                        ToColor4F(Shade(theme::kMoss, 90)));
      icon->drawSolidCircle(at(14.0f, 14.0f), 3.2f * s, 0.0f, 12,
                            ToColor4F(theme::kPaper));
      break;
    }
  }
  return icon;
}

// 身上的状态画成一排小标记（中毒、蓄力、晕墨、纸裂），从左往右排，
// 整排以 x = 0 为中心。一个都没有时返回 nullptr。比 room 宽时整排缩小。
cocos2d::Node* MakeStatusRow(const UnitFace& face, float height, float room) {
  struct Entry {
    const char* name;
    int stacks;
    cocos2d::Color3B color;
  };
  const Entry entries[] = {
      {"中毒", face.poison, kPoisonChip},
      {"蓄力", face.strength, kStrengthChip},
      {ToName(StatusType::kDaze), face.daze, kDebuffChip},
      {ToName(StatusType::kFracture), face.fracture, kDebuffChip},
  };
  cocos2d::Node* row = nullptr;
  float x = 0.0f;
  for (const Entry& entry : entries) {
    if (entry.stacks <= 0) {
      continue;
    }
    if (row == nullptr) {
      row = cocos2d::Node::create();
    }
    cocos2d::Node* chip = MakeStatusChip(
        std::string(entry.name) + " " + std::to_string(entry.stacks),
        entry.color, height);
    chip->setPosition(x, 0.0f);
    row->addChild(chip);
    x += chip->getContentSize().width + 4.0f;
  }
  if (row == nullptr) {
    return nullptr;
  }
  const float width = x - 4.0f;
  const float scale = width > room ? room / width : 1.0f;
  row->setScale(scale);
  row->setPositionX(-width * scale / 2);
  return row;
}

// 两份内容是不是完全一样（一样就不用重画）。
bool SameFace(const UnitFace& a, const UnitFace& b) {
  return a.boss == b.boss && a.name == b.name && a.alive == b.alive &&
         a.hp == b.hp &&
         a.max_hp == b.max_hp && a.block == b.block && a.poison == b.poison &&
         a.strength == b.strength && a.daze == b.daze &&
         a.fracture == b.fracture && a.caption == b.caption &&
         a.energy == b.energy && a.has_intent == b.has_intent &&
         a.intent.type == b.intent.type && a.intent.name == b.intent.name &&
         a.intent.damage == b.intent.damage && a.intent.hits == b.intent.hits &&
         a.intent.block == b.intent.block &&
         a.intent.strength == b.intent.strength &&
         a.intent.debuff == b.intent.debuff &&
         a.intent.debuff_stacks == b.intent.debuff_stacks &&
         a.intent.special == b.intent.special &&
         a.intent_target == b.intent_target && a.column_width == b.column_width;
}

}  // namespace

UnitView* UnitView::Create(const std::string& name, bool is_enemy,
                           float size_scale) {
  auto* view = new (std::nothrow) UnitView();
  if (view != nullptr && view->Init(name, is_enemy, size_scale)) {
    view->autorelease();
    return view;
  }
  delete view;
  return nullptr;
}

bool UnitView::Init(const std::string& name, bool is_enemy, float size_scale) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  name_ = name;
  is_enemy_ = is_enemy;
  radius_ = kBaseRadius * size_scale;
  const std::string base = UnitBaseName(name);
  glyph_ = GlyphFor(base, is_enemy);
  tint_ = TintFor(base, is_enemy, glyph_);
  has_art_ = HasUnitArt(name);
  if (has_art_) {
    top_ = radius_ * kArtHeightPerRadius;
    body_y_ = top_ * 0.52f;
  } else {
    top_ = radius_ * 2 + kFootGap;
    body_y_ = radius_ + kFootGap;
  }

  // 脚下的影子：一个压扁的黑圆。影子上面一圈淡淡的光分出敌我：
  // 我方是暖的朱砂色，敌方是冷的青墨色。
  auto* shadow = cocos2d::DrawNode::create();
  shadow->drawSolidCircle(cocos2d::Vec2(0.0f, 2.0f), radius_ * 0.95f, 0.0f, 40,
                          1.0f, 0.2f,
                          cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.45f));
  const cocos2d::Color3B side = is_enemy ? kEnemySide : kAllySide;
  for (int i = 0; i < 4; ++i) {
    const float grow = 1.12f - static_cast<float>(i) * 0.16f;
    shadow->drawSolidCircle(cocos2d::Vec2(0.0f, 2.0f), radius_ * grow, 0.0f, 40,
                            1.0f, 0.2f, ToColor4F(side, 0.07f));
  }
  shadow->drawCircle(cocos2d::Vec2(0.0f, 2.0f), radius_ * 1.04f, 0.0f, 48,
                     false, 1.0f, 0.2f, ToColor4F(Shade(side, 40), 0.55f));
  addChild(shadow);

  ring_ = cocos2d::DrawNode::create();
  ring_->setVisible(false);
  ring_->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
      cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(0.5f, 1.08f)),
      cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(0.5f, 1.0f)),
      nullptr)));
  addChild(ring_);

  sway_ = cocos2d::Node::create();
  addChild(sway_);
  figure_ = cocos2d::Node::create();
  sway_->addChild(figure_);
  BuildFigure(false);

  // 平时轻轻地上下浮动。每个单位起步的时间错开，不会整排一起动。
  cocos2d::Node* sway = sway_;
  const float phase = static_cast<float>(Hash(name) % 100) / 100.0f * 1.6f;
  sway_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(phase), cocos2d::CallFunc::create([sway] {
        sway->runAction(
            cocos2d::RepeatForever::create(cocos2d::Sequence::create(
                cocos2d::EaseSineInOut::create(
                    cocos2d::MoveBy::create(1.5f, cocos2d::Vec2(0.0f, 4.0f))),
                cocos2d::EaseSineInOut::create(
                    cocos2d::MoveBy::create(1.5f, cocos2d::Vec2(0.0f, -4.0f))),
                nullptr)));
      }),
      nullptr));

  info_ = cocos2d::Node::create();
  addChild(info_);
  intent_ = cocos2d::Node::create();
  addChild(intent_);

  // 透明的点击区域，盖住形象和脚下那一列。
  hit_area_ = cocos2d::ui::Layout::create();
  hit_area_->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
  hit_area_->setTouchEnabled(true);
  hit_area_->addClickEventListener([this](cocos2d::Ref* /*sender*/) {
    if (on_click_) {
      on_click_();
    }
  });
  addChild(hit_area_);
  return true;
}

void UnitView::BuildFigure(bool grey) {
  figure_->removeAllChildren();
  art_ = nullptr;
  if (has_art_) {
    BuildArtFigure(grey);
    return;
  }
  const float r = radius_;
  const cocos2d::Vec2 center(0.0f, r + kFootGap);
  const cocos2d::Color3B tint = grey ? theme::kAsh : tint_;
  auto* shape = cocos2d::DrawNode::create();
  if (is_enemy_) {
    // 敌人：一团墨。外面一圈淡淡的颜色，边缘是大小不一的墨点，
    // 里面透出一点它自己的颜色，中间留深一些好衬出白字。
    const cocos2d::Color3B ink = Mix(cocos2d::Color3B(18, 16, 15), tint, 0.22f);
    shape->drawSolidCircle(center, r * 1.18f, 0.0f, 48, ToColor4F(tint, 0.09f));
    shape->drawSolidCircle(center, r * 1.08f, 0.0f, 48, ToColor4F(tint, 0.12f));
    unsigned seed = Hash(name_);
    constexpr int kBlots = 11;
    for (int i = 0; i < kBlots; ++i) {
      seed = seed * 1664525u + 1013904223u;
      const float jitter = static_cast<float>((seed >> 8) & 0xFF) / 255.0f;
      seed = seed * 1664525u + 1013904223u;
      const float size = static_cast<float>((seed >> 8) & 0xFF) / 255.0f;
      const float angle =
          (static_cast<float>(i) + jitter * 0.7f) * (2.0f * kPi / kBlots);
      shape->drawSolidCircle(
          center + cocos2d::Vec2(std::cos(angle), std::sin(angle)) * r * 0.86f,
          r * (0.16f + size * 0.16f), 0.0f, 20, ToColor4F(ink));
    }
    shape->drawSolidCircle(center, r, 0.0f, 56, ToColor4F(ink));
    // 往下滴的两滴墨。
    shape->drawSolidCircle(center + cocos2d::Vec2(-0.42f * r, -1.02f * r),
                           r * 0.10f, 0.0f, 14, ToColor4F(ink));
    shape->drawSolidCircle(center + cocos2d::Vec2(0.30f * r, -1.08f * r),
                           r * 0.07f, 0.0f, 12, ToColor4F(ink));
    shape->drawSolidCircle(center + cocos2d::Vec2(0.0f, 0.03f * r), r * 0.82f,
                           0.0f, 48, ToColor4F(Mix(ink, tint, 0.6f), 0.55f));
    shape->drawSolidCircle(center + cocos2d::Vec2(0.0f, -0.04f * r), r * 0.62f,
                           0.0f, 40, ToColor4F(ink, 0.6f));
    shape->drawSolidCircle(center + cocos2d::Vec2(-0.30f * r, 0.36f * r),
                           r * 0.36f, 0.0f, 28,
                           cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.05f));
  } else {
    // 玩家：一枚圆形的印石。外圈是角色的颜色，里面是宣纸色，字是墨色。
    const cocos2d::Color3B paper =
        grey ? cocos2d::Color3B(186, 182, 174) : theme::kPaper;
    shape->drawSolidCircle(center, r * 1.16f, 0.0f, 48, ToColor4F(tint, 0.14f));
    shape->drawSolidCircle(center, r, 0.0f, 56, ToColor4F(Shade(tint, -34)));
    shape->drawSolidCircle(center, r * 0.94f, 0.0f, 56, ToColor4F(tint));
    shape->drawSolidCircle(center, r * 0.83f, 0.0f, 56, ToColor4F(paper));
    shape->drawCircle(center, r * 0.75f, 0.0f, 56, false,
                      ToColor4F(theme::kInkSoft, 0.7f));
    shape->drawSolidCircle(center + cocos2d::Vec2(-0.26f * r, 0.30f * r),
                           r * 0.34f, 0.0f, 28,
                           cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.12f));
  }
  figure_->addChild(shape);

  const cocos2d::Color3B glyph_color = !is_enemy_ ? theme::kInk
                                       : grey ? cocos2d::Color3B(150, 146, 140)
                                              : theme::kPaper;
  auto* glyph = MakeTitle(glyph_, r * 1.12f, glyph_color);
  glyph->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  glyph->setPosition(center);
  figure_->addChild(glyph);

}

void UnitView::BuildArtFigure(bool grey) {
  // 一呼一吸加在外面这一层上：它的原点在脚下，所以是脚不动、身子起伏。
  auto* breath = cocos2d::Node::create();
  figure_->addChild(breath);
  art_ = MakeUnitArt(name_, top_);
  if (art_ == nullptr) {
    return;
  }
  // 人物背后一团很淡的光：画面大多是深色的，垫上它才不会和深色的战场
  // 糊在一起。颜色和脚下那圈一样，我方暖、敌方冷。
  if (!grey) {
    auto* glow = cocos2d::DrawNode::create();
    const cocos2d::Color3B side = is_enemy_ ? kEnemySide : kAllySide;
    constexpr int kLayers = 14;
    for (int i = 0; i < kLayers; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(kLayers);
      glow->drawSolidCircle(cocos2d::Vec2(0.0f, top_ * 0.5f),
                            top_ * (0.66f - 0.36f * t), 0.0f, 48, 0.8f, 1.0f,
                            ToColor4F(Shade(side, 30), 0.022f));
    }
    figure_->addChild(glow, -1);
  }
  // 图片底边有一圈渐隐，往下放一点，人物才像是踩在影子上。
  const cocos2d::Vec2 foot(0.0f, -top_ * 0.035f);
  art_->setPosition(foot);
  breath->addChild(art_);


  if (grey) {
    // 倒下的玩家：颜色压暗、变淡，不再起伏。
    art_->setColor(cocos2d::Color3B(112, 108, 104));
    art_->setOpacity(170);
    return;
  }
  const float phase = static_cast<float>(Hash(name_) % 100) / 100.0f * 1.2f;
  breath->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(phase), cocos2d::CallFunc::create([breath] {
        breath->runAction(
            cocos2d::RepeatForever::create(cocos2d::Sequence::create(
                cocos2d::EaseSineInOut::create(
                    cocos2d::ScaleTo::create(1.7f, 1.012f, 1.026f)),
                cocos2d::EaseSineInOut::create(
                    cocos2d::ScaleTo::create(1.7f, 1.0f, 1.0f)),
                nullptr)));
      }),
      nullptr));
}

void UnitView::SetFace(const UnitFace& face, float delay) {
  if (has_face_ && SameFace(face, pending_face_)) {
    return;
  }
  has_face_ = true;
  pending_face_ = face;
  stopActionByTag(kFaceActionTag);
  if (delay <= 0.02f) {
    ApplyFace();
    return;
  }
  cocos2d::Action* later = cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay),
      cocos2d::CallFunc::create([this] { ApplyFace(); }), nullptr);
  later->setTag(kFaceActionTag);
  runAction(later);
}

void UnitView::ApplyFace() {
  const bool was_alive = face_.alive;
  const auto effect = pending_face_.boss.ChangeFrom(face_.boss);
  face_ = pending_face_;
  if (!fallen_) BossInk::Play(this, radius_, body_y_, effect);
  if (!face_.alive && !fallen_) {
    // 没有看到「倒下」的事件（例如中途接上的联机战斗）：直接换成倒下的样子。
    fallen_ = true;
    if (is_enemy_) {
      setVisible(false);
    } else if (was_alive) {
      BuildFigure(true);
    }
  }
  const float half = std::max(face_.column_width / 2, radius_);
  hit_area_->setContentSize(
      cocos2d::Size(half * 2, kColumnDepth + top_ + 64.0f));
  hit_area_->setPosition(cocos2d::Vec2(-half, -kColumnDepth));
  BuildInfo();
  BuildIntent();
  UpdateRing();
}

void UnitView::BuildInfo() {
  info_->removeAllChildren();
  if (!face_.alive && is_enemy_) {
    return;
  }
  const float width = face_.column_width;
  float y = -10.0f;

  if (face_.alive) {
    // 血条。有护盾时左端压一枚靛蓝的小盾，上面是护盾点数。
    constexpr float kBarHeight = 16.0f;
    constexpr float kShieldSide = 26.0f;
    const float bar_left = face_.block > 0 ? kShieldSide * 0.6f : 0.0f;
    cocos2d::Node* bar = MakeHpBar(cocos2d::Size(width - bar_left, kBarHeight),
                                   face_.hp, face_.max_hp, 0);
    bar->setPosition(-width / 2 + bar_left, y - kBarHeight);
    info_->addChild(bar);
    if (face_.block > 0) {
      cocos2d::DrawNode* shield = MakeIcon(IconKind::kBlock, kShieldSide);
      shield->setPosition(-width / 2 - kShieldSide * 0.4f,
                          y - kBarHeight / 2 - kShieldSide / 2);
      info_->addChild(shield);
      auto* amount = MakeLabel(std::to_string(face_.block), 14.0f);
      amount->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
      amount->setPosition(kShieldSide / 2, kShieldSide * 0.54f);
      shield->addChild(amount);
    }
    y -= kBarHeight + 5.0f;
  }

  // 名字；玩家的名字右边是一枚小小的能量印。
  auto* name = MakeTitle(face_.name, 19.0f,
                         face_.alive ? cocos2d::Color3B::WHITE : kDimText);
  name->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_TOP);
  const bool show_energy = face_.alive && face_.energy >= 0;
  constexpr float kEnergySide = 20.0f;
  FitLabelWidth(name,
                width + 24.0f - (show_energy ? kEnergySide + 4.0f : 0.0f));
  const float name_width = name->getContentSize().width * name->getScale();
  const float name_x = show_energy ? -(kEnergySide + 4.0f) / 2 : 0.0f;
  name->setPosition(name_x, y);
  info_->addChild(name);
  if (show_energy) {
    cocos2d::Node* energy =
        MakeSeal(std::to_string(face_.energy), kEnergySide,
                 face_.energy > 0 ? kEnergyColor : theme::kAsh);
    energy->setPosition(name_x + name_width / 2 + 4.0f, y - kEnergySide - 1.0f);
    info_->addChild(energy);
  }
  y -= 24.0f;

  if (face_.alive) {
    cocos2d::Node* statuses = MakeStatusRow(face_, 17.0f, width + 20.0f);
    if (statuses != nullptr) {
      statuses->setPositionY(y - 17.0f);
      info_->addChild(statuses);
      y -= 21.0f;
    }
  }

  const std::string caption = face_.alive ? face_.caption : "已倒下";
  if (!caption.empty()) {
    auto* caption_label = MakeLabel(caption, 13.0f, kDimText);
    caption_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_TOP);
    FitLabelWidth(caption_label, width + 4.0f);
    caption_label->setPosition(0.0f, y);
    info_->addChild(caption_label);
  }
}

void UnitView::BuildIntent() {
  intent_->removeAllChildren();
  intent_->stopAllActions();
  intent_->setPosition(0.0f, top_ + (has_art_ ? 4.0f : 14.0f));
  if (!face_.alive || !face_.has_intent) {
    return;
  }
  const auto& boss = face_.boss;
  if (boss.sign != BossHint::Sign::kNone) {
    BossInk::Badge(intent_, boss, face_.column_width + 28);
    return;
  }
  const Intent& intent = face_.intent;
  struct Item {
    IconKind kind;
    std::string text;
  };
  std::vector<Item> items;
  if (intent.damage > 0) {
    std::string text = std::to_string(intent.damage);
    if (intent.hits > 1) {
      text += "×" + std::to_string(intent.hits);
    }
    items.push_back({IconKind::kAttack, text});
  }
  if (intent.block > 0) {
    items.push_back({IconKind::kBlock, std::to_string(intent.block)});
  }
  if (intent.strength > 0) {
    items.push_back({IconKind::kBuff, "+" + std::to_string(intent.strength)});
  }
  if (intent.debuff_stacks > 0) {
    items.push_back(
        {IconKind::kDebuff, std::string(ToName(intent.debuff)) +
                                std::to_string(intent.debuff_stacks)});
  }
  if (!intent.special.empty() || items.empty()) {
    items.push_back({IconKind::kSpecial, ""});
  }

  // 一排「图标 + 数字」，整排以 x = 0 为中心。
  auto* row = cocos2d::Node::create();
  float x = 0.0f;
  for (const Item& item : items) {
    cocos2d::DrawNode* icon = MakeIcon(item.kind, kIconSide);
    icon->setPosition(x, 0.0f);
    row->addChild(icon);
    x += kIconSide + 2.0f;
    if (!item.text.empty()) {
      auto* amount = MakeLabel(item.text, kIconFont);
      amount->enableOutline(cocos2d::Color4B(20, 16, 12, 255), 1);
      amount->setPosition(x, 1.0f);
      row->addChild(amount);
      x += amount->getContentSize().width + 2.0f;
    }
    x += 6.0f;
  }
  const float row_width = x - 6.0f;
  const float room = std::max(face_.column_width + 24.0f, radius_ * 2);
  const float scale = row_width > room ? room / row_width : 1.0f;
  row->setScale(scale);
  row->setPositionX(-row_width * scale / 2);
  intent_->addChild(row);

  // 图标上面一行小字：招式的名字，多人时加上打谁。
  std::string title = intent.name;
  if (!face_.intent_target.empty() && intent.damage > 0) {
    title += " " + face_.intent_target;
  }
  if (!boss.note.empty()) title += " · " + boss.note;
  if (boss.danger) title = "危 · " + title;
  const auto color = boss.danger ? cocos2d::Color3B(255, 162, 122) : kIntentText;
  auto* move = MakeLabel(title, boss.boss ? 15.0f : 13.0f, color);
  if (boss.boss) move->enableOutline(cocos2d::Color4B(30, 22, 14, 215), 1);
  move->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_BOTTOM);
  move->setPosition(0.0f, kIconSide + 2.0f);
  FitLabelWidth(move, room + 30.0f);
  intent_->addChild(move);

  // 意图轻轻地上下浮动，和不动的血条区分开。
  intent_->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
      cocos2d::EaseSineInOut::create(
          cocos2d::MoveBy::create(0.9f, cocos2d::Vec2(0.0f, 4.0f))),
      cocos2d::EaseSineInOut::create(
          cocos2d::MoveBy::create(0.9f, cocos2d::Vec2(0.0f, -4.0f))),
      nullptr)));
}

void UnitView::SetTargetable(bool on) {
  if (targetable_ != on) {
    targetable_ = on;
    UpdateRing();
  }
}

void UnitView::SetAimed(bool on) {
  if (aimed_ != on) {
    aimed_ = on;
    UpdateRing();
  }
}

void UnitView::UpdateRing() {
  const bool show = targetable_ && face_.alive && !fallen_;
  ring_->setVisible(show);
  if (!show) {
    return;
  }
  // 朱砂标敌，青绿标友。鼠标移入时加深颜色，保留角色脚下的留白。
  ring_->clear();
  constexpr int kDots = 22;
  cocos2d::Color4F color = is_enemy_ ? cocos2d::Color4F(0.92f, 0.45f, 0.34f, 0.62f)
                                     : cocos2d::Color4F(0.48f, 0.78f, 0.61f, 0.62f);
  if (aimed_) {
    color = is_enemy_ ? cocos2d::Color4F(1.0f, 0.42f, 0.30f, 1.0f)
                      : theme::kAllyAim;
  }
  for (int i = 0; i < kDots; ++i) {
    const float angle = static_cast<float>(i) * (2.0f * kPi / kDots);
    ring_->drawSolidCircle(
        cocos2d::Vec2(std::cos(angle) * radius_ * 1.22f,
                      2.0f + std::sin(angle) * radius_ * 0.27f),
        aimed_ ? 3.2f : 2.1f, 0.0f, 10, color);
  }
}

void UnitView::PlayInk(Ink kind, float delay, bool heavy) {
  using namespace cocos2d;
  auto* ink = DrawNode::create();
  ink->setPosition(0, body_y_);
  addChild(ink, 1);
  const float side = is_enemy_ ? -1.0f : 1.0f;
  const float r = radius_;
  const bool hit = kind == Ink::Hit;
  const bool heal = kind == Ink::Heal;
  const bool assist = kind == Ink::Assist;
  const float duration = hit ? 0.28f : 0.42f;
  // 沿笔路逐段落墨，收笔处渐细。用几何笔触，避免整张立绘闪白。
  auto stroke = ActionFloat::create(duration, 0, 1, [=](float t) {
    ink->clear();
    const float end = std::min(1.0f, t * (hit ? 4.5f : 2.8f));
    const float fade = std::min(1.0f, (1 - t) * 1.6f);
    auto path = [=](float u) {
      if (hit) {
        const float span = heavy ? 1.18f : 0.95f;
        return Vec2(side * span * (1 - 2*u), 1.1f*u*u + 0.2f*u - 0.7f) * r;
      }
      if (assist) {
        // 队友援助只在脚下散开一圈淡金，不盖住立绘和意图。
        const float a = kPi * (0.12f + 1.80f * u);
        const float spread = 0.52f + 0.70f * t;
        return Vec2(std::cos(a) * spread,
                    0.20f * std::sin(a) * spread - 0.89f) * r;
      }
      if (heal) {
        const float a = kPi * (0.18f + 1.64f*u);
        return Vec2(std::cos(a), 0.21f*std::sin(a) - 0.94f + 0.62f*t) * r;
      }
      const float a = 2.55f * (u - 0.5f);
      return Vec2(side * (0.26f + 0.88f*std::cos(a)), 1.14f*std::sin(a)) * r;
    };
    const Color4F pigment = hit ? Color4F(0.87f, 0.25f, 0.14f, fade)
        : assist ? Color4F(0.97f, 0.80f, 0.42f, 0.86f * fade)
        : heal ? Color4F(0.64f, 0.86f, 0.61f, fade)
               : Color4F(0.42f, 0.83f, 0.75f, fade);
    // 连续三角带避免半透明的笔段在接缝处重复叠色。
    Vec2 prev[4];
    for (int i = 0; i <= 40; ++i) {
      const float u = end * i / 40.0f;
      const Vec2 p = path(u);
      const Vec2 tangent = path(u + 0.001f) - path(u - 0.001f);
      const Vec2 normal = tangent.getPerp().getNormalized();
      const float pressure = std::sin(kPi*u) * (1.4f - u);
      const float width = r * (heavy ? 0.075f : 0.047f) * pressure;
      const Vec2 edge = normal * width;
      const Vec2 points[] = {p - edge, p - edge * 0.62f,
                             p + edge * 0.78f, p + edge};
      const Color4F dark(0.09f, 0.07f, 0.06f, 0.68f*fade);
      if (i > 0) {
        for (int j = 0; j < 3; ++j) {
          const auto& color = j == 1 ? pigment : dark;
          ink->drawTriangle(prev[j], prev[j+1], points[j], color);
          ink->drawTriangle(prev[j+1], points[j+1], points[j], color);
        }
        if (u > 0.16f && u < 0.69f) {
          ink->drawSegment(prev[3] + edge*0.52f, points[3] + edge*0.52f,
                           width * 0.1f, pigment);
        }
      }
      std::copy(points, points + 4, prev);
    }
  });
  ink->runAction(Sequence::create(DelayTime::create(delay), stroke,
                                  RemoveSelf::create(), nullptr));
}

void UnitView::PlayHit(float delay, bool heavy) {
  const float step = (heavy ? 8.0f : 4.0f) * (is_enemy_ ? 1.0f : -1.0f);
  figure_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay),
      cocos2d::MoveBy::create(0.05f, cocos2d::Vec2(step, 0.0f)),
      cocos2d::EaseOut::create(cocos2d::MoveBy::create(
          0.13f, cocos2d::Vec2(-step, 0.0f)), 2.0f), nullptr));
}

void UnitView::PlayEnemyAction(float delay) {
  // 已经破招的首领不会再向玩家扑一下。
  if (face_.boss.broken) return;
  if (face_.boss.danger) BossInk::Warning(this, radius_, delay);
  PlayLunge(delay);
}

void UnitView::PlayLunge(float delay) {
  const float reach = is_enemy_ ? -36.0f : 36.0f;
  figure_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay),
      cocos2d::EaseOut::create(
          cocos2d::MoveBy::create(0.09f, cocos2d::Vec2(reach, 0.0f)), 2.0f),
      cocos2d::EaseIn::create(
          cocos2d::MoveTo::create(0.15f, cocos2d::Vec2::ZERO), 2.0f),
      nullptr));
}

void UnitView::PlayAppear(float delay) {
  figure_->setScale(1.3f, 0.02f);
  info_->setVisible(false);
  intent_->setVisible(false);
  figure_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay),
      cocos2d::EaseBackOut::create(cocos2d::ScaleTo::create(0.32f, 1.0f, 1.0f)),
      cocos2d::CallFunc::create([this] {
        info_->setVisible(true);
        intent_->setVisible(true);
      }),
      nullptr));
}

void UnitView::PlayDeath(float delay) {
  if (fallen_) {
    return;
  }
  fallen_ = true;
  if (!is_enemy_) {
    // 玩家倒下后形象留在场上，变成灰色。
    figure_->runAction(cocos2d::Sequence::create(
        cocos2d::DelayTime::create(delay),
        cocos2d::CallFunc::create([this] { BuildFigure(true); }), nullptr));
    return;
  }
  if (face_.boss.boss) BossInk::Dissolve(this, radius_, delay);
  figure_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay), cocos2d::CallFunc::create([this] {
        info_->setVisible(false);
        intent_->setVisible(false);
        ring_->setVisible(false);
        if (art_ != nullptr) {
          // 人物图一边塌下去一边变成墨色、淡掉。
          art_->runAction(cocos2d::Spawn::create(
              cocos2d::TintTo::create(0.22f, cocos2d::Color3B(16, 14, 13)),
              cocos2d::Sequence::create(cocos2d::DelayTime::create(0.2f),
                                        cocos2d::FadeTo::create(0.28f, 0),
                                        nullptr),
              nullptr));
        }
      }),
      cocos2d::EaseIn::create(cocos2d::ScaleTo::create(0.3f, 1.35f, 0.02f),
                              2.0f),
      cocos2d::DelayTime::create(0.2f),
      cocos2d::CallFunc::create([this] { setVisible(false); }), nullptr));
}

cocos2d::Vec2 UnitView::HeadPosition() const {
  // 人物图比圆牌高，飘字从肩膀的高度冒出来，不挡住头顶的意图。
  return getPosition() +
         cocos2d::Vec2(0.0f, has_art_ ? top_ * 0.8f : top_ + 6.0f);
}

cocos2d::Vec2 UnitView::BodyPosition() const {
  return getPosition() + cocos2d::Vec2(0.0f, body_y_);
}

bool UnitView::Contains(const cocos2d::Vec2& point) const {
  const float half = std::max(face_.column_width / 2, radius_);
  const cocos2d::Rect area(getPositionX() - half, getPositionY() - kColumnDepth,
                           half * 2, kColumnDepth + top_ + 64.0f);
  return area.containsPoint(point);
}

}  // namespace deckbuilder
