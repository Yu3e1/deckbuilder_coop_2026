#include "ui/room_code.h"

#include "cocos2d.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
#include "platform/android/jni/JniHelper.h"
#endif

namespace deckbuilder {

// 只有主动点「复制」或「粘贴」时才使用系统剪贴板。
namespace {
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || \
    CC_TARGET_PLATFORM == CC_PLATFORM_LINUX || CC_TARGET_PLATFORM == CC_PLATFORM_MAC
GLFWwindow* GameWindow() {
  auto* view = static_cast<cocos2d::GLViewImpl*>(
      cocos2d::Director::getInstance()->getOpenGLView());
  return view ? view->getWindow() : nullptr;
}

bool CopyText(const std::string& text) {
  auto* window = GameWindow();
  if (!window || text.empty()) return false;
  // Windows 聊天软件通常使用 CRLF，邀请在别的系统上仍可直接识别。
  std::string clipboard;
  for (char c : text) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
    if (c == '\n') clipboard += '\r';
#endif
    clipboard += c;
  }
  glfwSetClipboardString(window, clipboard.c_str());
  const char* copied = glfwGetClipboardString(window);
  return copied && (clipboard == copied || text == copied);
}

RoomInvite ReadInvite() {
  auto* window = GameWindow();
  const char* text = window ? glfwGetClipboardString(window) : nullptr;
  if (!text) return {};
  std::size_t length = 0;
  while (length <= 512 && text[length]) ++length;
  return length <= 512 ? RoomInvite::Parse(std::string(text, length)) : RoomInvite();
}
#elif CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
constexpr char kActivity[] = "com.moyuan.deckbuilder.AppActivity";

bool CopyText(const std::string& text) {
  return !text.empty() && cocos2d::JniHelper::callStaticBooleanMethod(
      kActivity, "copyRoomText", text);
}

RoomInvite ReadInvite() {
  return RoomInvite::Parse(cocos2d::JniHelper::callStaticStringMethod(
      kActivity, "readRoomText"));
}
#else
bool CopyText(const std::string&) { return false; }
RoomInvite ReadInvite() { return {}; }
#endif
}  // namespace

bool CopyRoomCode(const std::string& code) {
  return !code.empty() && IsValidRoomCode(code) && CopyText(code);
}

bool CopyRoomInvite(const std::string& code, bool default_server) {
  return CopyText(RoomInvite::Make(code, default_server));
}

RoomInvite PasteRoomInvite() { return ReadInvite(); }

}  // namespace deckbuilder
