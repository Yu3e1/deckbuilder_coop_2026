#ifndef CLASSES_UI_TOUCH_PREVIEW_H_
#define CLASSES_UI_TOUCH_PREVIEW_H_

#include "cocos2d.h"

#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
#include <chrono>
#include <functional>
#include <memory>

namespace deckbuilder {

// 用排在按钮上方的观察节点接收同一根手指的触摸，不截断按钮和卷轴的事件。
// 长按结束时保留 previewed 标志到下次按下，让同一帧的点击回调跳过操作。
inline void ObserveHold(cocos2d::Node* observer,
                        std::function<void(cocos2d::Vec2)> show,
                        bool* previewed = nullptr) {
  using Clock = std::chrono::steady_clock;
  struct Press {
    int id = -1;
    cocos2d::Vec2 origin;
    Clock::time_point start;
    bool visible = false;
    bool moved = false;
  };
  auto press = std::make_shared<Press>();
  auto listener = cocos2d::EventListenerTouchOneByOne::create();
  listener->setSwallowTouches(false);
  listener->onTouchBegan = [=](cocos2d::Touch* t, cocos2d::Event*) {
    if (press->id != -1) return false;
    press->id = t->getID();
    press->origin = t->getLocation();
    press->start = Clock::now();
    press->moved = false;
    press->visible = false;
    if (previewed) *previewed = false;
    observer->schedule([=](float) {
      if (press->moved || press->visible ||
          Clock::now() - press->start < std::chrono::milliseconds(350)) return;
      press->visible = true;
      if (previewed) *previewed = true;
      show(press->origin);
    }, "touch-preview");
    return true;
  };
  listener->onTouchMoved = [=](cocos2d::Touch* t, cocos2d::Event*) {
    if (press->id != t->getID()) return;
    if (press->origin.getDistance(t->getLocation()) > 18.0f) {
      press->moved = true;
      if (previewed) *previewed = true;
      if (press->visible) {
        press->visible = false;
        show({-1000.0f, -1000.0f});
      }
    }
  };
  listener->onTouchEnded = [=](cocos2d::Touch* t, cocos2d::Event*) {
    if (press->id != t->getID()) return;
    observer->unschedule("touch-preview");
    press->id = -1;
    if (press->visible) show({-1000.0f, -1000.0f});
  };
  listener->onTouchCancelled = listener->onTouchEnded;
  observer->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
      listener, observer);
}

}  // namespace deckbuilder
#endif
#endif
