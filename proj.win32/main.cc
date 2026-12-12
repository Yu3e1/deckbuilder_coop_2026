#include "main.h"

#include "app/app_delegate.h"
#include "cocos2d.h"

int WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                     LPTSTR lpCmdLine, int nCmdShow) {
  UNREFERENCED_PARAMETER(hPrevInstance);
  UNREFERENCED_PARAMETER(lpCmdLine);

  AppDelegate app;
  return cocos2d::Application::getInstance()->run();
}
