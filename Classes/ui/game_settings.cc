#include "ui/game_settings.h"

#include <algorithm>
#include <cmath>

#include "cocos2d.h"

namespace deckbuilder {
namespace settings {

namespace {

constexpr char kSpeedKey[] = "battle_speed_level";
constexpr char kConfirmKey[] = "confirm_end_turn";
constexpr char kFullscreenKey[] = "fullscreen";

constexpr float kSpeedFactors[kSpeedLevels] = {1.0f, 1.5f, 2.0f};
const char* const kSpeedNames[kSpeedLevels] = {"正常", "1.5 倍", "2 倍"};

// 退出全屏时窗口的大小：16:9，最多占屏幕的八成，和刚打开时一样。
constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
constexpr float kScreenFill = 0.8f;

int ClampLevel(int level) {
  return std::max(0, std::min(level, kSpeedLevels - 1));
}

// 把窗口切成全屏或窗口。只有桌面平台有窗口可切。
void SwitchWindow(bool fullscreen) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || \
    (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX) || \
    (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
  auto* view = dynamic_cast<cocos2d::GLViewImpl*>(
      cocos2d::Director::getInstance()->getOpenGLView());
  if (view == nullptr || view->isFullscreen() == fullscreen) {
    return;
  }
  if (fullscreen) {
    view->setFullscreen();
    return;
  }
  const cocos2d::Size monitor = view->getMonitorSize();
  float scale = 1.0f;
  if (monitor.width > 0.0f && monitor.height > 0.0f) {
    scale =
        std::max(1.0f, std::min(monitor.width * kScreenFill / kDesignWidth,
                                monitor.height * kScreenFill / kDesignHeight));
  }
  view->setWindowed(static_cast<int>(std::floor(kDesignWidth * scale)),
                    static_cast<int>(std::floor(kDesignHeight * scale)));
#else
  (void)fullscreen;
#endif
}

}  // namespace

int SpeedLevel() {
  return ClampLevel(
      cocos2d::UserDefault::getInstance()->getIntegerForKey(kSpeedKey, 0));
}

void SetSpeedLevel(int level) {
  cocos2d::UserDefault::getInstance()->setIntegerForKey(kSpeedKey,
                                                        ClampLevel(level));
  cocos2d::UserDefault::getInstance()->flush();
}

float SpeedFactor() { return kSpeedFactors[SpeedLevel()]; }

const char* SpeedName(int level) { return kSpeedNames[ClampLevel(level)]; }

bool ConfirmEndTurn() {
  return cocos2d::UserDefault::getInstance()->getBoolForKey(kConfirmKey, true);
}

void SetConfirmEndTurn(bool on) {
  cocos2d::UserDefault::getInstance()->setBoolForKey(kConfirmKey, on);
  cocos2d::UserDefault::getInstance()->flush();
}

bool Fullscreen() {
  return cocos2d::UserDefault::getInstance()->getBoolForKey(kFullscreenKey,
                                                            false);
}

void SetFullscreen(bool on) {
  cocos2d::UserDefault::getInstance()->setBoolForKey(kFullscreenKey, on);
  cocos2d::UserDefault::getInstance()->flush();
  SwitchWindow(on);
}

void ApplyAtStartup() {
  if (Fullscreen()) {
    SwitchWindow(true);
  }
}

void ApplyBattleSpeed(bool in_battle) {
  cocos2d::Director::getInstance()->getScheduler()->setTimeScale(
      in_battle ? SpeedFactor() : 1.0f);
}

}  // namespace settings
}  // namespace deckbuilder
