#include "net/resume_channel.h"

#include <limits>
#include <system_error>
#include <thread>
#include <utility>
#include "net/byte_buffer.h"

namespace deckbuilder {
namespace {
constexpr int kBind = -1;
constexpr int kLeave = -2;
constexpr std::size_t kWindow = 128;
constexpr auto kGrace = std::chrono::seconds(kReconnectGraceSeconds);
}  // namespace

ResumeChannel::ResumeChannel(Wire wire, Dial dial, bool public_room)
    : public_room_(public_room), link_(std::make_shared<Link>()), dial_(std::move(dial)) {
  link_->wire = std::move(wire);
}

ResumeChannel::ResumeChannel(std::shared_ptr<Link> link)
    : link_(std::move(link)) {}

ResumeChannel::~ResumeChannel() { Close(); }

void ResumeChannel::Close() {
  if (!link_->closed && link_->wire) {
    link_->Confirm(kLeave);
    link_->wire->Close();
  }
  link_->closed = true;
  timer_.Reset();
  attempt_ = {};  // 放弃本次结果。迟到的通道会自行析构，不再发送进房消息。
}

void ResumeChannel::Link::Confirm(int serial) {
  if (!wire || !wire->is_open()) return;
  Message packet;
  packet.type = MessageType::kLink;
  packet.serial = serial;
  packet.ack = received;
  if (serial == kBind) packet.text = ticket;
  wire->Send(packet);
  ping = Clock::now();
}

void ResumeChannel::Link::Acknowledge(int ack) {
  while (!pending.empty() && pending.front().serial <= ack) pending.pop_front();
}

void ResumeChannel::Link::Replay() {
  for (const auto& packet : pending) wire->Send(packet);
}

bool ResumeChannel::Link::Accept(Wire socket) {
  if (closed || !socket || !socket->is_open() || Clock::now() >= deadline) return false;
  wire = std::move(socket);
  last = Clock::now();
  deadline = Clock::time_point::max();
  Confirm(kBind);
  Replay();
  return true;
}

void ResumeChannel::Send(const Message& message) {
  if (!is_open()) return;
  Link& l = *link_;
  if (message.type == MessageType::kHello && dial_) {
    Message hello = message;
    hello.text = public_room_ ? kCreatePublicRoom : "resume";
    timer_.Sent(0, Clock::now());
    l.wire->Send(hello);
    l.waiting = true;
    return;
  }
  if (l.pending.size() >= kWindow || l.sent == std::numeric_limits<int>::max()) {
    Close();
    return;
  }
  Message packet;
  packet.type = MessageType::kLink;
  packet.serial = ++l.sent;
  packet.ack = l.received;
  packet.text = EncodeMessage(message);
  if (packet.text.size() > 65536) {
    Close();
    return;
  }
  l.pending.push_back(std::move(packet));
  if (!l.waiting && l.wire->is_open()) {
    if (dial_) timer_.Sent(l.sent, Clock::now());
    l.wire->Send(l.pending.back());
  }
}

int ResumeChannel::reconnect_seconds() const {
  if (!is_open() || link_->deadline == Clock::time_point::max()) return 0;
  const auto now = Clock::now();
  if (now >= link_->deadline) return 0;
  const auto remaining = link_->deadline - now;
  const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(remaining);
  return static_cast<int>(seconds.count()) + (remaining > seconds ? 1 : 0);
}

bool ResumeChannel::CheckDeadline() {
  if (Clock::now() < link_->deadline) return true;
  expired_ = true;
  Close();
  return false;
}

void ResumeChannel::Tick() {
  if (!CheckDeadline()) return;
  Link& l = *link_;
  const auto now = Clock::now();
  if (now - l.last > std::chrono::seconds(8)) l.wire->Close();
  if (l.wire->is_open()) {
    if (!l.waiting && now - l.ping >= std::chrono::seconds(2)) l.Confirm();
    return;
  }
  timer_.Reset();
  if (l.ticket.empty()) {
    Close();
    return;
  }
  if (l.deadline == Clock::time_point::max()) l.deadline = now + kGrace;
  if (dial_) Redial(now);
}

// 重拨只替换底层连接。收到原座位确认前，输入仍处于等待状态。
void ResumeChannel::Redial(Clock::time_point now) {
  Link& l = *link_;
  if (attempt_.valid()) {
    if (attempt_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    Wire next;
    try {
      next = attempt_.get();
    } catch (const std::exception&) {
      l.retry = now + std::chrono::seconds(1);
      return;
    }
    if (!next || !next->is_open()) return;
    l.wire = std::move(next);
    l.last = now;
    l.waiting = true;
    Message hello = Message::Hello();
    hello.text = l.ticket;
    timer_.Sent(0, Clock::now());
    l.wire->Send(hello);
  } else if (now >= l.retry) {
    // 即使对方接受 TCP 后立刻断开，或没有返回通道，也不要每帧重试。
    l.retry = now + std::chrono::seconds(1);
    try {
      // std::async 的最后一个 future 析构时可能等待连接完成。
      // 工作线程只拥有拨号函数的副本，不访问当前房间或界面。
      std::packaged_task<Wire()> task(dial_);
      auto result = task.get_future();
      std::thread(std::move(task)).detach();
      attempt_ = std::move(result);
    } catch (const std::system_error&) {
      // 暂时开不出工作线程，下一次再试，原来的截止时间保持不变。
    }
  }
}

// 收到原座位的确认后再补发。握手的往返时间不能当成补发命令的确认。
void ResumeChannel::Bind(const Message& packet) {
  Link& l = *link_;
  timer_.Acknowledge(0, l.last);
  l.ticket = packet.text;
  l.waiting = false;
  l.deadline = Clock::time_point::max();
  l.Acknowledge(packet.ack);
  if (!l.pending.empty()) {
    timer_.Sent(l.pending.back().serial, l.last);
    l.Replay();
  }
}

// 返回 false 时停止处理这一批数据，由 Receive 统一关闭。
bool ResumeChannel::ReadPacket(const Message& packet,
                               std::vector<Message>& result) {
  Link& l = *link_;
  l.last = Clock::now();
  if (packet.type == MessageType::kRefused && l.waiting) {
    result.push_back(packet);
    return false;
  }
  if (packet.type != MessageType::kLink || packet.ack < 0 ||
      packet.ack > l.sent || packet.serial == kLeave) return false;
  if (l.waiting) {
    if (!dial_ || packet.serial != kBind || packet.text.size() != 32 ||
        (!l.ticket.empty() && packet.text != l.ticket)) return false;
    Bind(packet);
    return true;
  }
  if (packet.serial < 0) return false;
  if (dial_) timer_.Acknowledge(packet.ack, l.last);
  l.Acknowledge(packet.ack);
  // 零号是回执。重发的旧消息仍需确认，但不会再交给游戏结算。
  if (packet.serial <= l.received) return true;
  if (packet.serial != l.received + 1) return false;
  try {
    result.push_back(DecodeMessage(packet.text));
  } catch (const DecodeError&) {
    return false;
  }
  ++l.received;
  return true;
}

std::vector<Message> ResumeChannel::Receive() {
  std::vector<Message> result;
  // 窗口最小化或系统休眠后，迟到的消息不能让过期的连接复活。
  if (!is_open() || !CheckDeadline()) return result;
  bool confirm = false;
  for (const auto& packet : link_->wire->Receive()) {
    if (!ReadPacket(packet, result)) {
      Close();
      return result;
    }
    if (packet.serial > 0) confirm = true;
  }
  if (confirm) link_->Confirm();
  Tick();
  return result;
}
}  // namespace deckbuilder
