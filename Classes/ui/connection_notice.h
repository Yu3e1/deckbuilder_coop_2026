#ifndef CLASSES_UI_CONNECTION_NOTICE_H_
#define CLASSES_UI_CONNECTION_NOTICE_H_

#include "cocos2d.h"
#include "net/online_session.h"

namespace deckbuilder {

// 由当前场景持有，共用会话的剩余重连时间。提示条不接收鼠标事件。
class ConnectionNotice {
 public:
  void Update(cocos2d::Node* parent, const OnlineSession& session,
              float center_x, float center_y);
  // 数值单独更新，避免收到回执时重建正在按下的房间按钮。
  void UpdateResponse(cocos2d::Node* parent, const OnlineSession& session,
                      float x, float y);
  bool visible() const { return strip_ && strip_->isVisible(); }

 private:
  int seconds_ = 0;
  int shown_ms_ = -1;
  bool was_waiting_ = false;
  cocos2d::Label* response_ = nullptr;
  cocos2d::LayerColor* strip_ = nullptr;
  cocos2d::LayerColor* progress_ = nullptr;
  cocos2d::Label* text_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_CONNECTION_NOTICE_H_
