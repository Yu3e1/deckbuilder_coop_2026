#include "scenes/online_menu_scene.h"

#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "net/message.h"
#include "net/online_session.h"
#include "net/socket.h"
#include "net/tcp_channel.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/online_context.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

// IPv4 地址最长 15 个字符，例如 192.168.100.100。
constexpr std::size_t kMaxAddressLength = 15;

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kKeyColor(66, 59, 52);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kErrorText(255, 110, 110);

// 本机的局域网地址，用顿号连接；没有时给出说明。
std::string LocalAddressText() {
  const std::vector<std::string> addresses = LocalIpv4Addresses();
  if (addresses.empty()) {
    return "没有找到局域网地址，请检查网络连接";
  }
  std::string text;
  for (const std::string& address : addresses) {
    if (!text.empty()) {
      text += "、";
    }
    text += address;
  }
  return text;
}

// 房主用它创建战斗：每名玩家按各自选的角色，对手由房主在房间里选。
// 独立服务器（server/main.cc）用的是同一个 CreateEncounterBattle。
std::unique_ptr<Battle> CreateHostedBattle(
    const std::vector<std::string>& character_ids,
    const std::string& encounter_id) {
  std::random_device device;
  // 有人选了同一个角色时，名字后面带上这个称呼来区分。
  std::vector<std::string> seat_names;
  for (std::size_t i = 0; i < character_ids.size(); ++i) {
    seat_names.push_back(i == 0 ? "房主" : std::to_string(i + 1) + " 号位");
  }
  return GameContent::Instance().CreateEncounterBattle(
      character_ids, encounter_id, device(), seat_names);
}

}  // namespace

