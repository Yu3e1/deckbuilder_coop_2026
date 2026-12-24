#ifndef CLASSES_UI_HAND_LAYOUT_H_
#define CLASSES_UI_HAND_LAYOUT_H_

#include <cstddef>

namespace deckbuilder {

// 以牌底边的中点为锚点。场景绘制和鼠标命中共用这组位置。
struct HandLayout {
  static constexpr float kWidth = 118.0f;
  static constexpr float kHeight = 200.0f;
  static constexpr float kHoverScale = 1.22f;
  static constexpr float kHoverY = 6.0f;
  static constexpr float kActionLeft = 1050.0f;

  HandLayout(std::size_t index, std::size_t count, bool selected) {
    const float half = (static_cast<float>(count) - 1.0f) / 2.0f;
    float offset = static_cast<float>(index) - half;
    // 七张时两端距中心各三格。更多牌也排进同一段弧线，
    // 让牌角留在屏幕内，避开右边的递牌和结束回合按钮。
    if (half > 3.0f) offset *= 3.0f / half;
    x = 590.0f + 124.0f * offset;
    y = selected ? 50.0f : 24.0f - 1.2f * offset * offset;
    rotation = selected ? 0.0f : 2.2f * offset;
  }

  float x;
  float y;
  float rotation;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_HAND_LAYOUT_H_
