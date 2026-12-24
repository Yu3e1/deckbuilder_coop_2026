// 两种联机入口。直连由房主监听，在线房间由独立服务器分配。
#ifndef CLASSES_SCENES_ONLINE_MENU_SCENE_H_
#define CLASSES_SCENES_ONLINE_MENU_SCENE_H_

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "net/online_session.h"
#include "ui/room_connection.h"
#include "ui/room_browser.h"

#include "cocos2d.h"

namespace deckbuilder {

class OnlineMenuScene : public cocos2d::Scene {
 public:
  CREATE_FUNC(OnlineMenuScene);

  bool init() override;
  static OnlineMenuScene* ReturnToServer(const std::string& address);
  void update(float delta) override;

 protected:
  bool InitMenu(bool internet);

 private:
  void BuildConnectionOptions();
  void BuildQuickMenu();
  void CheckServer();
  void UpdateServerLabel();
  void ShowDirectory(bool visible);
  void DrawDirectory();
  void JoinListed(const std::string& code);
  static RecentRooms& History();

  RoomBrowser browser_;
  cocos2d::Node* directory_ = nullptr;
  cocos2d::Node* recent_button_ = nullptr;
  cocos2d::Label* recent_label_ = nullptr;
  std::size_t page_ = 0;
  bool redraw_directory_ = false;
  bool public_request_ = false;
  void BuildKeypad(cocos2d::Node* parent, bool digits_only);
  void ShowQuickMenu(bool quick);
  bool QuickMenu() const;
  void RefreshDigits();
  void PasteDigits();
  void ConnectionFailed(const RoomProblem& problem);
  void Back();
  void BuildWaitingBar();
  void ShowWaiting(bool waiting);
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
  void Connect(bool join_only, const std::string& code, bool public_room = false);
  bool Busy() const;
  void ShowLocalAddress();

  bool internet_ = false;
  bool control_down_ = false;
  bool opening_ = false;  // 进房成功到场景切换之间，屏蔽连点。
  int shown_seconds_ = -1;
  cocos2d::Label* countdown_ = nullptr;
  bool replace_code_ = false;
  // 粘贴失败后不让回车误加入旧房间，局域网下尤其要防止空房号触发直连。
  std::string paste_error_;
  cocos2d::Node* options_ = nullptr;
  cocos2d::Node* quick_ = nullptr;
  cocos2d::Label* server_label_ = nullptr;
  std::vector<cocos2d::Label*> digits_;
  std::vector<cocos2d::Node*> rims_;
  bool replace_address_ = false;
  std::vector<std::string> local_addresses_;
  std::size_t local_index_ = 0;
  cocos2d::Label* local_label_ = nullptr;

  // 连接在后台建立。只有网络通道在工作线程中创建，界面和会话留在主线程。
  RoomConnection connecting_;
  cocos2d::Node* back_ = nullptr;
  cocos2d::Node* waiting_bar_ = nullptr;
  cocos2d::Node* retry_ = nullptr;
  std::shared_ptr<OnlineSession> pending_;
  bool join_only_ = false;
  std::string requested_code_;
  std::chrono::steady_clock::time_point deadline_;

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
