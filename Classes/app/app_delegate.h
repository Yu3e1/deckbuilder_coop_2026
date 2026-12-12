// 应用入口：负责创建窗口、设置分辨率并进入主菜单。
#ifndef CLASSES_APP_APP_DELEGATE_H_
#define CLASSES_APP_APP_DELEGATE_H_

#include "cocos2d.h"

// Cocos2d-x 要求的应用委托。覆写的方法名沿用引擎的命名方式。
class AppDelegate : private cocos2d::Application {
 public:
  AppDelegate() = default;
  ~AppDelegate() override = default;

  void initGLContextAttrs() override;
  bool applicationDidFinishLaunching() override;
  void applicationDidEnterBackground() override;
  void applicationWillEnterForeground() override;
};

#endif  // CLASSES_APP_APP_DELEGATE_H_
