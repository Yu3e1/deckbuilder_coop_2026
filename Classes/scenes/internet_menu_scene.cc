#include "scenes/internet_menu_scene.h"

#include <cstddef>
#include <utility>

#include "net/message.h"
#include "net/server_address.h"
#include "net/socket.h"
#include "net/tcp_channel.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/online_context.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kKeyColor(66, 59, 52);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kErrorText(255, 110, 110);
const cocos2d::Color3B kStatusText(232, 196, 110);
// 握手发出去以后最多等服务器这么久。
constexpr float kAnswerTimeoutSeconds = 6.0f;

// 这一次用哪个服务器地址：资源文件夹里有换地址的小文件就看它，否则用
// 写在程序里的。
std::string OnlineServerAddress() {
  cocos2d::FileUtils* files = cocos2d::FileUtils::getInstance();
  std::string text;
  if (files->isFileExist(kServerAddressFileName)) {
    text = files->getStringFromFile(kServerAddressFileName);
  }
  return ChooseServerAddress(text);
}

}  // namespace

bool InternetMenuScene::init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  addChild(MakeBackdrop());

  auto* title = MakeLabel("在线联机", 40.0f);
  title->setPosition(60.0f, 640.0f);
  addChild(title);

  auto* tip = MakeLabel(
      "不用填地址，不在同一个网络也能玩：一个人创建房间，把房间号告诉朋友，"
      "朋友输入房间号加入。一场 2 到 " +
          std::to_string(kMaxPlayers) + " 人。",
      18.0f, kDimText);
  tip->setPosition(60.0f, 600.0f);
  addChild(tip);

  // ---- 左边：创建房间 ----
  cocos2d::ui::Layout* create_panel =
      MakePanel(cocos2d::Size(540.0f, 420.0f), kPanelColor);
  create_panel->setPosition(cocos2d::Vec2(60.0f, 150.0f));
  addChild(create_panel);

  auto* create_title = MakeLabel("创建房间", 28.0f);
  create_title->setPosition(24.0f, 360.0f);
  create_panel->addChild(create_title);

  auto* create_tip = MakeLabel(
      "新开一间房。进去以后右上角会显示 " +
          std::to_string(kRoomCodeLength) +
          " 位房间号，\n把它告诉朋友，等他们加入。\n连你在内最多 " +
          std::to_string(kMaxPlayers) + " 人。",
      18.0f, kDimText, 490.0f);
  create_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  create_tip->setPosition(24.0f, 340.0f);
  create_panel->addChild(create_tip);

  auto* create_button =
      MakeButton("创建房间", cocos2d::Size(300.0f, 64.0f),
                 cocos2d::Color3B(74, 118, 80), [this] { CreateRoom(); });
  create_button->setPosition(cocos2d::Vec2(24.0f, 30.0f));
  create_panel->addChild(create_button);

  // ---- 右边：加入房间 ----
  cocos2d::ui::Layout* join_panel =
      MakePanel(cocos2d::Size(580.0f, 420.0f), kPanelColor);
  join_panel->setPosition(cocos2d::Vec2(640.0f, 150.0f));
  addChild(join_panel);

  auto* join_title = MakeLabel("加入房间", 28.0f);
  join_title->setPosition(664.0f, 510.0f);
  addChild(join_title);

  auto* join_tip = MakeLabel("输入朋友给的 " + std::to_string(kRoomCodeLength) +
                                 " 位房间号（键盘或下面的按钮）：",
                             18.0f, kDimText);
  join_tip->setPosition(664.0f, 478.0f);
  addChild(join_tip);

  cocos2d::Node* rim = nullptr;
  cocos2d::ui::Layout* code_box =
      MakeInputBox(cocos2d::Size(300.0f, 50.0f), &rim);
  code_box->setPosition(cocos2d::Vec2(664.0f, 418.0f));
  addChild(code_box);
  // 字号比标题小一点，用楷体：毛笔字体的数字不好认。
  code_label_ = MakeLabel("", 25.0f);
  code_label_->setPosition(12.0f, 8.0f);
  code_box->addChild(code_label_);

  auto* code_tip = MakeLabel(
      "房间号在创建房间的人的屏幕右上角。", 14.0f, kDimText, 230.0f);
  code_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  code_tip->setPosition(976.0f, 462.0f);
  addChild(code_tip);

  BuildKeypad();

  auto* join_button =
      MakeButton("加入房间", cocos2d::Size(230.0f, 64.0f),
                 cocos2d::Color3B(52, 82, 120), [this] { JoinRoom(); });
  join_button->setPosition(cocos2d::Vec2(976.0f, 180.0f));
  addChild(join_button);

  // ---- 底部 ----
  message_label_ = MakeLabel("", 20.0f, kErrorText, 900.0f);
  message_label_->setPosition(280.0f, 78.0f);
  addChild(message_label_);

  auto* back = MakeButton(
      "返回", cocos2d::Size(180.0f, 64.0f), cocos2d::Color3B(84, 76, 66), [] {
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  back->setPosition(cocos2d::Vec2(60.0f, 60.0f));
  addChild(back);

  // 键盘输入：主键盘的数字、退格、回车。
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                  cocos2d::Event* /*event*/) {
    using KeyCode = cocos2d::EventKeyboard::KeyCode;
    if (code >= KeyCode::KEY_0 && code <= KeyCode::KEY_9) {
      const int digit =
          static_cast<int>(code) - static_cast<int>(KeyCode::KEY_0);
      AppendDigit(static_cast<char>('0' + digit));
    } else if (code == KeyCode::KEY_BACKSPACE) {
      DeleteLastDigit();
    } else if (code == KeyCode::KEY_ENTER || code == KeyCode::KEY_KP_ENTER) {
      JoinRoom();
    }
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);

  RefreshCode();
  scheduleUpdate();
  return true;
}

