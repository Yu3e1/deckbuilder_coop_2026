#include <algorithm>
#include <cmath>

#include "ui/unit_view.h"

namespace deckbuilder {
namespace {
using cocos2d::Color4F;
using cocos2d::DrawNode;
using cocos2d::Vec2;

// 坐标以人物中心为原点，半径按 60 画，最后统一随立绘缩放。
class InkBrush {
 public:
  InkBrush(DrawNode* paper, float time)
      : paper_(paper), t_(time), fade_(std::min(1.0f, (1 - time) * 1.85f)) {}

  // 砚卫。两道弧线沿盾缘向上收拢，外沿少留一段飞白。
  void Ward() {
    const float end = std::min(1.0f, t_ * 3.2f);
    const float x = 100 + 12 * t_;
    const Color4F ink(0.05f, 0.18f, 0.17f, 0.90f);
    const Color4F jade(0.46f, 0.79f, 0.70f, 0.91f);
    Stroke({3, -68}, {x, 0}, {12, 62}, 16, ink, end);
    Stroke({4, -68}, {x + 2, 0}, {8, 63}, 9, jade, end);
    Stroke({26, -49}, {x - 15, -1}, {24, 48}, 3, ink, end);
    Stroke({29, -48}, {x - 14, -3}, {32, 40}, 1.8f, jade, end);
    Stroke({39, -43}, {x - 19, -21}, {63, 12}, 2, jade, end);
    if (end >= 1) {
      Dot({58 + 6 * t_, -4}, 3.4f, ink);
      Dot({58 + 6 * t_, -4}, 2.1f, {0.98f, 0.82f, 0.50f, 1});
      Dot({47 + 6 * t_, 48}, 1.8f, jade);
    }
  }

  // 蚀师。浓墨下坠，淡色墨尾回卷。只在施毒时画一次。
  void Venom() {
    const float end = std::min(1.0f, t_ * 3.5f);
    const float y = 13 * (1 - end) - 12 * t_;
    const Color4F dark(0.19f, 0.11f, 0.24f, 0.87f);
    const Color4F violet(0.68f, 0.48f, 0.73f, 0.83f);
    Stroke({-29, 37 + y}, {-70, 16 + y}, {-36, -25 + y}, 15, dark, end);
    Stroke({-28, 35 + y}, {-68, 13 + y}, {-39, -26 + y}, 8, violet, end);
    Stroke({-54, 21 + y}, {-33, 3 + y}, {-43, -21 + y}, 6, dark, end);
    Stroke({-42, -16 + y}, {-48, -40 + y}, {-13, -25 + y}, 5, violet, end);
    const float fall = 27 + y - 45 * end;
    Dot({-42, fall}, 10 * end, {0.34f, 0.18f, 0.42f, 0.33f});
    Dot({-42, fall}, 7 * end, dark);
    Dot({-43, fall + 1}, 5 * end, {0.47f, 0.29f, 0.54f, 0.81f});
    Dot({-45, fall + 3}, 1.4f * end, {0.93f, 0.79f, 0.97f, 0.91f});
    if (end >= 1) {
      Dot({-58 - 5 * t_, -12 + y}, 2.6f, dark);
      Dot({-55, -20 + y}, 1.6f, violet);
      Dot({-25, -12 + y}, 2.0f, violet);
    }
  }

  // 刻印师。小幅下压后留下白文「印」，印边有两处缺口。
  void Seal() {
    const float drop = std::max(0.0f, 1 - t_ * 5);
    paper_->setRotation(-8);
    const Vec2 c(42, 8 + 11 * drop);
    const Color4F red(0.68f, 0.15f, 0.10f, 0.89f * fade_);
    const Color4F white(1, 0.90f, 0.71f, 0.86f * fade_);
    const Vec2 corner(20, 20);
    paper_->drawSolidRect(c - corner, c + corner, red);
    auto cut = [=](float x, float y, float u, float v, float w) {
      paper_->drawSegment(c + Vec2(x, y), c + Vec2(u, v), w, white);
    };
    cut(-17, 17, 17, 17, 0.8f);
    cut(17, 17, 17, -4, 0.8f);
    cut(17, -7, 17, -17, 0.8f);
    cut(17, -17, -17, -17, 0.8f);
    cut(-17, -17, -17, 9, 0.8f);
    cut(-17, 12, -17, 17, 0.8f);
    cut(-12, 9, -3, 12, 1.6f);
    cut(-12, 9, -12, -10, 1.7f);
    cut(-12, 1, -4, 1, 1.6f);
    cut(-12, -10, -3, -7, 1.7f);
    cut(2, -13, 2, 10, 1.7f);
    cut(2, 10, 12, 10, 1.7f);
    cut(12, 10, 12, -7, 1.7f);
    cut(12, -7, 8, -7, 1.6f);
  }

