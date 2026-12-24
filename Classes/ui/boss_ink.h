#ifndef CLASSES_UI_BOSS_INK_H_
#define CLASSES_UI_BOSS_INK_H_

#include "cocos2d.h"
#include "ui/boss_hint.h"

namespace deckbuilder {

// 显示层只负责绘制，所有时间都沿用战斗场景的时间线。
class BossInk {
 public:
  static void Badge(cocos2d::Node* parent, const BossHint& hint, float room);
  static void Play(cocos2d::Node* parent, float radius, float center,
                   BossHint::Effect effect);
  static void Warning(cocos2d::Node* parent, float radius, float delay);
  static void Dissolve(cocos2d::Node* parent, float radius, float delay);
  static void Connect(cocos2d::Node* stage, cocos2d::Vec2 source,
                      cocos2d::Vec2 target, float delay);
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_BOSS_INK_H_
