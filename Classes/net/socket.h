// TCP 套接字的 RAII 封装。
#ifndef CLASSES_NET_SOCKET_H_
#define CLASSES_NET_SOCKET_H_

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace deckbuilder {

// 建立连接或监听失败时抛出，what() 是可以直接显示给玩家的中文说明。
class NetworkError : public std::runtime_error {
 public:
  enum class Kind { kNetwork, kAddress, kTimeout };

  explicit NetworkError(const std::string& what, Kind kind = Kind::kNetwork)
      : std::runtime_error(what), kind_(kind) {}
  Kind kind() const { return kind_; }

 private:
  Kind kind_;
};

// 一个 TCP 套接字。
//
// RAII：析构时自动关闭连接，所以任何退出路径（包括抛异常）都不会泄漏。
// 只能移动、不能拷贝，保证同一个系统句柄只有一个拥有者。
//
// 本头文件不包含任何系统头文件：Windows 的 Winsock 和 Linux 的 BSD socket
// 的差异全部藏在 socket.cc 里，其他代码不受 windows.h 那些宏的影响。
//
// 创建出来的套接字都是非阻塞的，Send / Receive / Accept 立刻返回，
// 由游戏主循环每帧调用，不需要另开线程。
class Socket {
 public:
  Socket() = default;  // 无效的套接字
  ~Socket();

  Socket(Socket&& other) noexcept;
  Socket& operator=(Socket&& other) noexcept;
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;

  // 地址留空时监听所有网卡。port 为 0 时由系统挑一个空闲端口，
  // 可用 local_port() 查询（测试使用）。失败时抛出 NetworkError。
  static Socket Listen(std::uint16_t port, const std::string& bind_ip = "");

  // 连接 host:port，最多等待 timeout_ms 毫秒。失败时抛出 NetworkError。
  // 这是唯一会等待的调用，界面应在调用前显示「正在连接」。
  static Socket Connect(const std::string& host, std::uint16_t port,
                        int timeout_ms);

  // 取出一个等待中的连接；没有时返回无效的 Socket。
  Socket Accept();

  // 尝试发送，返回实际发出的字节数（缓冲区满时可能是 0）。
  // 连接已断开时返回 -1。
  int Send(const char* data, std::size_t size);

  // 尝试接收，返回读到的字节数；暂时没有数据返回 0。
  // 对方关闭连接或出错时返回 -1。
  int Receive(char* buffer, std::size_t size);

  bool valid() const { return handle_ != kInvalidHandle; }
  void Close();
  std::uint16_t local_port() const;

 private:
  static constexpr std::intptr_t kInvalidHandle = -1;

  explicit Socket(std::intptr_t handle) : handle_(handle) {}

  // 系统句柄：Windows 上是 SOCKET，Linux 上是文件描述符。
  std::intptr_t handle_ = kInvalidHandle;
};

// 本机的局域网 IPv4 地址（不含 127.0.0.1），房主界面用来告诉对方连哪里。
std::vector<std::string> LocalIpv4Addresses();

}  // namespace deckbuilder

#endif  // CLASSES_NET_SOCKET_H_