  // 执灯人。灯芯升起，灯焰只在手边轻摆。
  void Flame() {
    const float end = std::min(1.0f, t_ * 4);
    const float lean = 6 * std::sin(t_ * 6);
    const float tip = 64 + t_ * 20;
    const Color4F amber(0.96f, 0.58f, 0.19f, 0.83f);
    const Color4F light(1, 0.89f, 0.61f, 0.94f);
    Dot({44, 31}, 17 * end, {1, 0.65f, 0.24f, 0.13f});
    Stroke({43, 29}, {26, 43}, {43 + lean, tip}, 20, {1, 0.49f, 0.10f, 0.24f},
           end);
    Stroke({43, 31}, {29, 45}, {43 + lean, tip}, 12, amber, end);
    Stroke({44, 30}, {59, 45}, {47, 54 + lean}, 6, amber, end);
    Stroke({43, 32}, {34, 45}, {44, 57 + lean}, 7, light, end);
    Stroke({43, 30}, {53, 40}, {46, 49}, 3, light, end);
    Dot({53 + lean, 43 + 26 * t_}, 1.6f * end, amber);
    Dot({28, 46 + 32 * t_}, 1.3f * end, light);
  }

 private:
  void Dot(Vec2 point, float radius, Color4F color) {
    if (radius <= 0) return;
    color.a *= fade_;
    paper_->drawSolidCircle(point, radius, 0, 16, color);
  }

  // 二次曲线的三个点控制落笔、行笔方向和收笔。笔宽先增后减。
  void Stroke(Vec2 a, Vec2 bend, Vec2 b, float width, Color4F color,
              float end) {
    color.a *= fade_;
    // 笔锋两边留淡墨，宽笔带一点纸纹。纹理只随笔路变化，不随帧闪动。
    Color4F wash = color;
    wash.a *= 0.34f;
    Vec2 prev[] = {a, a, a, a};
    for (int i = 1; i <= 24; ++i) {
      const float u = end * i / 24;
      const Vec2 p = a + (bend - a) * u;
      const Vec2 q = bend + (b - bend) * u;
      const Vec2 center = p + (q - p) * u;
      const float pressure = 4 * u * (1 - u) * (1.25f - 0.6f * u);
      const Vec2 edge =
          (q - p).getPerp().getNormalized() * (0.5f * width * pressure);
      const float grain = width > 5 ? 0.11f * std::sin(82 * u) : 0.0f;
      const Vec2 points[] = {
          center - edge * (1.22f + grain), center - edge * (0.73f - grain),
          center + edge * 0.79f, center + edge * (1.21f - grain)};
      for (int j = 0; j < 3; ++j) {
        const auto& ink = j == 1 ? color : wash;
        paper_->drawTriangle(prev[j], prev[j + 1], points[j], ink);
        paper_->drawTriangle(prev[j + 1], points[j + 1], points[j], ink);
      }
      std::copy(points, points + 4, prev);
    }
  }

  DrawNode* paper_;
  float t_;
  float fade_;
};
}  // namespace

void UnitView::PlayRoleInk(RoleInk::Mark mark, float delay) {
  using namespace cocos2d;
  auto* ink = DrawNode::create();
  ink->setPosition(0, body_y_);
  ink->setScale(radius_ / 60.0f);
  addChild(ink, 1);
  auto* paint = ActionFloat::create(RoleInk::Duration(), 0, 1, [=](float t) {
    ink->clear();
    InkBrush brush(ink, t);
    switch (mark) {
      case RoleInk::Mark::kWard:
        brush.Ward();
        break;
      case RoleInk::Mark::kVenom:
        brush.Venom();
        break;
      case RoleInk::Mark::kSeal:
        brush.Seal();
        break;
      case RoleInk::Mark::kFlame:
        brush.Flame();
        break;
      case RoleInk::Mark::kNone:
        break;
    }
  });
  ink->runAction(Sequence::create(DelayTime::create(delay), paint,
                                  RemoveSelf::create(), nullptr));
}

}  // namespace deckbuilder
