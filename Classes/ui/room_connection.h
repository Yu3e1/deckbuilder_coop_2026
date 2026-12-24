#ifndef CLASSES_UI_ROOM_CONNECTION_H_
#define CLASSES_UI_ROOM_CONNECTION_H_

#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <utility>

#include "net/channel.h"
#include "net/server_address.h"
#include "net/socket.h"

namespace deckbuilder {

// 网络暂时不通可以保留原请求重试。房号或版本有误时先引导玩家修正。
struct RoomProblem {
  std::string text;
  bool retry;

  static RoomProblem Dial(NetworkError::Kind kind, bool online, bool builtin) {
    if (kind == NetworkError::Kind::kAddress) {
      return {"无法解析服务器地址。请检查地址，或在更多设置中恢复内置地址。", false};
    }
    const bool timeout = kind == NetworkError::Kind::kTimeout;
    if (!online) {
      return {timeout ? "连接房主超时。请确认两台电脑能互访，或改用在线联机。"
                      : "连不上房主。请确认对方已开房，并核对局域网地址和 TCP 47000。",
              true};
    }
    if (builtin) {
      return {timeout ? "默认服务器连接超时。请检查网络后重试，或切换网络。"
                      : "暂时连不上默认服务器。请检查网络后重试，同一网络也可用局域网联机。",
              true};
    }
    return {timeout ? "自选服务器连接超时。请核对地址，或在更多设置中恢复内置地址。"
                    : "连不上自选服务器。请确认服务已启动，或在更多设置中恢复内置地址。",
            true};
  }

  static RoomProblem Refused(const std::string& reason) {
    if (reason.find("没有这个房间") != std::string::npos) {
      return {"没找到房间。请核对房号和服务器，可直接输入新房号。", false};
    }
    if (reason.find("房间已满") != std::string::npos) {
      return {"房间已满，最多 4 人。等朋友空出位置后再试。", true};
    }
    if (reason.find("正在战斗") != std::string::npos ||
        reason.find("正在冒险") != std::string::npos) {
      return {"朋友正在对局中。等他们返回房间后，点「重试」即可。", true};
    }
    if (reason.find("房间已经开满") != std::string::npos) {
      return {"服务器房间已满，请稍后重试。", true};
    }
    return {ConnectionRefusal(reason), false};
  }
};

// 一次进房请求。网络线程只建立通道，只有主线程取走通道后才会发送进房消息。
class RoomConnection {
 public:
  using Channel = std::unique_ptr<MessageChannel>;

  std::function<void()> Start(std::function<Channel()> connect) {
    task_ = std::make_shared<Task>(std::move(connect));
    result_ = task_->get_future();
    std::weak_ptr<Task> request = task_;
    return [request] {
      // 已经取消的排队任务不再发起连接。任务不持有场景或按钮。
      if (auto task = request.lock()) (*task)();
    };
  }

  bool busy() const { return result_.valid(); }

  bool ready() const {
    return busy() && result_.wait_for(std::chrono::seconds(0)) ==
                         std::future_status::ready;
  }

  Channel Take() {
    task_.reset();
    return result_.get();
  }

  void Cancel() {
    // 丢弃这次的接收端。即使旧连接稍后才完成，也不会影响下一次请求。
    task_.reset();
    result_ = {};
  }

 private:
  using Task = std::packaged_task<Channel()>;
  std::shared_ptr<Task> task_;
  std::future<Channel> result_;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_ROOM_CONNECTION_H_
