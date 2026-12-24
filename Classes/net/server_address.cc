#include "net/server_address.h"

#include <algorithm>
#include <cstddef>

#include "net/message.h"

namespace deckbuilder {

namespace {

constexpr std::size_t kMaxAddressLength = 253;

bool IsAddressCharacter(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z') || c == '.' || c == '-';
}

bool IsBlank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

// 去掉一行两头的空白。
std::string Trim(const std::string& line) {
  std::size_t first = 0;
  while (first < line.size() && IsBlank(line[first])) {
    ++first;
  }
  std::size_t last = line.size();
  while (last > first && IsBlank(line[last - 1])) {
    --last;
  }
  return line.substr(first, last - first);
}

// 不让网络库将 127.1 或 010.0.0.1 解释成意料之外的地址。
bool ReadIpv4(const std::string& address, int parts[4]) {
  std::size_t pos = 0;
  for (int i = 0; i < 4; ++i) {
    if (i > 0 && (pos == address.size() || address[pos++] != '.')) return false;
    const std::size_t start = pos;
    int value = 0;
    while (pos < address.size() && address[pos] >= '0' && address[pos] <= '9') {
      value = value * 10 + address[pos++] - '0';
      if (value > 255 || pos - start > 3) return false;
    }
    if (pos == start || (pos - start > 1 && address[start] == '0')) return false;
    parts[i] = value;
  }
  return pos == address.size() && parts[0] > 0 && parts[0] < 224 &&
         (parts[0] != 127 || address == "127.0.0.1");
}

int AddressPriority(const std::string& address) {
  int ip[4] = {};
  if (!ReadIpv4(address, ip) || ip[0] == 127) return -1;
  if (ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) ||
      (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31)) return 0;
  if (ip[0] == 198 && (ip[1] == 18 || ip[1] == 19)) return 3;
  if (ip[0] == 169 && ip[1] == 254) return 2;
  return 1;
}

}  // namespace

const char kServerAddressFileName[] = "server.txt";

const char* BuiltInServerAddress() { return "47.103.188.145"; }

std::string ParseServerAddress(const std::string& file_text) {
  // Windows 记事本保存的 UTF-8 文件有时带有 BOM。
  std::size_t start = file_text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
  while (start <= file_text.size()) {
    std::size_t end = file_text.find('\n', start);
    if (end == std::string::npos) {
      end = file_text.size();
    }
    const std::string line = Trim(file_text.substr(start, end - start));
    start = end + 1;
    if (line.empty() || line[0] == '#') {
      continue;
    }
    // 第一行有内容的就是地址；它写得不对就当作没有，不再往下找。
    return IsServerHost(line) ? line : "";
  }
  return "";
}

std::string ChooseServerAddress(const std::string& file_text) {
  const std::string from_file = ParseServerAddress(file_text);
  return from_file.empty() ? BuiltInServerAddress() : from_file;
}

bool IsGameIpv4(const std::string& address) {
  int parts[4] = {};
  return ReadIpv4(address, parts);
}

bool IsServerHost(const std::string& address) {
  if (address.empty() || address.size() > kMaxAddressLength) return false;
  if (address.find_first_not_of("0123456789.") == std::string::npos)
    return IsGameIpv4(address);

  std::size_t length = 0;
  char previous = '.';
  for (char c : address) {
    if (!IsAddressCharacter(c)) return false;
    if (c == '.') {
      if (length == 0 || previous == '-') return false;
      length = 0;
    } else {
      if ((length == 0 && c == '-') || ++length > 63) return false;
    }
    previous = c;
  }
  return length > 0 && previous != '-';
}

std::vector<std::string> OrderedLocalAddresses(
    const std::vector<std::string>& addresses) {
  std::vector<std::string> result;
  for (const auto& address : addresses) {
    if (AddressPriority(address) >= 0 &&
        std::find(result.begin(), result.end(), address) == result.end()) {
      result.push_back(address);
    }
  }
  std::stable_sort(result.begin(), result.end(),
                   [](const std::string& a, const std::string& b) {
                     return AddressPriority(a) < AddressPriority(b);
                   });
  return result;
}

std::string NetworkVersion() {
  return "6.2  ·  协议 " + std::to_string(kProtocolVersion);
}

std::string ProtocolMismatch(int client_protocol) {
  return "联机版本不同。房主或服务器协议 " + std::to_string(kProtocolVersion) +
         "，加入方协议 " + std::to_string(client_protocol) +
         "。请统一客户端和服务器版本。";
}

std::string ConnectionRefusal(const std::string& reason) {
  if (reason.find("两边的游戏版本不一样") != std::string::npos) {
    return "版本不兼容。本机协议 " + std::to_string(kProtocolVersion) +
           "，对方未报告协议号。请更新房主或服务器，或改用同版局域网联机。";
  }
  if (reason.find("没有这个房间") != std::string::npos) {
    return "没有这个房间。请和房主核对服务器地址、四位房间号，并确认房间仍开着。";
  }
  return reason;
}

}  // namespace deckbuilder
