// 基于 TCP 的消息通道。
#ifndef CLASSES_NET_TCP_CHANNEL_H_
#define CLASSES_NET_TCP_CHANNEL_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "net/channel.h"
#include "net/frame_codec.h"
#include "net/socket.h"

namespace deckbuilder {

// 把 Socket（字节流）、FrameAssembler（分帧）和消息编解码组合起来，
// 对外提供「收发 Message」的接口。
class TcpChannel : public MessageChannel {
 public:
  explicit TcpChannel(Socket socket);

  // 客机使用：连接房主。失败时抛出 NetworkError。
  static std::unique_ptr<TcpChannel> Connect(const std::string& host,
                                             std::uint16_t port,
                                             int timeout_ms = 3000);

  static std::unique_ptr<MessageChannel> ConnectWithRetry(
      const std::string& host, std::uint16_t port, bool public_room = false);

  void Send(const Message& message) override;
  std::vector<Message> Receive() override;
  bool is_open() const override { return socket_.valid(); }
  void Close() override { socket_.Close(); }

 private:
  // 把还没发完的数据尽量发出去。
  void Flush();

  Socket socket_;
  FrameAssembler assembler_;
  std::string outgoing_;  // 系统缓冲区满时暂存在这里，下一帧继续发
};

// 房主使用：在端口上等待客机连接。
class TcpListener : public ChannelListener {
 public:
  // 失败（例如端口被占用）时抛出 NetworkError。
  explicit TcpListener(std::uint16_t port, const std::string& bind_ip = "");

  std::unique_ptr<MessageChannel> Accept() override;
  std::uint16_t port() const { return socket_.local_port(); }

 private:
  Socket socket_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_TCP_CHANNEL_H_
