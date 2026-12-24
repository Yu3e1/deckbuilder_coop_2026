// 门口：接受新连接，等它们发来握手。房主的游戏和独立服务器共用。
#ifndef CLASSES_NET_GREETER_H_
#define CLASSES_NET_GREETER_H_

#include <chrono>
#include <cstddef>
#include <map>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "net/resume_channel.h"

namespace deckbuilder {

// 连接进来以后，第一条消息必须是版本一致的 kHello，才算进了门：
//   - 版本不一致：回一条 kRefused 说明原因，然后断开；
//   - 第一条消息不是握手，或者数据是坏的：直接断开；
//   - 连上来却一直不说话的连接不能占着位置：同时最多等 max_pending 条，
//     再有新的进来就关掉等得最久的那条。
// 进了门的连接交给调用方去安排房间和位置。
//
// 本类不拥有线程：调用方每一轮调用一次 Poll() 即可，不会阻塞。
class Greeter {
 public:
  // 一条通过了握手的连接，和它想进的房间号（没填时为空）。
  struct Arrival {
    std::unique_ptr<MessageChannel> channel;
    std::string room_code;
    // 只进已经开着的房间，不新开（见 Message::join_only）。
    bool join_only = false;
    bool public_room = false;
  };
  using Logger = std::function<void(const std::string& line)>;

  Greeter(std::unique_ptr<ChannelListener> listener, std::size_t max_pending);

  Greeter(const Greeter&) = delete;
  Greeter& operator=(const Greeter&) = delete;

  // 只有独立服务器注册目录，局域网房主仍只接受直连。
  void SetDirectory(std::function<Message()> directory) {
    directory_ = std::move(directory);
  }
  void set_logger(Logger logger) { logger_ = std::move(logger); }

  // 接受新连接，返回这一轮通过握手的连接（按到达顺序）。
  using Clock = std::chrono::steady_clock;
  std::vector<Arrival> Poll(Clock::time_point now = Clock::now());

  // 还在等握手的连接数。
  std::size_t pending_count() const { return pending_.size(); }

 private:
  void Log(const std::string& line) const;

  std::unique_ptr<ChannelListener> listener_;
  std::size_t max_pending_;
  Logger logger_;
  std::function<Message()> directory_;
  std::map<std::string, std::weak_ptr<ResumeChannel::Link>> tickets_;
  // 已连接、还没发 kHello 的连接，按到达顺序排列。
  struct Pending {
    std::unique_ptr<MessageChannel> channel;
    Clock::time_point accepted;
  };
  std::vector<Pending> pending_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_GREETER_H_