bool OnlineMenuScene::init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  addChild(MakeBackdrop());

  auto* title = MakeLabel("局域网联机", 40.0f);
  title->setPosition(60.0f, 640.0f);
  addChild(title);

  auto* tip = MakeLabel(
      "一场 2 到 " + std::to_string(kMaxPlayers) +
          " 人。同一个局域网（同一个 Wi-Fi 或路由器）可以直接连房主；"
          "也可以连自己开的服务器程序，填同一个房间号。端口 " +
          std::to_string(kDefaultPort) + "。",
      18.0f, kDimText);
  tip->setPosition(60.0f, 600.0f);
  addChild(tip);

  // ---- 左边：创建房间 ----
  cocos2d::ui::Layout* host_panel =
      MakePanel(cocos2d::Size(540.0f, 420.0f), kPanelColor);
  host_panel->setPosition(cocos2d::Vec2(60.0f, 150.0f));
  addChild(host_panel);

  auto* host_title = MakeLabel("我来当房主", 28.0f);
  host_title->setPosition(24.0f, 360.0f);
  host_panel->addChild(host_title);

  auto* host_tip =
      MakeLabel("创建房间后，把本机地址告诉队友，等他们加入。\n连你在内最多 " +
                    std::to_string(kMaxPlayers) + " 人。\n本机地址：" +
                    LocalAddressText(),
                18.0f, kDimText, 490.0f);
  host_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  host_tip->setPosition(24.0f, 340.0f);
  host_panel->addChild(host_tip);

  auto* host_button =
      MakeButton("创建房间", cocos2d::Size(300.0f, 64.0f),
                 cocos2d::Color3B(74, 118, 80), [this] { HostRoom(); });
  host_button->setPosition(cocos2d::Vec2(24.0f, 30.0f));
  host_panel->addChild(host_button);

  // ---- 右边：加入房间 ----
  cocos2d::ui::Layout* join_panel =
      MakePanel(cocos2d::Size(580.0f, 420.0f), kPanelColor);
  join_panel->setPosition(cocos2d::Vec2(640.0f, 150.0f));
  addChild(join_panel);

  auto* join_title = MakeLabel("加入房间 / 连接服务器", 28.0f);
  join_title->setPosition(664.0f, 510.0f);
  addChild(join_title);

  auto* join_tip = MakeLabel("输入房主或服务器的地址（键盘或下面的按钮）：",
                             18.0f, kDimText);
  join_tip->setPosition(664.0f, 478.0f);
  addChild(join_tip);

  cocos2d::ui::Layout* address_box =
      MakeInputBox(cocos2d::Size(300.0f, 50.0f), &address_frame_);
  address_box->setPosition(cocos2d::Vec2(664.0f, 418.0f));
  address_box->setTouchEnabled(true);
  address_box->addClickEventListener(
      [this](cocos2d::Ref* /*sender*/) { FocusRoomCode(false); });
  addChild(address_box);
  // 字号比标题小一点，用楷体：毛笔字体的数字不好认。
  address_label_ = MakeLabel("", 25.0f);
  address_label_->setPosition(12.0f, 8.0f);
  address_box->addChild(address_label_);

  // 房间号：只有连服务器时有用，所以放在右边一列，不挡着地址。
  auto* code_title = MakeLabel("房间号（连服务器时用）", 18.0f, kDimText);
  code_title->setPosition(976.0f, 346.0f);
  addChild(code_title);
  cocos2d::ui::Layout* code_box =
      MakeInputBox(cocos2d::Size(230.0f, 50.0f), &room_code_frame_);
  code_box->setPosition(cocos2d::Vec2(976.0f, 290.0f));
  code_box->setTouchEnabled(true);
  code_box->addClickEventListener(
      [this](cocos2d::Ref* /*sender*/) { FocusRoomCode(true); });
  addChild(code_box);
  room_code_label_ = MakeLabel("", 25.0f);
  room_code_label_->setPosition(12.0f, 8.0f);
  code_box->addChild(room_code_label_);
  auto* code_tip = MakeLabel(
      std::to_string(kRoomCodeLength) +
          " 位数字，和朋友填同一个就进同一间；空着就新开一间。",
      14.0f, kDimText, 230.0f);
  code_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  code_tip->setPosition(976.0f, 284.0f);
  addChild(code_tip);

  BuildKeypad();

  auto* local_button = MakeButton(
      "填入本机 127.0.0.1", cocos2d::Size(230.0f, 50.0f), kKeyColor, [this] {
        address_ = "127.0.0.1";
        RefreshInputs();
      });
  local_button->setPosition(cocos2d::Vec2(976.0f, 418.0f));
  addChild(local_button);

  auto* local_tip =
      MakeLabel("房主或服务器就在这台电脑上时用", 14.0f, kDimText, 230.0f);
  local_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  local_tip->setPosition(976.0f, 410.0f);
  addChild(local_tip);

  auto* join_button =
      MakeButton("加入", cocos2d::Size(230.0f, 64.0f),
                 cocos2d::Color3B(52, 82, 120), [this] { JoinRoom(); });
  join_button->setPosition(cocos2d::Vec2(976.0f, 162.0f));
  addChild(join_button);

  // ---- 底部 ----
  error_label_ = MakeLabel("", 20.0f, kErrorText, 900.0f);
  error_label_->setPosition(280.0f, 78.0f);
  addChild(error_label_);

  auto* back = MakeButton(
      "返回", cocos2d::Size(180.0f, 64.0f), cocos2d::Color3B(84, 76, 66), [] {
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  back->setPosition(cocos2d::Vec2(60.0f, 60.0f));
  addChild(back);

  // 键盘输入：主键盘和小键盘的数字、点、退格、回车；Tab 换一个框。
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                  cocos2d::Event* /*event*/) {
    using KeyCode = cocos2d::EventKeyboard::KeyCode;
    if (code >= KeyCode::KEY_0 && code <= KeyCode::KEY_9) {
      const int digit =
          static_cast<int>(code) - static_cast<int>(KeyCode::KEY_0);
      AppendCharacter(static_cast<char>('0' + digit));
    } else if (code == KeyCode::KEY_PERIOD) {
      AppendCharacter('.');
    } else if (code == KeyCode::KEY_BACKSPACE) {
      DeleteLastCharacter();
    } else if (code == KeyCode::KEY_TAB) {
      FocusRoomCode(!typing_room_code_);
    } else if (code == KeyCode::KEY_ENTER || code == KeyCode::KEY_KP_ENTER) {
      JoinRoom();
    }
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);

  // 预先填好本机地址的前三段：同一个局域网里通常只有最后一段不同。
  const std::vector<std::string> addresses = LocalIpv4Addresses();
  if (!addresses.empty()) {
    const std::size_t last_dot = addresses.front().rfind('.');
    if (last_dot != std::string::npos) {
      address_ = addresses.front().substr(0, last_dot + 1);
    }
  }
  RefreshInputs();
  return true;
}

