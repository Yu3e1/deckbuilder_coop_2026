#ifndef CLASSES_NET_REPLY_TIMER_H_
#define CLASSES_NET_REPLY_TIMER_H_

#include <chrono>

namespace deckbuilder {

// 记录最近一次实际往返。只看自己发出的最新消息，不把队友的操作当成回复。
class ReplyTimer {
 public:
  using Clock = std::chrono::steady_clock;

  void Sent(int serial, Clock::time_point now) {
    pending_ = serial;
    sent_at_ = now;
  }

  void Acknowledge(int ack, Clock::time_point now) {
    if (pending_ < 0 || ack < pending_) return;
    pending_ = -1;
    const auto elapsed = now - sent_at_;
    // 休眠后缓冲区里可能已有旧确认，不能把休眠时长算成网络延迟。
    if (elapsed < Clock::duration::zero() || elapsed > std::chrono::seconds(8)) {
      recent_ms_ = -1;
      return;
    }
    recent_ms_ = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
  }

  void Reset() {
    pending_ = -1;
    recent_ms_ = -1;
  }

  int recent_ms() const { return recent_ms_; }
  // 很快收到的回执不闪提示，握手由进房界面单独处理。
  bool waiting(Clock::time_point now) const {
    return pending_ > 0 && now - sent_at_ >= std::chrono::milliseconds(350);
  }

 private:
  int pending_ = -1;  // 0 是进房握手，正数是本次连接上的消息序号。
  int recent_ms_ = -1;
  Clock::time_point sent_at_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_REPLY_TIMER_H_
