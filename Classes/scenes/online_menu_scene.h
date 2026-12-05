// 联机入口：创建房间，或者输入房主或服务器的 IP 地址加入房间。连服务器时
// 还可以填一个房间号，和朋友进同一间。
#ifndef CLASSES_SCENES_ONLINE_MENU_SCENE_H_
#define CLASSES_SCENES_ONLINE_MENU_SCENE_H_

#include <string>

#include "cocos2d.h"

namespace deckbuilder {

class OnlineMenuScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(OnlineMenuScene);

  bool init() override;

 private:
  void BuildKeypad();
  // 往正在输入的那个框里加一个字符，或删掉最后一个。地址框只接受数字和
  // 点，房间号框只接受数字。
  void AppendCharacter(char character);
  void DeleteLastCharacter();
  // 换一个框输入。
  void FocusRoomCode(bool room_code);
  void RefreshInputs();
  void ShowError(const std::string& text);

  void HostRoom();
  void JoinRoom();

  std::string address_;
  // 想进的房间号：空着，或者 kRoomCodeLength 位数字。
  std::string room_code_;
  // 现在键盘和数字按钮是在往房间号框里输入，还是往地址框里。
  bool typing_room_code_ = false;
  // 由场景节点树持有。
  cocos2d::Label* address_label_ = nullptr;
  cocos2d::Label* room_code_label_ = nullptr;
  cocos2d::Node* address_frame_ = nullptr;
  cocos2d::Node* room_code_frame_ = nullptr;
  cocos2d::Label* error_label_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ONLINE_MENU_SCENE_H_
