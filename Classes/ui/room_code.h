#ifndef CLASSES_UI_ROOM_CODE_H_
#define CLASSES_UI_ROOM_CODE_H_

#include <string>

#include "net/message.h"

namespace deckbuilder {

// 剪贴板只提供房间号和服务器类型，不接受里面的连接地址。
struct RoomInvite {
  enum class Source { kNumber, kDefaultServer, kCustomServer };

  std::string code;
  Source source = Source::kNumber;
  bool different_protocol = false;
  std::string protocol;  // 只用于显示邀请中的协议号。

  static std::string Make(const std::string& code, bool default_server);
  static RoomInvite Parse(const std::string& text);
  std::string PasteError(bool online, bool default_server) const;
};

inline std::string PastedRoomCode(const std::string& text) {
  return RoomInvite::Parse(text).code;
}

bool CopyRoomCode(const std::string& code);
bool CopyRoomInvite(const std::string& code, bool default_server);
RoomInvite PasteRoomInvite();

}  // namespace deckbuilder

#endif  // CLASSES_UI_ROOM_CODE_H_
