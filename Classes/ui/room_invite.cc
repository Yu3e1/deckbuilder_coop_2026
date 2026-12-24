#include "ui/room_code.h"

namespace deckbuilder {
namespace {

// 允许聊天软件改换行、输入法改数字宽度。其余字符必须符合游戏的邀请格式。
std::string Normalize(const std::string& text) {
  std::string result;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const auto first = static_cast<unsigned char>(text[i]);
    if (first == ' ' || first == '\t' || first == '\r' || first == '\n') continue;
    if (first == 0xef && i + 2 < text.size() &&
        static_cast<unsigned char>(text[i + 1]) == 0xbc) {
      const auto last = static_cast<unsigned char>(text[i + 2]);
      if (last >= 0x90 && last <= 0x99) {
        result += static_cast<char>('0' + last - 0x90);
        i += 2;
        continue;
      }
    }
    result += text[i];
  }
  return result;
}

bool ValidNumber(const std::string& code) {
  return code.size() == kRoomCodeLength && IsValidRoomCode(code);
}

const char kPrefix[] = "《墨渊》联机邀请";
const char kAction[] = "进入「在线联机」，粘贴整条邀请或输入四位房号，按回车加入。";

}  // namespace

std::string RoomInvite::Make(const std::string& code, bool default_server) {
  if (!ValidNumber(code)) return "";
  const char* server = default_server ? "默认服务器" : "自选服务器";
  return std::string(kPrefix) + "\n房间号 " + code + " · " + server +
         " · 协议 " + std::to_string(kProtocolVersion) + "\n" + kAction;
}

RoomInvite RoomInvite::Parse(const std::string& text) {
  if (text.size() > 512) return {};
  const auto line = Normalize(text);
  RoomInvite invite;
  // 只接受明确的短房号，不从聊天记录、网址或多条邀请中猜数字。
  std::string digits = line;
  for (const std::string prefix : {"房间号", "房号"}) {
    if (line.compare(0, prefix.size(), prefix) != 0) continue;
    digits = line.substr(prefix.size());
    if (digits.find("：") == 0) digits.erase(0, std::string("：").size());
    else if (digits.find(':') == 0) digits.erase(0, 1);
    break;
  }
  if (ValidNumber(digits)) {
    invite.code = digits;
    return invite;
  }
  const std::string prefix = std::string(kPrefix) + "房间号";
  if (line.compare(0, prefix.size(), prefix) != 0) return {};
  const auto number = line.substr(prefix.size(), kRoomCodeLength);
  if (!ValidNumber(number)) return {};

  // 先核对格式，再检查协议号。版本号、IP 或聊天记录里的数字都不当房号。
  const auto rest = line.substr(prefix.size() + number.size());
  const std::string normal = "·默认服务器·协议";
  const std::string custom = "·自选服务器·协议";
  std::size_t start = 0;
  if (rest.compare(0, normal.size(), normal) == 0) {
    invite.source = Source::kDefaultServer;
    start = normal.size();
  } else if (rest.compare(0, custom.size(), custom) == 0) {
    invite.source = Source::kCustomServer;
    start = custom.size();
  } else {
    return {};
  }
  const auto end = rest.find_first_not_of("0123456789", start);
  if (end == std::string::npos || end == start || end - start > 5 ||
      rest.substr(end) != kAction) return {};
  invite.protocol = rest.substr(start, end - start);
  if (invite.protocol != std::to_string(kProtocolVersion)) {
    invite.different_protocol = true;
    return invite;
  }
  invite.code = number;
  return invite;
}

std::string RoomInvite::PasteError(bool online, bool default_server) const {
  if (different_protocol) {
    return "邀请使用协议 " + protocol + "，本机协议 " + std::to_string(kProtocolVersion) +
           "，请先和朋友统一版本。";
  }
  if (code.empty()) return "未识别到房号。请复制单条邀请、四位数字或「房号 0386」这样的短消息。";
  if (source == Source::kNumber) return "";
  if (!online) return "这是在线房间邀请，请切到「在线联机」再粘贴。";
  if (source == Source::kDefaultServer && !default_server)
    return "邀请来自默认服务器。请在更多设置中恢复内置地址，再粘贴。";
  if (source == Source::kCustomServer && default_server)
    return "邀请来自自选服务器。请先在更多设置中填好朋友提供的地址。";
  return "";
}

}  // namespace deckbuilder