void InternetMenuScene::update(float delta) {
  if (pending_ == nullptr) {
    return;
  }
  pending_->Update();
  if (!pending_->refusal().empty()) {
    // 服务器说了为什么进不去（没有这个房间、满了、正在打）。
    const std::string reason = pending_->refusal();
    pending_.reset();
    ShowError("进不去：" + reason);
    return;
  }
  if (pending_->state() == SessionState::kLobby) {
    OnlineContext context;
    context.session = std::move(pending_);
    context.internet = true;
    pending_.reset();
    cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(context));
    return;
  }
  if (pending_->state() == SessionState::kDisconnected) {
    pending_.reset();
    ShowError("和服务器的连接断开了，请再试一次");
    return;
  }
  waited_ += delta;
  if (waited_ > kAnswerTimeoutSeconds) {
    pending_.reset();
    ShowError("服务器没有回应，请过一会儿再试");
  }
}

void InternetMenuScene::BuildKeypad() {
  // 四行三列：1 2 3 / 4 5 6 / 7 8 9 / 清空 0 删除
  const char keys[] = "123456789C0<";
  const cocos2d::Size key_size(92.0f, 50.0f);
  for (int i = 0; i < 12; ++i) {
    const char key = keys[i];
    const int row = i / 3;
    const int column = i % 3;
    std::string text(1, key);
    if (key == 'C') {
      text = "清空";
    } else if (key == '<') {
      text = "删除";
    }
    auto* button = MakeButton(text, key_size, kKeyColor, [this, key] {
      if (key == 'C') {
        room_code_.clear();
        RefreshCode();
      } else if (key == '<') {
        DeleteLastDigit();
      } else {
        AppendDigit(key);
      }
    });
    button->setPosition(
        cocos2d::Vec2(664.0f + static_cast<float>(column) * 104.0f,
                      354.0f - static_cast<float>(row) * 58.0f));
    addChild(button);
  }
}

void InternetMenuScene::AppendDigit(char digit) {
  if (room_code_.size() >= static_cast<std::size_t>(kRoomCodeLength)) {
    return;
  }
  room_code_ += digit;
  RefreshCode();
}

void InternetMenuScene::DeleteLastDigit() {
  if (!room_code_.empty()) {
    room_code_.pop_back();
    RefreshCode();
  }
}

void InternetMenuScene::RefreshCode() {
  // 末尾的下划线当作光标。
  code_label_->setString(room_code_ + "_");
}

void InternetMenuScene::ShowError(const std::string& text) {
  message_label_->setColor(kErrorText);
  message_label_->setString(text);
}

void InternetMenuScene::ShowStatus(const std::string& text) {
  message_label_->setColor(kStatusText);
  message_label_->setString(text);
}

void InternetMenuScene::CreateRoom() { Connect("", false); }

void InternetMenuScene::JoinRoom() {
  if (room_code_.size() != static_cast<std::size_t>(kRoomCodeLength)) {
    ShowError("请先输入 " + std::to_string(kRoomCodeLength) +
              " 位房间号；想新开一间就点左边的「创建房间」");
    return;
  }
  Connect(room_code_, true);
}

void InternetMenuScene::Connect(const std::string& room_code, bool join_only) {
  if (pending_ != nullptr) {
    return;  // 上一次点的还在等答复
  }
  try {
    // 最多等 3 秒，期间界面不会刷新。提示里不带服务器的地址。
    pending_ = OnlineSession::CreateGuest(
        TcpChannel::ConnectWithRetry(OnlineServerAddress(), kDefaultPort), room_code,
        join_only);
  } catch (const NetworkError& /*error*/) {
    ShowError("连不上服务器，请检查网络后再试");
    return;
  }
  waited_ = 0.0f;
  ShowStatus("正在进入房间……");
}

}  // namespace deckbuilder
