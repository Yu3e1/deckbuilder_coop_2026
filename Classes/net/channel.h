// 消息通道：能收发 Message 的一条连接。
#ifndef CLASSES_NET_CHANNEL_H_
#define CLASSES_NET_CHANNEL_H_

#include <memory>
#include <vector>

#include "net/message.h"

namespace deckbuilder {

constexpr int kReconnectGraceSeconds = 30;

// 抽象接口。房间和战斗同步的代码只依赖它，不知道底下是不是真的网络：
//   TcpChannel       真实的局域网连接（net/tcp_channel.h）
//   LoopbackChannel  测试用的内存通道（tests/）
// 所以联机逻辑可以不开两台电脑、不建连接就完成测试。
//
// 所有方法都不会阻塞，每帧调用一次 Receive 即可。
class MessageChannel {
 public:
  virtual ~MessageChannel() = default;

  // 发送一条消息。连接已断开时什么都不做。
  virtual void Send(const Message& message) = 0;
  // 取出目前已经收到的全部消息，没有时返回空列表。
  virtual std::vector<Message> Receive() = 0;
  // 连接是否还在。对方断开或收到坏数据后变为 false。
  virtual bool is_open() const = 0;
  // 普通通道没有重连阶段。大于零表示仍然保留当前座位的重连时间。
  virtual int reconnect_seconds() const { return 0; }
  virtual bool reconnect_expired() const { return false; }
  // 从发出消息到收到确认的最近一次用时。没有样本时返回 -1。
  virtual int response_ms() const { return -1; }
  virtual bool waiting_for_reply() const { return false; }
  virtual void Close() = 0;
};

// 房主用来等待客机连接。
class ChannelListener {
 public:
  virtual ~ChannelListener() = default;

  // 有新连接时返回它，否则返回 nullptr。不会阻塞。
  virtual std::unique_ptr<MessageChannel> Accept() = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_CHANNEL_H_
