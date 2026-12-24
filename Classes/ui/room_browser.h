#ifndef CLASSES_UI_ROOM_BROWSER_H_
#define CLASSES_UI_ROOM_BROWSER_H_

#include <chrono>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "net/message.h"
#include "ui/room_connection.h"

namespace deckbuilder {

// 一个短连接只查一次目录，不创建游戏会话。查不到时仍可手动进房。
class RoomBrowser {
 public:
  using Clock = std::chrono::steady_clock;
  using Time = Clock::time_point;
  enum class Status { kIdle, kChecking, kOnline, kLegacy, kMismatch, kUnavailable };

  std::function<void()> Start(std::function<RoomConnection::Channel()> dial,
                              Time now) {
    Cancel();
    started_ = now;
    status_ = Status::kChecking;
    return request_.Start(std::move(dial));
  }

  void Cancel() {
    request_.Cancel();
    wire_.reset();
    rows_.clear();
    status_ = Status::kIdle;
  }

  // 只在状态变化时通知界面重绘，避免每帧重建按钮。
  bool Poll(Time now) {
    if (status_ != Status::kChecking) return false;
    if (now - started_ >= std::chrono::seconds(5)) return Finish(Status::kUnavailable);
    try {
      if (request_.busy()) {
        if (!request_.ready()) return false;
        wire_ = request_.Take();
        if (!wire_ || !wire_->is_open()) return Finish(Status::kUnavailable);
        Message hello = Message::Hello();
        hello.text = kBrowseRooms;
        wire_->Send(hello);
      }
      if (!wire_) return Finish(Status::kUnavailable);
      for (const auto& reply : wire_->Receive()) {
        if (reply.type == MessageType::kRoomList) {
          rows_ = reply.listings;
          return Finish(Status::kOnline);
        }
        if (reply.type == MessageType::kRefused) {
          // 6.2 会把扩展握手当作无效续连，未创建房间，也不会挤掉座位。
          if (reply.text.find("重连已过期") != std::string::npos)
            return Finish(Status::kLegacy);
          if (reply.text.find("两边的游戏版本不一样") != std::string::npos ||
              reply.text.find("联机版本不同") != std::string::npos)
            return Finish(Status::kMismatch);
        }
        return Finish(Status::kUnavailable);
      }
      if (!wire_->is_open()) return Finish(Status::kUnavailable);
    } catch (const std::exception&) {
      return Finish(Status::kUnavailable);
    }
    return false;
  }

  Status status() const { return status_; }
  const std::vector<RoomListing>& rows() const { return rows_; }

  std::string StatusText() const {
    switch (status_) {
      case Status::kChecking: return "正在检查服务器";
      case Status::kOnline: return "服务器在线  ·  支持公开房间";
      case Status::kLegacy: return "服务器在线  ·  仅支持房号邀请";
      case Status::kMismatch: return "协议不同，请核对版本";
      case Status::kUnavailable: return "暂未连通，可刷新或直接尝试进房";
      default: return "尚未检查";
    }
  }

 private:
  bool Finish(Status status) {
    request_.Cancel();
    wire_.reset();
    status_ = status;
    return true;
  }

  RoomConnection request_;
  RoomConnection::Channel wire_;
  Time started_;
  Status status_ = Status::kIdle;
  std::vector<RoomListing> rows_;
};

// 只保留本次运行中成功进过的房间，按服务器隔离。回房仍需服务器确认。
class RecentRooms {
 public:
  void Remember(const std::string& server, const std::string& code) {
    if (server.empty() || code.empty() || !IsValidRoomCode(code)) return;
    Forget(server, code);
    rooms_.insert(rooms_.begin(), {server, code});
    if (rooms_.size() > 12) rooms_.pop_back();
  }

  void Forget(const std::string& server, const std::string& code) {
    for (auto it = rooms_.begin(); it != rooms_.end();) {
      if (it->first == server && (code.empty() || it->second == code))
        it = rooms_.erase(it);
      else
        ++it;
    }
  }

  std::vector<std::string> For(const std::string& server) const {
    std::vector<std::string> codes;
    for (const auto& entry : rooms_) {
      if (entry.first == server) codes.push_back(entry.second);
      if (codes.size() == 3) break;
    }
    return codes;
  }

 private:
  std::vector<std::pair<std::string, std::string>> rooms_;
};
}  // namespace deckbuilder
#endif
