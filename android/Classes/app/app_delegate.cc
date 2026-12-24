#include "app/app_delegate.h"

#include <algorithm>
#include <cmath>

#include "net/online_session.h"
#include "scenes/main_menu_scene.h"
#include "ui/game_settings.h"

namespace {

// 设计分辨率：所有界面都按 1280×720 排版，窗口多大都等比缩放到这个尺寸。
constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
constexpr char kWindowTitle[] = "Deckbuilder Coop";

// 刚打开时窗口最多占屏幕的这个比例（留出任务栏和标题栏的位置）。
constexpr float kScreenFill = 0.8f;
// 文字按设计尺寸的 2 倍渲染：窗口放大到 2 倍以内文字都是清楚的。
// 这个数只影响文字的清晰度，不影响排版（人物图片不受它影响）。
constexpr float kTextScale = 2.0f;

// 按屏幕大小决定刚打开时的窗口大小：保持 16:9，最多占屏幕的 kScreenFill，
// 不小于设计分辨率。屏幕大小取不到时用设计分辨率。
cocos2d::Size InitialWindowSize(const cocos2d::Size& monitor) {
  if (monitor.width <= 0.0f || monitor.height <= 0.0f) {
    return cocos2d::Size(kDesignWidth, kDesignHeight);
  }
  const float scale =
      std::max(1.0f, std::min(monitor.width * kScreenFill / kDesignWidth,
                              monitor.height * kScreenFill / kDesignHeight));
  return cocos2d::Size(std::floor(kDesignWidth * scale),
                       std::floor(kDesignHeight * scale));
}

}  // namespace

void AppDelegate::initGLContextAttrs() {
  // red, green, blue, alpha, depth, stencil, multisamplesCount
  // Cocos2d-x 4.0 把 GLContextAttrs 声明在全局命名空间（CCGLView.h），
  // 不在 cocos2d:: 里。
  GLContextAttrs attrs = {8, 8, 8, 8, 24, 8, 0};
  cocos2d::GLView::setGLContextAttrs(attrs);
}

bool AppDelegate::applicationDidFinishLaunching() {
#ifdef MOYUAN_PORTABLE
  // 便携测试版单独存档，避免与已安装的版本共用进度。
  auto* files = cocos2d::FileUtils::getInstance();
  const std::string saves = files->getDefaultResourceRootPath() + "saves/";
  if (files->createDirectory(saves)) files->setWritablePath(saves);
#endif
  auto* director = cocos2d::Director::getInstance();
  auto* glview = director->getOpenGLView();
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  // 安卓由引擎的 javaactivity-android.cpp 创建 OpenGL 视图。
  if (!glview) return false;
#else
  if (glview == nullptr) {
    // 最后一个参数 resizable：窗口可以拖边框改大小，也可以最大化。
    auto* window = cocos2d::GLViewImpl::createWithRect(
        kWindowTitle, cocos2d::Rect(0, 0, kDesignWidth, kDesignHeight), 1.0f,
        true);
    // 高分辨率屏幕上 1280×720 的窗口太小，按屏幕大小放大。
    const cocos2d::Size size = InitialWindowSize(window->getMonitorSize());
    window->setFrameSize(size.width, size.height);
    glview = window;
    director->setOpenGLView(glview);
  }

#endif
  director->setAnimationInterval(1.0f / 60.0f);
  // SHOW_ALL：画面等比缩放并完整显示，窗口比例不是 16:9 时两边留黑边。
  // 窗口大小改变时引擎会按同样的策略重新计算，点击位置也跟着换算。
  glview->setDesignResolutionSize(kDesignWidth, kDesignHeight,
                                  ResolutionPolicy::SHOW_ALL);
  director->setContentScaleFactor(kTextScale);

  // 上次退出时开着全屏的话，这次一打开就是全屏。
  deckbuilder::settings::ApplyAtStartup();

  director->runWithScene(deckbuilder::MainMenuScene::create());
  return true;
}

void AppDelegate::applicationDidEnterBackground() {
#ifdef _WIN32
  // Windows 最小化也会触发后台事件。联机时降低帧率，让收发和心跳继续。
  if (deckbuilder::OnlineSession::HasActiveSession()) {
    cocos2d::Director::getInstance()->setAnimationInterval(1.0f / 10.0f);
    return;
  }
#endif
  cocos2d::Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
#ifdef _WIN32
  cocos2d::Director::getInstance()->setAnimationInterval(1.0f / 60.0f);
#endif
  cocos2d::Director::getInstance()->startAnimation();
}
