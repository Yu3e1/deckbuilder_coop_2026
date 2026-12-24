// 冒险准备界面：选一个角色和难度，可以填一个种子，开始第一章。
#ifndef CLASSES_SCENES_ADVENTURE_SETUP_SCENE_H_
#define CLASSES_SCENES_ADVENTURE_SETUP_SCENE_H_

#include <cstddef>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/CocosGUI.h"

namespace deckbuilder {

class AdventureSetupScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(AdventureSetupScene);

  bool init() override;

 private:
  // 按当前选择给角色面板重新上色。
  void RefreshSelection();
  // 种子输入框：只收数字，最多 kMaxSeedDigits 位。
  void AppendToSeed(char digit);
  void DeleteLastSeedDigit();
  void RefreshSeed();
  // 难度那一行：名字、这一级生效的规则、两个加减按钮能不能点。
  void RefreshDifficulty();
  void StartRun();
  void EnterMap();
  void ShowOverwriteDialog();
  bool entering_ = false;
  bool confirm_new_ = false;
  cocos2d::ui::Layout* overwrite_ = nullptr;
  cocos2d::Label* save_notice_ = nullptr;

  void update(float delta) override;

  std::size_t selected_character_ = 0;
  // 玩家输入的种子，空着表示随机。
  std::string seed_text_;
  // 由场景节点树持有，这里只保存指针用来改颜色和文字。
  std::vector<cocos2d::ui::Layout*> character_panels_;
  cocos2d::Label* seed_label_ = nullptr;

  // 选中的难度，和现在最高能选到第几级（通关一级解锁下一级）。
  int difficulty_ = 0;
  int unlocked_difficulty_ = 0;
  // 点了加还是减（+1 / -1），留到 update 里处理。
  int pending_difficulty_step_ = 0;
  // 难度那一行里会变的东西都放在这个节点下面，改难度时整个重画。
  cocos2d::Node* difficulty_row_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ADVENTURE_SETUP_SCENE_H_
