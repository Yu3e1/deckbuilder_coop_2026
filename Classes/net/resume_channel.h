#ifndef CLASSES_NET_RESUME_CHANNEL_H_
#define CLASSES_NET_RESUME_CHANNEL_H_

#include <chrono>
#include <deque>
#include <functional>
#include <future>
#include "net/channel.h"
#include "net/reply_timer.h"

namespace deckbuilder {

// 游戏会话只持有一个逻辑连接。底层 TCP 断线时，双方各自保留未确认的消息。
class ResumeChannel final : public MessageChannel {
 public:
  using Wire = std::unique_ptr<MessageChannel>;
  // 离开房间时可能仍在拨号。按值捕获地址和端口，不能引用场景或会话。
  using Dial = std::function<Wire()>;
  using Clock = std::chrono::steady_clock;
  struct Link {
    Wire wire;
    bool closed = false;
    bool waiting = false;
    int sent = 0;
    int received = 0;
    std::deque<Message> pending;
    std::string ticket;
    Clock::time_point last = Clock::now(), ping = last, retry = last;
    Clock::time_point deadline = Clock::time_point::max();
    bool Accept(Wire socket);
    void Confirm(int serial = 0);
    // 两端共用同一套队列规则，只重发对端尚未确认的消息。
    void Acknowledge(int ack);
    void Replay();
  };

  // 客户端只有在收到房主颁发的续连凭据后才会重试。
  ResumeChannel(Wire wire, Dial dial, bool public_room = false);
  explicit ResumeChannel(std::shared_ptr<Link> link);
  ~ResumeChannel() override;
  void Send(const Message& message) override;
  std::vector<Message> Receive() override;
  bool is_open() const override { return !link_->closed; }
  int reconnect_seconds() const override;
  bool reconnect_expired() const override { return expired_; }
  int response_ms() const override { return timer_.recent_ms(); }
  bool waiting_for_reply() const override { return timer_.waiting(Clock::now()); }
  void Close() override;

 private:
  bool CheckDeadline();
  void Tick();
  void Redial(Clock::time_point now);
  bool ReadPacket(const Message& packet, std::vector<Message>& result);
  void Bind(const Message& packet);
  bool public_room_ = false;
  bool expired_ = false;
  std::shared_ptr<Link> link_;
  Dial dial_;
  std::future<Wire> attempt_;
  ReplyTimer timer_;
};

}  // namespace deckbuilder
#endif
