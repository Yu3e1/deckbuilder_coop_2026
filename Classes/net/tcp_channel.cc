#include "net/tcp_channel.h"

#include <stdexcept>
#include <utility>

#include "net/byte_buffer.h"
#include "net/resume_channel.h"

namespace deckbuilder {

TcpChannel::TcpChannel(Socket socket) : socket_(std::move(socket)) {}

std::unique_ptr<TcpChannel> TcpChannel::Connect(const std::string& host,
                                                std::uint16_t port,
                                                int timeout_ms) {
  return std::unique_ptr<TcpChannel>(
      new TcpChannel(Socket::Connect(host, port, timeout_ms)));
}

std::unique_ptr<MessageChannel> TcpChannel::ConnectWithRetry(
    const std::string& host, std::uint16_t port, bool public_room) {
  return std::unique_ptr<MessageChannel>(new ResumeChannel(
      Connect(host, port), [host, port]() { return Connect(host, port, 1200); },
      public_room));
}

void TcpChannel::Send(const Message& message) {
  if (!is_open()) {
    return;
  }
  try {
    // 慢连接不能无限积压快照。正常联机消息只有几 KB。
    if (outgoing_.size() > 2 * kMaxFrameSize) {
      Close();
      return;
    }
    outgoing_ += MakeFrame(EncodeMessage(message));
  } catch (const std::length_error&) {
    Close();  // 消息大得不正常，说明状态已经出错，断开比继续更安全。
    return;
  }
  Flush();
}

void TcpChannel::Flush() {
  while (is_open() && !outgoing_.empty()) {
    const int sent = socket_.Send(outgoing_.data(), outgoing_.size());
    if (sent < 0) {
      Close();
      return;
    }
    if (sent == 0) {
      return;  // 系统缓冲区满了，下次再发。
    }
    outgoing_.erase(0, static_cast<std::size_t>(sent));
  }
}

std::vector<Message> TcpChannel::Receive() {
  std::vector<Message> messages;
  if (!is_open()) {
    return messages;
  }
  Flush();

  // 1. 每轮每条连接最多取 64 KiB。未收完的帧留给下一轮继续拼。
  bool peer_closed = false;
  char buffer[4096];
  for (int i = 0; i < 16; ++i) {
    const int received = socket_.Receive(buffer, sizeof(buffer));
    if (received < 0) {
      peer_closed = true;
      break;
    }
    if (received == 0) {
      break;
    }
    assembler_.Append(buffer, static_cast<std::size_t>(received));
  }

  // 2. 拼出完整的消息并解码。对方断开前发来的消息仍然要处理完。
  try {
    std::string payload;
    while (assembler_.Next(&payload)) {
      messages.push_back(DecodeMessage(payload));
    }
  } catch (const DecodeError&) {
    // 收到不符合协议的数据：对方不是我们的程序或版本不对，断开连接。
    peer_closed = true;
  }

  if (peer_closed) {
    Close();
  }
  return messages;
}

TcpListener::TcpListener(std::uint16_t port, const std::string& bind_ip)
    : socket_(Socket::Listen(port, bind_ip)) {}

std::unique_ptr<MessageChannel> TcpListener::Accept() {
  Socket accepted = socket_.Accept();
  if (!accepted.valid()) {
    return nullptr;
  }
  return std::unique_ptr<MessageChannel>(new TcpChannel(std::move(accepted)));
}

}  // namespace deckbuilder
