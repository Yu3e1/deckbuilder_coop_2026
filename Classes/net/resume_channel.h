#ifndef CLASSES_NET_RESUME_CHANNEL_H_
#define CLASSES_NET_RESUME_CHANNEL_H_

#include <chrono>
#include <deque>
#include <functional>
#include <future>
#include <map>
#include "net/channel.h"

namespace deckbuilder {

// 游戏会话只持有一个逻辑连接。底层 TCP 断线时，双方各自保留未确认的消息。
class ResumeChannel final : public MessageChannel {
 public:
  using Wire = std::unique_ptr<MessageChannel>;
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
    void Replay(int ack);
  };

  // 客户端只有在收到房主颁发的续连凭据后才会重试。
  ResumeChannel(Wire wire, Dial dial);
  explicit ResumeChannel(std::shared_ptr<Link> link);
  ~ResumeChannel() override;
  void Send(const Message& message) override;
  std::vector<Message> Receive() override;
  bool is_open() const override { return !link_->closed; }
  void Close() override;

 private:
  void Tick();
  std::shared_ptr<Link> link_;
  Dial dial_;
  std::future<Wire> attempt_;
};

}  // namespace deckbuilder
#endif
