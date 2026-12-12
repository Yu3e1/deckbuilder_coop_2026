#include "net/greeter.h"

#include "net/message.h"

namespace deckbuilder {

Greeter::Greeter(std::unique_ptr<ChannelListener> listener,
                 std::size_t max_pending)
    : listener_(std::move(listener)), max_pending_(max_pending) {}

std::vector<Greeter::Arrival> Greeter::Poll() {
  if (listener_ != nullptr) {
    for (;;) {
      std::unique_ptr<MessageChannel> incoming = listener_->Accept();
      if (incoming == nullptr) {
        break;
      }
      if (pending_.size() >= max_pending_ && !pending_.empty()) {
        pending_.front()->Close();
        pending_.erase(pending_.begin());
      }
      pending_.push_back(std::move(incoming));
    }
  }

  std::vector<Arrival> arrivals;
  std::vector<std::unique_ptr<MessageChannel>> still_waiting;
  for (std::unique_ptr<MessageChannel>& channel : pending_) {
    const std::vector<Message> messages = channel->Receive();
    if (messages.empty()) {
      if (channel->is_open()) {
        still_waiting.push_back(std::move(channel));
      }
      continue;
    }
    // 握手完成前客户端不会发别的消息，所以只看第一条。
    const Message& hello = messages.front();
    if (hello.type != MessageType::kHello) {
      Log("拒绝了一个连接：第一条消息不是握手");
      channel->Close();
      continue;
    }
    if (hello.protocol_version != kProtocolVersion) {
      Log("拒绝了一个连接：版本不一致（对方是 " +
          std::to_string(hello.protocol_version) + "，这里是 " +
          std::to_string(kProtocolVersion) + "）");
      channel->Send(Message::Refused("两边的游戏版本不一样，请都更新到最新版"));
      channel->Close();
      continue;
    }
    Arrival arrival;
    arrival.channel = std::move(channel);
    arrival.room_code = hello.room_code;
    arrival.join_only = hello.join_only;
    arrivals.push_back(std::move(arrival));
  }
  pending_.swap(still_waiting);
  return arrivals;
}

void Greeter::Log(const std::string& line) const {
  if (logger_) {
    logger_(line);
  }
}

}  // namespace deckbuilder
