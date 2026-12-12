#include "net/server_address.h"

#include <cstddef>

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

}  // namespace

const char kServerAddressFileName[] = "server.txt";

const char* BuiltInServerAddress() { return "47.103.188.145"; }

std::string ParseServerAddress(const std::string& file_text) {
  std::size_t start = 0;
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
    if (line.size() > kMaxAddressLength) {
      return "";
    }
    for (char c : line) {
      if (!IsAddressCharacter(c)) {
        return "";
      }
    }
    return line;
  }
  return "";
}

std::string ChooseServerAddress(const std::string& file_text) {
  const std::string from_file = ParseServerAddress(file_text);
  return from_file.empty() ? BuiltInServerAddress() : from_file;
}

}  // namespace deckbuilder
