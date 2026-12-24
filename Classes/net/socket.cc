#include "net/socket.h"

#include <utility>

#include "net/server_address.h"

// ---- 平台差异全部集中在这个文件 ----
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace deckbuilder {

constexpr std::intptr_t Socket::kInvalidHandle;

namespace {

#ifdef _WIN32
using NativeSocket = SOCKET;
using SocketLength = int;
const int kSendFlags = 0;

// Winsock 使用前必须初始化一次。用函数内的静态对象保证只做一次，
// 程序退出时自动清理。
void EnsureNetworkReady() {
  struct WinsockSession {
    WinsockSession() {
      WSADATA data;
      if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        throw NetworkError("网络初始化失败");
      }
    }
    ~WinsockSession() { WSACleanup(); }
  };
  static WinsockSession session;
}

void CloseNative(NativeSocket socket) { closesocket(socket); }

bool WouldBlock() {
  const int error = WSAGetLastError();
  return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
}

bool SetNonBlocking(NativeSocket socket) {
  u_long enabled = 1;
  return ioctlsocket(socket, FIONBIO, &enabled) == 0;
}
#else
using NativeSocket = int;
using SocketLength = socklen_t;
// 对方已断开时 send 默认会触发 SIGPIPE 让进程退出，这里关掉它，改为返回错误。
const int kSendFlags = MSG_NOSIGNAL;

void EnsureNetworkReady() {}

void CloseNative(NativeSocket socket) { close(socket); }

bool WouldBlock() {
  return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS;
}

bool SetNonBlocking(NativeSocket socket) {
  const int flags = fcntl(socket, F_GETFL, 0);
  return flags >= 0 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
#endif

NativeSocket ToNative(std::intptr_t handle) {
  return static_cast<NativeSocket>(handle);
}

std::intptr_t FromNative(NativeSocket socket) {
  return static_cast<std::intptr_t>(socket);
}

bool IsValidNative(NativeSocket socket) {
#ifdef _WIN32
  return socket != INVALID_SOCKET;
#else
  return socket >= 0;
#endif
}

// 关闭 Nagle 算法：我们的消息很小而且要求及时，不需要攒够了再发。
void DisableDelay(NativeSocket socket) {
  const int enabled = 1;
  setsockopt(socket, IPPROTO_TCP, TCP_NODELAY,
             reinterpret_cast<const char*>(&enabled), sizeof(enabled));
}

// getaddrinfo 的结果要用 freeaddrinfo 释放，同样用 RAII 包一下。
class AddressList {
 public:
  AddressList(const char* host, const char* service, int flags) {
    addrinfo hints = {};
    hints.ai_family = AF_INET;  // 局域网联机只用 IPv4
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = flags;
    if (getaddrinfo(host, service, &hints, &list_) != 0) {
      list_ = nullptr;
    }
  }
  ~AddressList() {
    if (list_ != nullptr) {
      freeaddrinfo(list_);
    }
  }
  AddressList(const AddressList&) = delete;
  AddressList& operator=(const AddressList&) = delete;

  const addrinfo* first() const { return list_; }

 private:
  addrinfo* list_ = nullptr;
};

}  // namespace

Socket::~Socket() { Close(); }

Socket::Socket(Socket&& other) noexcept : handle_(other.handle_) {
  other.handle_ = kInvalidHandle;
}

Socket& Socket::operator=(Socket&& other) noexcept {
  if (this != &other) {
    Close();
    handle_ = other.handle_;
    other.handle_ = kInvalidHandle;
  }
  return *this;
}

void Socket::Close() {
  if (valid()) {
    CloseNative(ToNative(handle_));
    handle_ = kInvalidHandle;
  }
}

Socket Socket::Listen(std::uint16_t port, const std::string& bind_ip) {
  EnsureNetworkReady();
  const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (!IsValidNative(native)) {
    throw NetworkError("无法创建网络连接");
  }
  Socket result(FromNative(native));  // 从这里开始，出错也会自动关闭

#ifndef _WIN32
  // 程序重启后可以立刻重新监听同一个端口。
  // Windows 上这个选项的含义不同（允许抢占别人的端口），所以不设置。
  const int reuse = 1;
  setsockopt(native, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  if (!bind_ip.empty() &&
      (!IsGameIpv4(bind_ip) || inet_pton(AF_INET, bind_ip.c_str(), &address.sin_addr) != 1)) {
    throw NetworkError("监听地址必须是本机完整的 IPv4 地址");
  }
  address.sin_port = htons(port);
  if (bind(native, reinterpret_cast<const sockaddr*>(&address),
           sizeof(address)) != 0) {
    if (!bind_ip.empty()) {
      throw NetworkError("无法监听 " + bind_ip + "，请检查本机网卡和端口 " +
                         std::to_string(port) + " 是否可用");
    }
    throw NetworkError("端口 " + std::to_string(port) +
                       " 已被占用，无法创建房间");
  }
  // 几个队友可能在同一帧到达。先让系统接住这些连接，进房人数仍由房间判断。
  constexpr int kListenBacklog = 16;
  if (listen(native, kListenBacklog) != 0 || !SetNonBlocking(native)) {
    throw NetworkError("无法开始监听");
  }
  return result;
}

Socket Socket::Connect(const std::string& host, std::uint16_t port,
                       int timeout_ms) {
  EnsureNetworkReady();
  const AddressList addresses(host.c_str(), std::to_string(port).c_str(), 0);
  if (addresses.first() == nullptr) {
    throw NetworkError("地址无效：" + host, NetworkError::Kind::kAddress);
  }

  const NativeSocket native = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (!IsValidNative(native)) {
    throw NetworkError("无法创建网络连接");
  }
  Socket result(FromNative(native));
  if (!SetNonBlocking(native)) {
    throw NetworkError("无法创建网络连接");
  }

  // 非阻塞连接：connect 立刻返回，再用 select 等到连接完成或超时，
  // 这样输错 IP 时不会卡住几十秒。
  const int status =
      connect(native, addresses.first()->ai_addr,
              static_cast<SocketLength>(addresses.first()->ai_addrlen));
  if (status != 0) {
    if (!WouldBlock()) {
      throw NetworkError("无法连接到 " + host);
    }
    fd_set writable;
    FD_ZERO(&writable);
    FD_SET(native, &writable);
    fd_set failed;
    FD_ZERO(&failed);
    FD_SET(native, &failed);
    timeval timeout;
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;
    // 第一个参数在 Windows 上被忽略，在 Linux 上要求是最大描述符加 1。
    const int ready = select(static_cast<int>(native) + 1, nullptr, &writable,
                             &failed, &timeout);
    if (ready < 0) throw NetworkError("连接中断，请检查网络");
    if (ready == 0) {
      throw NetworkError("连接 " + host + " 超时，请检查网络",
                         NetworkError::Kind::kTimeout);
    }
    int error = 0;
    SocketLength length = sizeof(error);
    if (getsockopt(native, SOL_SOCKET, SO_ERROR,
                   reinterpret_cast<char*>(&error), &length) != 0 ||
        error != 0) {
      throw NetworkError("无法连接到 " + host + "，请确认对方已创建房间");
    }
  }
  DisableDelay(native);
  return result;
}

Socket Socket::Accept() {
  if (!valid()) {
    return Socket();
  }
  const NativeSocket native = accept(ToNative(handle_), nullptr, nullptr);
  if (!IsValidNative(native)) {
    return Socket();  // 暂时没有人连接
  }
  Socket result(FromNative(native));
  if (!SetNonBlocking(native)) {
    return Socket();
  }
  DisableDelay(native);
  return result;
}

int Socket::Send(const char* data, std::size_t size) {
  if (!valid()) {
    return -1;
  }
  const auto sent = send(ToNative(handle_), data,
#ifdef _WIN32
                         static_cast<int>(size),
#else
                         size,
#endif
                         kSendFlags);
  if (sent >= 0) {
    return static_cast<int>(sent);
  }
  return WouldBlock() ? 0 : -1;
}

int Socket::Receive(char* buffer, std::size_t size) {
  if (!valid()) {
    return -1;
  }
  const auto received = recv(ToNative(handle_), buffer,
#ifdef _WIN32
                             static_cast<int>(size),
#else
                             size,
#endif
                             0);
  if (received > 0) {
    return static_cast<int>(received);
  }
  if (received == 0) {
    return -1;  // 对方正常关闭了连接
  }
  return WouldBlock() ? 0 : -1;
}

std::uint16_t Socket::local_port() const {
  if (!valid()) {
    return 0;
  }
  sockaddr_in address = {};
  SocketLength length = sizeof(address);
  if (getsockname(ToNative(handle_), reinterpret_cast<sockaddr*>(&address),
                  &length) != 0) {
    return 0;
  }
  return ntohs(address.sin_port);
}

std::vector<std::string> LocalIpv4Addresses() {
  std::vector<std::string> result;
  try {
    EnsureNetworkReady();
  } catch (const NetworkError&) {
    return result;
  }
  char host_name[256] = {};
  if (gethostname(host_name, sizeof(host_name) - 1) != 0) {
    return result;
  }
  const AddressList addresses(host_name, nullptr, 0);
  for (const addrinfo* item = addresses.first(); item != nullptr;
       item = item->ai_next) {
    const sockaddr_in* address =
        reinterpret_cast<const sockaddr_in*>(item->ai_addr);
    char text[INET_ADDRSTRLEN] = {};
    if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text)) == nullptr) {
      continue;
    }
    result.emplace_back(text);
  }
  return OrderedLocalAddresses(result);
}

}  // namespace deckbuilder
