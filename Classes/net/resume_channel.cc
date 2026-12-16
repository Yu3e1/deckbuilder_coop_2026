#include "net/resume_channel.h"

#include <limits>
#include <utility>
#include "net/byte_buffer.h"

namespace deckbuilder {
namespace {
constexpr int kBind = -1;
constexpr int kLeave = -2;
constexpr std::size_t kWindow = 128;
constexpr auto kGrace = std::chrono::seconds(30);
}  // namespace

ResumeChannel::ResumeChannel(Wire wire, Dial dial)
    : link_(std::make_shared<Link>()), dial_(std::move(dial)) {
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

void ResumeChannel::Link::Replay(int ack) {
  while (!pending.empty() && pending.front().serial <= ack) pending.pop_front();
  for (const auto& packet : pending) wire->Send(packet);
}

bool ResumeChannel::Link::Accept(Wire socket) {
  if (closed || Clock::now() >= deadline) return false;
  wire = std::move(socket);
  last = Clock::now();
  deadline = Clock::time_point::max();
  Confirm(kBind);
  Replay(0);
  return true;
}

void ResumeChannel::Send(const Message& message) {
  if (!is_open()) return;
  Link& l = *link_;
  if (message.type == MessageType::kHello && dial_) {
    Message hello = message;
    hello.text = "resume";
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
  if (!l.waiting && l.wire->is_open()) l.wire->Send(l.pending.back());
}

void ResumeChannel::Tick() {
  Link& l = *link_;
  const auto now = Clock::now();
  if (now >= l.deadline) {
    Close();
    return;
  }
  if (now - l.last > std::chrono::seconds(8)) l.wire->Close();
  if (l.wire->is_open()) {
    if (!l.waiting && now - l.ping >= std::chrono::seconds(2)) l.Confirm();
    return;
  }
  if (l.ticket.empty()) {
    Close();
    return;
  }
  if (l.deadline == Clock::time_point::max()) l.deadline = now + kGrace;
  if (!dial_) return;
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
    if (!next) return;
    l.wire = std::move(next);
    l.last = now;
    l.waiting = true;
    Message hello = Message::Hello();
    hello.text = l.ticket;
    l.wire->Send(hello);
  } else if (now >= l.retry) {
    attempt_ = std::async(std::launch::async, dial_);
  }
}

std::vector<Message> ResumeChannel::Receive() {
  std::vector<Message> result;
  if (!is_open()) return result;
  Link& l = *link_;
  bool confirm = false;
  for (const auto& packet : l.wire->Receive()) {
    l.last = Clock::now();
    if (packet.type == MessageType::kRefused && l.waiting) {
      result.push_back(packet);
      Close();
      break;
    }
    if (packet.type != MessageType::kLink || packet.ack < 0 ||
        packet.ack > l.sent || packet.serial == kLeave) {
      Close();
      break;
    }
    if (packet.serial == kBind && dial_ && l.waiting &&
        packet.text.size() == 32 && (l.ticket.empty() || packet.text == l.ticket)) {
      l.ticket = packet.text;
      l.waiting = false;
      l.deadline = Clock::time_point::max();
      l.Replay(packet.ack);
      continue;
    }
    if (l.waiting || packet.serial < 0) {
      Close();
      break;
    }
    while (!l.pending.empty() && l.pending.front().serial <= packet.ack)
      l.pending.pop_front();
    if (packet.serial == 0) continue;
    confirm = true;
    if (packet.serial <= l.received) continue;
    if (packet.serial != l.received + 1) {
      Close();
      break;
    }
    try {
      result.push_back(DecodeMessage(packet.text));
      ++l.received;
    } catch (const DecodeError&) {
      Close();
      break;
    }
  }
  if (is_open() && confirm) l.Confirm();
  if (is_open()) Tick();
  return result;
}
}  // namespace deckbuilder
