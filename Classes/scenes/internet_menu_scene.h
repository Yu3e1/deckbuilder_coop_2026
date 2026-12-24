// 在线与局域网共用地址输入、握手和错误处理，只有建房方式不同。
#ifndef CLASSES_SCENES_INTERNET_MENU_SCENE_H_
#define CLASSES_SCENES_INTERNET_MENU_SCENE_H_

#include "scenes/online_menu_scene.h"

namespace deckbuilder {

class InternetMenuScene : public OnlineMenuScene {
 public:
  CREATE_FUNC(InternetMenuScene);
  bool init() override;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_INTERNET_MENU_SCENE_H_
