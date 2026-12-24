// 安卓端的 C++ 入口：引擎加载完 .so 之后会调用 cocos_android_app_init，
// 这里创建 AppDelegate，后面的流程和 Windows / Linux 完全一样。

#include <jni.h>

#include <memory>

#include "app/app_delegate.h"

namespace {

std::unique_ptr<AppDelegate> app_delegate;

}  // namespace

void cocos_android_app_init(JNIEnv* /*env*/) {
  app_delegate.reset(new AppDelegate());
}
