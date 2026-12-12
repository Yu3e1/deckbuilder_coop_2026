#include "adventure/text_fields.h"

#include <cstddef>
#include <utility>

namespace deckbuilder {

namespace {

// 去掉行尾的回车：在 Windows 上用记事本改过的文件每行多一个 '\r'。
std::string StripCarriageReturn(std::string line) {
  if (!line.empty() && line[line.size() - 1] == '\r') {
    line.erase(line.size() - 1);
  }
  return line;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::size_t begin = 0;
  while (begin <= text.size()) {
    std::size_t end = text.find('\n', begin);
    if (end == std::string::npos) {
      end = text.size();
    }
    lines.push_back(StripCarriageReturn(text.substr(begin, end - begin)));
    begin = end + 1;
  }
  return lines;
}

}  // namespace

bool TextFields::Parse(const std::string& text, const std::string& header) {
  fields_.clear();
  const std::vector<std::string> lines = SplitLines(text);
  if (lines.empty() || lines[0] != header) {
    return false;
  }
  for (std::size_t i = 1; i < lines.size(); ++i) {
    const std::string& line = lines[i];
    if (line.empty()) {
      continue;
    }
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos || equals == 0) {
      return false;
    }
    const std::string key = line.substr(0, equals);
    if (fields_.count(key) > 0) {
      return false;
    }
    fields_[key] = line.substr(equals + 1);
  }
  return true;
}

bool TextFields::Has(const std::string& key) const {
  return fields_.count(key) > 0;
}

bool TextFields::GetString(const std::string& key, std::string* value) const {
  const auto found = fields_.find(key);
  if (found == fields_.end()) {
    return false;
  }
  *value = found->second;
  return true;
}

bool TextFields::GetNumber(const std::string& key, std::uint32_t max,
                           std::uint32_t* value) const {
  std::string text;
  // 最多 10 位：再长一定超出 32 位无符号整数。
  if (!GetString(key, &text) || text.empty() || text.size() > 10) {
    return false;
  }
  std::uint64_t number = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') {
      return false;
    }
    number = number * 10 + static_cast<std::uint64_t>(c - '0');
  }
  if (number > max) {
    return false;
  }
  *value = static_cast<std::uint32_t>(number);
  return true;
}

bool TextFields::GetInt(const std::string& key, int max, int* value) const {
  std::uint32_t number = 0;
  if (max < 0 || !GetNumber(key, static_cast<std::uint32_t>(max), &number)) {
    return false;
  }
  *value = static_cast<int>(number);
  return true;
}

bool TextFields::GetList(const std::string& key,
                         std::vector<std::string>* value) const {
  std::string text;
  if (!GetString(key, &text)) {
    return false;
  }
  std::vector<std::string> items;
  if (!text.empty()) {
    std::size_t begin = 0;
    while (true) {
      const std::size_t comma = text.find(',', begin);
      const std::size_t end = comma == std::string::npos ? text.size() : comma;
      if (end == begin) {
        return false;  // 两个逗号挨着，或者以逗号开头、结尾。
      }
      items.push_back(text.substr(begin, end - begin));
      if (comma == std::string::npos) {
        break;
      }
      begin = comma + 1;
    }
  }
  *value = std::move(items);
  return true;
}

void AppendField(std::string& text, const std::string& key,
                 const std::string& value) {
  text += key + "=" + value + "\n";
}

void AppendField(std::string& text, const std::string& key,
                 std::uint32_t value) {
  AppendField(text, key, std::to_string(value));
}

void AppendField(std::string& text, const std::string& key,
                 const std::vector<std::string>& values) {
  std::string joined;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (i > 0) {
      joined += ",";
    }
    joined += values[i];
  }
  AppendField(text, key, joined);
}

}  // namespace deckbuilder
