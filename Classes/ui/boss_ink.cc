#include "ui/boss_ink.h"

#include <algorithm>
#include <cmath>

#include "ui/ui_helpers.h"

namespace deckbuilder {
namespace {
using namespace cocos2d;
constexpr float kPi = 3.14159265f;
const Color3B kGold(245, 211, 141), kJade(158, 219, 188);
const Color4F kPaper(1.0f, 0.89f, 0.65f, 0.95f);
const Color4F kRed(0.75f, 0.22f, 0.14f, 0.95f);
const Color4F kInk(0.08f, 0.11f, 0.11f, 0.88f);

Color4F Tint(Color4F c, float a) {
  c.a *= a;
  return c;
}

// 一笔两头收尖，起笔处稍重。
void Line(DrawNode* node, Vec2 a, Vec2 b, float width, Color4F color) {
  Vec2 edge = (b - a).getPerp().getNormalized() * width;
  Vec2 mid = a + (b - a) * 0.38f;
  node->drawTriangle(a, mid + edge, mid - edge, color);
  node->drawTriangle(mid + edge, b, mid - edge, color);
}

// 让墨色沿一条弧线展开，笔腹宽、收笔细。召唤和渊涌共用。
void Sweep(DrawNode* ink, Vec2 start, Vec2 end, Vec2 bend, float width,
           float progress, float opacity) {
  Vec2 prev[] = {start, start, start};
  for (int i = 1; i <= 24; ++i) {
    float u = progress * i / 24;
    float weight = std::sin(kPi * u);
    Vec2 center = start + (end - start) * u + bend * weight;
    Vec2 edge = (end - start).getPerp().getNormalized() * (width * weight);
    Vec2 next[] = {center - edge, center + edge * 0.42f, center + edge};
    for (int j = 0; j < 2; ++j) {
      const auto color =
          Tint(j == 0 ? kInk : Color4F(0.48f, 0.73f, 0.66f, 0.8f), opacity);
      ink->drawTriangle(prev[j], prev[j + 1], next[j], color);
      ink->drawTriangle(prev[j + 1], next[j + 1], next[j], color);
    }
    std::copy(next, next + 3, prev);
  }
}

void Animate(DrawNode* ink, float delay, ActionFloat* paint) {
  ink->runAction(Sequence::create(DelayTime::create(delay), paint,
                                  RemoveSelf::create(), nullptr));
}

void Arc(DrawNode* ink, Vec2 c, float r, float start, float span, float w,
         Color4F color) {
  Vec2 last;
  for (int i = 0; i <= 16; ++i) {
    const float a = start + span * i / 16;
    Vec2 p = c + Vec2(std::cos(a), std::sin(a)) * r;
    if (i > 0) ink->drawSegment(last, p, w, color);
    last = p;
  }
}

Label* Title(Node* parent, const std::string& text, float size, Color3B color,
             Vec2 pos) {
  auto* label = MakeTitle(text, size, color);
  label->enableOutline(Color4B(22, 19, 16, 210), 1);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  label->setPosition(pos);
  parent->addChild(label, 2);
  return label;
}

// 在立绘自己的坐标系里画，人数变化时不需要重新计算屏幕坐标。
DrawNode* Canvas(Node* parent, float r, float y) {
  auto* ink = DrawNode::create();
  ink->setPosition(0, y);
  ink->setScale(r / 70);
  parent->addChild(ink, 2);
  return ink;
}
}  // namespace

void BossInk::Badge(Node* parent, const BossHint& h, float room) {
  const bool moon = h.sign == BossHint::Sign::kMoon;
  auto* strip = DrawNode::create();
  strip->setPosition(0, 23);
  strip->setScale(std::min(1.0f, room / 172));
  parent->addChild(strip);
  // 窄墨底，左右各留一点干笔，避免再添一块面板。
  const Vec2 paper[] = {{-87, 16}, {-65, 22}, {72, 20},  {86, 14},
                        {80, -17}, {48, -20}, {-75, -20}};
  strip->drawSolidPoly(paper, 7, kInk);
  Line(strip, {-92, -18}, {71, -21}, 1.4f, kInk);
  Line(strip, {-74, 20}, {93, 18}, 1.5f, Tint(kPaper, 0.55f));
  const Vec2 c(-54, 0);
  if (moon) {
    for (int i = 0; i < h.total; ++i) {
      const float step = 2 * kPi / h.total;
      Arc(strip, c, 14, kPi / 2 - i * step - 0.10f, 0.20f - step, 1.5f,
          i < h.progress ? kPaper : Tint(kPaper, 0.26f));
    }
    strip->drawSolidCircle(c, 8, 0, 24, kPaper);
    if (!h.broken)
      strip->drawSolidCircle(c + Vec2(3, 2), 7.1f, 0, 24,
                             {0.13f, 0.16f, 0.16f, 1});
  } else {
    const Vec2 d(14, 14);
    strip->drawSolidRect(c - d, c + d,
                         h.broken ? Color4F(0.20f, 0.43f, 0.35f, 1) : kRed);
    strip->drawRect(c - d + Vec2(2, 2), c + d - Vec2(2, 2), kPaper);
    Title(strip, h.broken ? "破" : "封", 18, Color3B(247, 227, 190), c);
  }
  Title(strip, h.broken ? h.note : (moon ? "衔月" : "封简"), 16,
        h.broken ? kJade : kGold, {17, 9});
  auto* note = MakeLabel(h.broken ? "本次强化取消" : h.note, 14,
                         h.broken ? kJade : Color3B(242, 234, 214));
  note->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  FitLabelWidth(note, 110);
  note->setPosition(17, -9);
  strip->addChild(note, 2);
}

void BossInk::Play(Node* parent, float radius, float center,
                   BossHint::Effect effect) {
  using Effect = BossHint::Effect;
  if (effect == Effect::kNone) return;
  const bool crack = effect == Effect::kCrack;
  const bool phase = crack || effect == Effect::kSurge;
  const bool moon = effect == Effect::kMoonBreak;
  auto* ink = Canvas(parent, radius, center);
  const Vec2 c(-74, -9);
  auto* word =
      Title(ink, phase ? (crack ? "碑裂" : "渊涌") : "破", phase ? 22.0f : 33.0f,
            moon || phase ? kGold : Color3B(252, 213, 166), c);
  word->setOpacity(0);
  auto* draw = ActionFloat::create(0.60f, 0, 1, [=](float t) {
    ink->clear();
    const float fade = std::min(1.0f, (1 - t) * 1.9f);
    const float u = std::min(1.0f, t * 4);
    word->setOpacity(static_cast<GLubyte>(255 * fade * u));
    word->setScale(1.12f - 0.12f * u);
    if (phase) {
      for (int j = 0; j < 3; ++j) {
        const float y = 9.0f - j * 9.0f;
        Line(ink, c + Vec2(-40, y), c + Vec2(40, y - 2.0f), 10,
             Tint(kInk, fade));
      }
      if (crack) {
        // 碑面裂纹只在换招时出现一次。
        const Vec2 seam[] = {{10, 76},  {-6, 33}, {12, 24},
                             {-14, -9}, {4, -24}, {-19, -72}};
        for (int i = 0; i < 5; ++i) {
          Vec2 a = seam[i], b = seam[i + 1];
          const float part = std::min(1.0f, u * 5 - i);
          if (part <= 0) break;
          b = a + (b - a) * part;
          ink->drawSegment(a, b, 1.1f, Tint(kInk, fade));
          Line(ink, a, b, 3.1f, Tint(kInk, fade));
          Line(ink, a, b, 0.9f, Tint(kPaper, fade));
          if (i == 1 || i == 3)
            Line(ink, a, a + Vec2(-28, -12), 1.8f, Tint(kInk, fade));
        }
      } else {
        for (int i = 0; i < 3; ++i) {
          const Vec2 a(-48.0f + 33.0f * i, -78);
          const Vec2 b = a + Vec2(24.0f + 4.0f * i, 114.0f - 23.0f * i);
          Sweep(ink, a, b, {14, -2}, 9, u, fade);
        }
      }
    } else {
      // 月轮分成四弧，封印沿四角向外退开。破字留在原地。
      ink->drawSolidCircle(c, 22, 0, 28, Tint(kInk, fade));
      for (int i = 0; i < 4; ++i) {
        const float a = i * kPi / 2;
        if (moon) {
          Arc(ink, c, 21 + 15 * t, a + 0.1f + t * 0.4f, 1.36f, 1.6f,
              Tint(kPaper, fade));
        } else {
          const float x = (i % 2 ? 1.f : -1.f), y = (i < 2 ? 1.f : -1.f);
          const Vec2 v = c + Vec2(x, y) * (17 + 13 * t);
          ink->drawSegment(v, v - Vec2(x * 15, 0), 2.3f, Tint(kRed, fade));
          ink->drawSegment(v, v - Vec2(0, y * 15), 2.3f, Tint(kRed, fade));
        }
      }
    }
  });
  Animate(ink, 0, draw);
}

void BossInk::Warning(Node* parent, float radius, float delay) {
  auto* ink = Canvas(parent, radius, radius * 1.28f);
  auto* draw = ActionFloat::create(0.22f, 0, 1, [=](float t) {
    ink->clear();
    Line(ink, {-82, -37}, {-42, 66 * t}, 4, Tint(kRed, 1 - t * t));
    Line(ink, {-87, -38}, {-63, 27 * t}, 1.4f, Tint(kRed, 1 - t * t));
  });
  Animate(ink, delay, draw);
}

void BossInk::Dissolve(Node* parent, float radius, float delay) {
  auto* ink = Canvas(parent, radius, 0);
  auto* draw = ActionFloat::create(0.46f, 0, 1, [=](float t) {
    ink->clear();
    for (int i = 0; i < 4; ++i) {
      float x = (30 + 60 * t) * (1 - 0.10f * i);
      Line(ink, {-x, 4.f + 4 * i}, {x, 2.f + 6 * i}, 9 * (1 - t),
           Tint(kInk, 1 - t));
    }
    for (int i = 0; i < 6; ++i) {
      const float side = i % 2 ? 1.f : -1.f;
      const Vec2 p(side * (27 + i * 6 + 35 * t), 8 + (52 - 6 * i) * t);
      ink->drawSolidCircle(p, 4.2f - i * 0.47f, 0, 10, Tint(kInk, 1 - t));
    }
  });
  Animate(ink, delay, draw);
}

void BossInk::Connect(Node* stage, Vec2 source, Vec2 target, float delay) {
  const Vec2 d = target - source;
  if (d.length() < 1) return;
  auto* ink = DrawNode::create();
  stage->addChild(ink, 2);
  auto* draw = ActionFloat::create(0.52f, 0, 1, [=](float t) {
    ink->clear();
    const float a = std::min(1.0f, (1 - t) * 2);
    const float end = std::min(1.0f, t * 2.2f);
    Sweep(ink, source, target, {0, 17}, 3.6f, end, a);
  });
  Animate(ink, delay, draw);
}

}  // namespace deckbuilder
