#include <cmath>
#include <cstddef>
#include <initializer_list>

#include "core/card/deck.h"
#include "test_framework.h"
#include "ui/hand_layout.h"

using namespace deckbuilder;

namespace {

TEST(HandLayout_StandardHandKeepsItsSpacing) {
  for (std::size_t count = 1; count <= 7; ++count) {
    for (std::size_t i = 0; i < count; ++i) {
      const HandLayout card(i, count, false);
      const float d = static_cast<float>(i) - 0.5f * static_cast<float>(count - 1);
      EXPECT_EQ(card.x, 590.0f + 124.0f * d);
      EXPECT_EQ(card.y, 24.0f - 1.2f * d * d);
      EXPECT_EQ(card.rotation, 2.2f * d);
    }
  }
}

TEST(HandLayout_FullHandFitsAndStaysSelectable) {
  for (std::size_t count = 1; count <= Deck::kMaxHandSize; ++count) {
    for (std::size_t i = 0; i < count; ++i) {
      const HandLayout card(i, count, false);
      const HandLayout other(count - 1 - i, count, false);
      EXPECT_TRUE(std::abs(card.x + other.x - 1180.0f) < 0.01f);
      if (i > 0) {
        const HandLayout previous(i - 1, count, false);
        EXPECT_TRUE(card.x - previous.x > HandLayout::kWidth / 2.0f);
      }
      const HandLayout selected(i, count, true);
      EXPECT_EQ(selected.x, card.x);
      EXPECT_EQ(selected.rotation, 0.0f);
      EXPECT_TRUE(selected.y > card.y);
    }
  }
}

TEST(HandLayout_HoverAnimationAvoidsButtonsAndScreenEdges) {
  // 手牌的移动、旋转、放大共用动画进度。检查两端牌角经过的区域。
  for (std::size_t count = 1; count <= Deck::kMaxHandSize; ++count) {
    for (std::size_t i = 0; i < count; ++i) {
      for (bool selected : {false, true}) {
        const HandLayout card(i, count, selected);
        for (int frame = 0; frame <= 20; ++frame) {
          const float t = frame / 20.0f;
          const float angle = std::abs(card.rotation) * (1 - t) * 0.017453293f;
          const float scale = 1 + (HandLayout::kHoverScale - 1) * t;
          const float y = card.y + (HandLayout::kHoverY - card.y) * t;
          const float half = HandLayout::kWidth * scale / 2;
          const float reach = half * std::cos(angle) +
                              HandLayout::kHeight * scale * std::sin(angle);
          EXPECT_TRUE(y - half * std::sin(angle) >= 5.0f);
          EXPECT_TRUE(card.x - reach >= 100.0f);
          EXPECT_TRUE(card.x + reach <= HandLayout::kActionLeft - 5.0f);
        }
      }
    }
  }
}

}  // namespace
