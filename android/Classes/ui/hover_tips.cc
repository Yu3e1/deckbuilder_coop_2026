#include "ui/hover_tips.h"

#include <algorithm>
#include <new>

#include "ui/ui_helpers.h"
#include "ui/touch_preview.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kBoxColor(28, 25, 22);
const cocos2d::Color3B kTextColor(236, 228, 210);
constexpr float kFontSize = 14.0f;
constexpr float kPadding = 10.0f;
// 说明框离鼠标多远，离屏幕边缘至少多远。
constexpr float kCursorGap = 16.0f;
constexpr float kScreenMargin = 4.0f;

}  // namespace

HoverTips* HoverTips::Create(float width) {
  auto* tips = new (std::nothrow) HoverTips();
  if (tips != nullptr && tips->Init(width)) {
    tips->autorelease();
    return tips;
  }
  delete tips;
  return nullptr;
}

bool HoverTips::Init(float width) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  width_ = width;
  auto* mouse = cocos2d::EventListenerMouse::create();
  mouse->onMouseMove = [this](cocos2d::EventMouse* event) {
    // 引擎给的就是设计分辨率下、原点在左下角的坐标。
    OnMouseMoved(cocos2d::Vec2(event->getCursorX(), event->getCursorY()));
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  ObserveHold(this, [this](cocos2d::Vec2 point) { OnMouseMoved(point); });
#endif
  return true;
}

void HoverTips::Clear() {
  entries_.clear();
  Show("");
}

void HoverTips::Add(const cocos2d::Rect& area, const std::string& text) {
  if (text.empty()) {
    return;
  }
  entries_.push_back({area, text});
  // 界面在鼠标底下重画时（买了一张牌、走了一步），不用等鼠标再动一下。
  OnMouseMoved(mouse_);
}

void HoverTips::SetEnabled(bool on) {
  enabled_ = on;
  OnMouseMoved(mouse_);
}

void HoverTips::OnMouseMoved(const cocos2d::Vec2& position) {
  mouse_ = position;
  std::string text;
  if (enabled_) {
    for (const Entry& entry : entries_) {
      if (entry.area.containsPoint(position)) {
        text = entry.text;
      }
    }
  }
  Show(text);
  if (shown_.empty()) {
    return;
  }
  // 放在鼠标右下方；靠近屏幕边缘时挪回来，下面放不下就放到上面。
  const float x = std::max(
      kScreenMargin, std::min(position.x + kCursorGap,
                              kScreenWidth - box_size_.width - kScreenMargin));
  float y = position.y - box_size_.height - kCursorGap;
  if (y < kScreenMargin) {
    y = position.y + kCursorGap;
  }
  setPosition(x, y);
}

void HoverTips::Show(const std::string& text) {
  if (text == shown_) {
    return;
  }
  shown_ = text;
  removeAllChildren();
  if (text.empty()) {
    return;
  }
  auto* label = MakeLabel(text, kFontSize, kTextColor, width_);
  box_size_ = cocos2d::Size(width_ + kPadding * 2,
                            label->getContentSize().height + kPadding * 1.6f);
  cocos2d::ui::Layout* box = MakePanel(box_size_, kBoxColor);
  label->setPosition(kPadding, kPadding * 0.8f);
  box->addChild(label);
  addChild(box);
}

}  // namespace deckbuilder