void OnlineMenuScene::BuildKeypad() {
  // 四行三列：1 2 3 / 4 5 6 / 7 8 9 / . 0 删除
  const char keys[] = "123456789.0<";
  const cocos2d::Size key_size(92.0f, 50.0f);
  for (int i = 0; i < 12; ++i) {
    const char key = keys[i];
    const int row = i / 3;
    const int column = i % 3;
    const std::string text = key == '<' ? "删除" : std::string(1, key);
    auto* button = MakeButton(text, key_size, kKeyColor, [this, key] {
      if (key == '<') {
        DeleteLastCharacter();
      } else {
        AppendCharacter(key);
      }
    });
    button->setPosition(
        cocos2d::Vec2(664.0f + static_cast<float>(column) * 104.0f,
                      354.0f - static_cast<float>(row) * 58.0f));
    addChild(button);
  }
}

void OnlineMenuScene::AppendCharacter(char character) {
  const bool is_digit = character >= '0' && character <= '9';
  if (typing_room_code_) {
    if (!is_digit ||
        room_code_.size() >= static_cast<std::size_t>(kRoomCodeLength)) {
      return;
    }
    room_code_ += character;
  } else {
    if ((!is_digit && character != '.') ||
        address_.size() >= kMaxAddressLength) {
      return;
    }
    address_ += character;
  }
  RefreshInputs();
}

void OnlineMenuScene::DeleteLastCharacter() {
  std::string& text = typing_room_code_ ? room_code_ : address_;
  if (!text.empty()) {
    text.pop_back();
    RefreshInputs();
  }
}

void OnlineMenuScene::FocusRoomCode(bool room_code) {
  typing_room_code_ = room_code;
  RefreshInputs();
}

void OnlineMenuScene::RefreshInputs() {
  // 末尾的下划线当作光标，只画在正在输入的那个框里。
  address_label_->setString(address_ + (typing_room_code_ ? "" : "_"));
  room_code_label_->setString(room_code_ + (typing_room_code_ ? "_" : ""));
  address_frame_->setVisible(!typing_room_code_);
  room_code_frame_->setVisible(typing_room_code_);
}

void OnlineMenuScene::ShowError(const std::string& text) {
  error_label_->setString(text);
}

void OnlineMenuScene::HostRoom() {
  OnlineContext context;
  try {
    // 端口被占用等情况会抛出 NetworkError，what() 是给玩家看的中文说明。
    std::unique_ptr<ChannelListener> listener(new TcpListener(kDefaultPort));
    context.session = OnlineSession::CreateHost(
        std::move(listener), CreateHostedBattle, kDefaultCoopEncounterId);
  } catch (const NetworkError& error) {
    ShowError(std::string("创建房间失败：") + error.what());
    return;
  }
  context.address_text = "把这个地址告诉队友：" + LocalAddressText() +
                         "    端口 " + std::to_string(kDefaultPort);
  cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(context));
}

void OnlineMenuScene::JoinRoom() {
  if (address_.empty()) {
    ShowError("请先输入房主或服务器的地址");
    return;
  }
  if (!room_code_.empty() &&
      room_code_.size() != static_cast<std::size_t>(kRoomCodeLength)) {
    ShowError("房间号是 " + std::to_string(kRoomCodeLength) +
              " 位数字；也可以空着，让服务器新开一间");
    return;
  }
  OnlineContext context;
  try {
    // 最多等 3 秒，期间界面不会刷新。
    context.session = OnlineSession::CreateGuest(
        TcpChannel::ConnectWithRetry(address_, kDefaultPort), room_code_);
  } catch (const NetworkError& error) {
    ShowError(std::string("加入失败：") + error.what());
    return;
  }
  context.remote_address = address_;
  cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(context));
}

}  // namespace deckbuilder
