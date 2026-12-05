// 在线联机的入口：不用填地址，创建房间，或者输入朋友给的房间号加入。
#ifndef CLASSES_SCENES_INTERNET_MENU_SCENE_H_
#define CLASSES_SCENES_INTERNET_MENU_SCENE_H_

#include <memory>
#include <string>

#include "cocos2d.h"
#include "net/online_session.h"

namespace deckbuilder {

// 游戏自己知道服务器在哪里（见 net/server_address.h），界面上不显示地址。
//   - 创建房间：服务器新开一间，进去后右上角显示房间号，把它告诉朋友。
//   - 加入房间：输入朋友给的房间号。号码对不上时留在这个界面上提示，
//     不会悄悄新开一间。
// 点了按钮以后先在这个界面上等服务器的答复，进得去才切到房间界面。
class InternetMenuScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(InternetMenuScene);

  bool init() override;
  void update(float delta) override;

 private:
  void BuildKeypad();
  void AppendDigit(char digit);
  void DeleteLastDigit();
  void RefreshCode();
  // 底部的一行字：出错时是红色的，等待时是普通的颜色。
  void ShowError(const std::string& text);
  void ShowStatus(const std::string& text);

  void CreateRoom();
  void JoinRoom();
  // 连上服务器并发出握手。join_only 见 OnlineSession::CreateGuest。
  void Connect(const std::string& room_code, bool join_only);

  // 输入框里的房间号：最多 kRoomCodeLength 位数字。
  std::string room_code_;
  // 已经连上、还在等服务器答复的会话；没有在等时为空。
  std::shared_ptr<OnlineSession> pending_;
  // 已经等了多少秒。
  float waited_ = 0.0f;
  // 由场景节点树持有。
  cocos2d::Label* code_label_ = nullptr;
  cocos2d::Label* message_label_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_INTERNET_MENU_SCENE_H_
