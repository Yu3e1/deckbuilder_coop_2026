// 主菜单：开始冒险、单人练习战、局域网联机，或退出游戏。
#ifndef CLASSES_SCENES_MAIN_MENU_SCENE_H_
#define CLASSES_SCENES_MAIN_MENU_SCENE_H_

#include "cocos2d.h"

namespace deckbuilder {

class MainMenuScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(MainMenuScene);

  bool init() override;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_MAIN_MENU_SCENE_H_
