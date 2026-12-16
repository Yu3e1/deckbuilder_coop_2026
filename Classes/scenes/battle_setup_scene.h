// 练习战准备界面：选角色、选对手，然后进入战斗。
#ifndef CLASSES_SCENES_BATTLE_SETUP_SCENE_H_
#define CLASSES_SCENES_BATTLE_SETUP_SCENE_H_

#include <cstddef>
#include <vector>

#include "cocos2d.h"
#include "ui/CocosGUI.h"

namespace deckbuilder {

class BattleSetupScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(BattleSetupScene);

  bool init() override;

 private:
  // 按当前选择给两组选项重新上色。
  void RefreshSelection();
  void StartBattle();

  bool signature_trial_ = false;
  cocos2d::Label* trial_status_ = nullptr;
  std::vector<cocos2d::Label*> encounter_relics_;
  std::size_t selected_character_ = 0;
  std::size_t selected_encounter_ = 0;
  // 由场景节点树持有，这里只保存指针用来改颜色。
  std::vector<cocos2d::ui::Layout*> character_panels_;
  std::vector<cocos2d::ui::Layout*> encounter_panels_;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_BATTLE_SETUP_SCENE_H_
