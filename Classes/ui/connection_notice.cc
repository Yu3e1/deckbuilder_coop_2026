#include "ui/connection_notice.h"

#include <string>

#include "net/channel.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

void ConnectionNotice::Update(cocos2d::Node* parent, const OnlineSession& session,
                              float center_x, float center_y) {
  using namespace cocos2d;
  if (session.state() == SessionState::kDisconnected) {
    if (strip_) strip_->setVisible(false);
    seconds_ = 0;
    return;
  }
  const int remaining = session.reconnect_seconds();
  if (remaining == seconds_) return;
  seconds_ = remaining;
  if (!strip_) {
    strip_ = LayerColor::create(Color4B(34, 36, 34, 242), 448, 38);
    strip_->setPosition(center_x - 224, center_y - 19);
    text_ = MakeLabel("", 20, Color3B::WHITE);
    text_->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    text_->setPosition(224, 19);
    strip_->addChild(text_);
    progress_ = LayerColor::create(Color4B(195, 166, 105, 220), 448, 2);
    progress_->setIgnoreAnchorPointForPosition(false);
    progress_->setAnchorPoint(Vec2::ZERO);
    strip_->addChild(progress_);
    parent->addChild(strip_, 9);
  }
  strip_->stopAllActions();
  strip_->setVisible(true);
  progress_->setVisible(remaining > 0);
  if (remaining > 0) {
    const float fraction = static_cast<float>(remaining) / kReconnectGraceSeconds;
    progress_->setScaleX(fraction);
    text_->setColor(Color3B(241, 204, 137));
    text_->setString("正在恢复连接，请勿重复操作　·　剩余 " +
                     std::to_string(remaining) + " 秒");
  } else {
    text_->setColor(Color3B(155, 221, 166));
    text_->setString("连接已恢复，正在同步操作");
    strip_->runAction(Sequence::create(DelayTime::create(1.5f),
                                      Hide::create(), nullptr));
  }
}

void ConnectionNotice::UpdateResponse(cocos2d::Node* parent,
                                      const OnlineSession& session,
                                      float x, float y) {
  const int ms = session.response_ms();
  const bool waiting = session.state() == SessionState::kLobby && session.waiting_for_reply();
  if ((ms < 0 && !waiting) || visible() || session.state() == SessionState::kDisconnected) {
    if (response_) response_->setVisible(false);
    return;
  }
  if (!response_) {
    response_ = MakeLabel("", 17, cocos2d::Color3B::WHITE);
    response_->setPosition(x, y);
    parent->addChild(response_, 2);
  }
  response_->setVisible(true);
  if (ms == shown_ms_ && waiting == was_waiting_) return;
  shown_ms_ = ms;
  was_waiting_ = waiting;
  const std::string number = ms == 0 ? "<1" : std::to_string(ms);
  response_->setString(waiting ? "等待服务器确认…" : "上次响应 " + number + " ms");
  response_->setScale(1.0f);
  FitLabelWidth(response_, 146);
  response_->setColor(waiting || ms >= 250 ? cocos2d::Color3B(241, 198, 120)
                                          : cocos2d::Color3B(157, 206, 178));
}

}  // namespace deckbuilder
