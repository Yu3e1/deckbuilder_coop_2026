#include "net/greeter.h"

#include <random>

#include "net/message.h"
#include "net/server_address.h"

namespace deckbuilder {

Greeter::Greeter(std::unique_ptr<ChannelListener> listener,
                 std::size_t max_pending)
    : listener_(std::move(listener)), max_pending_(max_pending) {}

std::vector<Greeter::Arrival> Greeter::Poll(Clock::time_point now) {
  if (listener_ != nullptr) {
    // 给已经在对局的玩家留出本轮处理时间。
    for (int accepted = 0; accepted < 32; ++accepted) {
      std::unique_ptr<MessageChannel> incoming = listener_->Accept();
      if (incoming == nullptr) {
        break;
      }
      if (pending_.size() >= max_pending_ && !pending_.empty()) {
        pending_.front().channel->Close();
        pending_.erase(pending_.begin());
      }
      pending_.push_back({std::move(incoming), now});
    }
  }

  for (auto it = tickets_.begin(); it != tickets_.end();) {
    if (it->second.expired()) it = tickets_.erase(it);
    else ++it;
  }
  std::vector<Arrival> arrivals;
  std::vector<Pending> still_waiting;
  for (Pending& pending : pending_) {
    auto& channel = pending.channel;
    const std::vector<Message> messages = channel->Receive();
    if (messages.empty()) {
      if (now - pending.accepted >= std::chrono::seconds(10)) {
        channel->Close();
      } else if (channel->is_open()) {
        still_waiting.push_back(std::move(pending));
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
      channel->Send(Message::Refused(ProtocolMismatch(hello.protocol_version)));
      channel->Close();
      continue;
    }
    const bool browse = hello.text == kBrowseRooms;
    const bool publish = hello.text == kCreatePublicRoom;
    if (browse || publish) {
      // 列表请求不占座位，不分配房号。公开房只能由服务器随机分配。
      if (!directory_ || !hello.room_code.empty() || hello.join_only) {
        channel->Send(Message::Refused("请使用在线联机的独立服务器"));
        channel->Close();
        continue;
      }
      if (browse) {
        channel->Send(directory_());
        channel->Close();
        continue;
      }
    }
    if (hello.text == "resume" || publish) {
      auto link = std::make_shared<ResumeChannel::Link>();
      std::random_device rng;
      do {
        link->ticket.clear();
        for (int i = 0; i < 32; ++i)
          link->ticket += "0123456789abcdef"[rng() & 15];
      } while (tickets_.count(link->ticket));
      tickets_[link->ticket] = link;
      link->Accept(std::move(channel));
      channel.reset(new ResumeChannel(link));
    } else if (!hello.text.empty()) {
      auto found = tickets_.find(hello.text);
      auto link = found == tickets_.end() ? nullptr : found->second.lock();
      if (link && !link->closed && ResumeChannel::Clock::now() < link->deadline) {
        link->Accept(std::move(channel));
      } else {
        channel->Send(Message::Refused("重连已过期，请重新进入房间"));
        channel->Close();
      }
      continue;
    }
    Arrival arrival;
    arrival.channel = std::move(channel);
    arrival.room_code = hello.room_code;
    arrival.join_only = hello.join_only;
    arrival.public_room = publish;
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
