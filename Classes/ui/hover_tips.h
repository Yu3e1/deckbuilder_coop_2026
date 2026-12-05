// 鼠标说明：鼠标停在登记过的一块区域上时，在鼠标旁边弹出一小段文字。
// 地图上的节点、状态条里的遗物、选牌和墨坊里的牌都用它。
#ifndef CLASSES_UI_HOVER_TIPS_H_
#define CLASSES_UI_HOVER_TIPS_H_

#include <string>
#include <vector>

#include "cocos2d.h"

namespace deckbuilder {

// 用法：场景创建一个，加在比自己内容高的层级上（原点在屏幕左下角），
// 画界面时用 Add 登记「这块区域 → 这段话」，重画之前先 Clear。
// 它自己监听鼠标移动，不需要场景转发。
class HoverTips : public cocos2d::Node {
 public:
  // width：说明框里文字的宽度，超过就换行。
  static HoverTips* Create(float width = 280.0f);

  // 去掉所有登记的区域，并收起正在显示的说明。
  void Clear();
  // area 是屏幕坐标（设计分辨率，原点在左下角）。text 为空时不登记。
  // 区域互相重叠时，后登记的优先。
  void Add(const cocos2d::Rect& area, const std::string& text);
  // 关掉之后不弹说明（别的东西盖在上面时用），再打开恢复。
  void SetEnabled(bool on);

 private:
  HoverTips() = default;
  bool Init(float width);
  void OnMouseMoved(const cocos2d::Vec2& position);
  void Show(const std::string& text);

  struct Entry {
    cocos2d::Rect area;
    std::string text;
  };
  std::vector<Entry> entries_;
  float width_ = 280.0f;
  bool enabled_ = true;
  std::string shown_;
  cocos2d::Vec2 mouse_;
  cocos2d::Size box_size_;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_HOVER_TIPS_H_
