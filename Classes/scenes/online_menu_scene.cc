#include "scenes/online_menu_scene.h"

#include "base/CCAsyncTaskPool.h"

#include <cstddef>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "net/message.h"
#include "net/online_session.h"
#include "net/server_address.h"
#include "net/socket.h"
#include "scenes/internet_menu_scene.h"
#include "net/tcp_channel.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/online_context.h"
#include "ui/room_code.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

// IPv4 地址最长 15 个字符，例如 192.168.100.100。
constexpr std::size_t kMaxAddressLength = 15;

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kKeyColor(66, 59, 52);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kErrorText(255, 110, 110);

const cocos2d::Color3B kGold(232, 196, 110);
using Clock = std::chrono::steady_clock;
constexpr auto kDialTimeout = std::chrono::seconds(8);
constexpr auto kAnswerTimeout = std::chrono::seconds(6);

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
  return InitMenu(false);
}

OnlineMenuScene* OnlineMenuScene::ReturnToServer(const std::string& address) {
  auto* scene = new (std::nothrow) OnlineMenuScene();
  if (scene) {
    scene->address_ = address;
    if (scene->InitMenu(true)) {
      scene->autorelease();
      return scene;
    }
    delete scene;
  }
  return nullptr;
}

bool OnlineMenuScene::InitMenu(bool internet) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  addChild(MakeBackdrop());

  internet_ = internet;
  typing_room_code_ = internet;
  bool invalid_config = false;
  if (internet && address_.empty()) {
    auto* files = cocos2d::FileUtils::getInstance();
    address_ = BuiltInServerAddress();
    if (files->isFileExist(kServerAddressFileName)) {
      address_ = ParseServerAddress(files->getStringFromFile(kServerAddressFileName));
      invalid_config = address_.empty();
    }
    replace_address_ = true;
  } else if (!internet) {
    local_addresses_ = LocalIpv4Addresses();
  }

  options_ = cocos2d::Node::create();
  addChild(options_);
  BuildConnectionOptions();
  if (internet_) BuildQuickMenu();

  // ---- 底部 ----
  error_label_ = MakeLabel("", 20.0f, kErrorText, 728.0f);
  error_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  error_label_->setPosition(280.0f, 92.0f);
  addChild(error_label_);

  auto* back = MakeButton(
      "返回", cocos2d::Size(180.0f, 64.0f), cocos2d::Color3B(84, 76, 66),
      [this] { Back(); });
  back->setPosition(cocos2d::Vec2(60.0f, 60.0f));
  addChild(back);
  back_ = back;
  auto* retry = MakeButton("重试", cocos2d::Size(174, 58),
                           cocos2d::Color3B(62, 106, 86), [this] {
    if (!Busy() && retry_->isVisible()) Connect(join_only_, requested_code_, public_request_);
  });
  retry->setPosition(cocos2d::Vec2(1046, 62));
  retry->setVisible(false);
  addChild(retry);
  retry_ = retry;
  BuildWaitingBar();

  // 键盘输入：主键盘和小键盘的数字、点、退格、回车；Tab 换一个框。
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                  cocos2d::Event* /*event*/) {
    using KeyCode = cocos2d::EventKeyboard::KeyCode;
    if (directory_ && directory_->isVisible() && code != KeyCode::KEY_ESCAPE) return;
    if (code == KeyCode::KEY_LEFT_CTRL || code == KeyCode::KEY_RIGHT_CTRL) {
      control_down_ = true;
    } else if (code == KeyCode::KEY_ESCAPE) {
      Back();
    } else if (code == KeyCode::KEY_V && control_down_ && typing_room_code_) {
      PasteDigits();
    } else if (code >= KeyCode::KEY_0 && code <= KeyCode::KEY_9) {
      const int digit =
          static_cast<int>(code) - static_cast<int>(KeyCode::KEY_0);
      AppendCharacter(static_cast<char>('0' + digit));
    } else if (code == KeyCode::KEY_PERIOD) {
      AppendCharacter('.');
    } else if (code == KeyCode::KEY_BACKSPACE) {
      DeleteLastCharacter();
    } else if (code == KeyCode::KEY_TAB && !QuickMenu()) {
      FocusRoomCode(!typing_room_code_);
    } else if (code == KeyCode::KEY_ENTER || code == KeyCode::KEY_KP_ENTER) {
      JoinRoom();
    }
  };
  keyboard->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode code,
                                   cocos2d::Event*) {
    using KeyCode = cocos2d::EventKeyboard::KeyCode;
    if (code == KeyCode::KEY_LEFT_CTRL || code == KeyCode::KEY_RIGHT_CTRL)
      control_down_ = false;
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);

  ShowQuickMenu(internet_ && !invalid_config);
  if (invalid_config) {
    ShowError("Resources/server.txt 无有效地址。请填服务器 IPv4 或点击「恢复内置地址」。");
  }
  scheduleUpdate();
  return true;
}

void OnlineMenuScene::BuildConnectionOptions() {
  const bool internet = internet_;
  auto* title = MakeLabel(internet ? "更多设置" : "局域网联机", 40.0f);
  title->setPosition(60.0f, 640.0f);
  options_->addChild(title);
  auto* version = MakeLabel(NetworkVersion() + "    TCP " +
                            std::to_string(kDefaultPort), 20.0f, kGold);
  version->setPosition(332.0f, 650.0f);
  options_->addChild(version);
  auto* change = MakeButton(internet ? "返回快速联机" : "切到在线联机",
      cocos2d::Size(200, 54), kKeyColor, [this] {
        if (Busy()) return;
        if (internet_) {
          ShowQuickMenu(true);
        } else {
          cocos2d::Director::getInstance()->replaceScene(InternetMenuScene::create());
        }
      });
  change->setPosition(cocos2d::Vec2(1020, 628));
  options_->addChild(change);

  auto* tip = MakeLabel(internet
      ? "使用自己的服务器时，全员填写同一地址。点「恢复内置地址」可以切回默认服务器。"
      : "同一局域网或可互访的虚拟网络可直连。房主建房，队友填房主的地址，房间号留空。",
      18.0f, kDimText);
  tip->setPosition(60.0f, 600.0f);
  options_->addChild(tip);

  // ---- 左边：创建房间 ----
  cocos2d::ui::Layout* host_panel =
      MakePanel(cocos2d::Size(540.0f, 420.0f), kPanelColor);
  host_panel->setPosition(cocos2d::Vec2(60.0f, 150.0f));
  options_->addChild(host_panel);

  auto* host_title = MakeLabel(internet ? "服务器建房" : "我来当房主", 28.0f);
  host_title->setPosition(24.0f, 360.0f);
  host_panel->addChild(host_title);

  auto* host_tip = MakeLabel(internet
      ? "1. 双方核对右侧服务器地址，协议号须相同。\n"
        "2. 一人点「创建房间」，把四位房间号发给队友。\n"
        "3. 队友填房间号，点「加入房间」。\n\n"
        "自建服请先启动 DeckbuilderServer.exe。\n"
        "点右侧地址可更改，重进菜单后恢复默认。\n"
        "仅在使用指定存档房时，先填号再点「按号开房」。"
      : "1. 选择和队友在同一网络的本机地址。\n"
        "2. 点「创建房间」，把地址发给队友。\n"
        "3. 队友填你的地址，点「加入房间」。\n\n"
        "无需启动服务器。校园网或访客 Wi-Fi 可能限制互访。",
      18.0f, kDimText, 492.0f);
  host_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  host_tip->setPosition(24.0f, 337.0f);
  host_panel->addChild(host_tip);

  if (!internet) {
    local_label_ = MakeLabel("", 20.0f, kGold);
    local_label_->setPosition(24, 138);
    host_panel->addChild(local_label_);
    ShowLocalAddress();
    if (local_addresses_.size() > 1) {
      auto* next = MakeButton("换个地址", cocos2d::Size(148, 50), kKeyColor, [this] {
        if (Busy()) return;
        local_index_ = (local_index_ + 1) % local_addresses_.size();
        ShowLocalAddress();
      });
      next->setPosition(cocos2d::Vec2(366, 125));
      host_panel->addChild(next);
    }
  } else {
    auto* named = MakeButton("按号开房", cocos2d::Size(174, 64), kKeyColor, [this] {
      if (Busy()) return;
      if (room_code_.empty() || !IsValidRoomCode(room_code_)) {
        ShowError("指定存档房需要四位房间号。普通开房请点「创建房间」。");
        return;
      }
      Connect(false, room_code_);
    });
    named->setPosition(cocos2d::Vec2(342, 30));
    host_panel->addChild(named);
  }
  auto* host_button = MakeButton("创建房间", cocos2d::Size(300, 64),
      cocos2d::Color3B(74, 118, 80), [this] {
        if (Busy()) return;
        if (internet_) Connect(false, "");
        else HostRoom();
      });
  host_button->setPosition(cocos2d::Vec2(24, 30));
  host_panel->addChild(host_button);

  // ---- 右边：加入房间 ----
  cocos2d::ui::Layout* join_panel =
      MakePanel(cocos2d::Size(580.0f, 420.0f), kPanelColor);
  join_panel->setPosition(cocos2d::Vec2(640.0f, 150.0f));
  options_->addChild(join_panel);

  auto* join_title = MakeLabel(internet ? "选择服务器 / 加入房间" : "加入房间", 28.0f);
  join_title->setPosition(664.0f, 510.0f);
  options_->addChild(join_title);

  auto* join_tip = MakeLabel(internet ? "服务器 IPv4 地址（点地址框重新输入）"
                                    : "房主 IPv4 地址（不同电脑请勿填 127.0.0.1）",
                             18.0f, kDimText);
  join_tip->setPosition(664.0f, 478.0f);
  options_->addChild(join_tip);

  cocos2d::ui::Layout* address_box =
      MakeInputBox(cocos2d::Size(300.0f, 50.0f), &address_frame_);
  address_box->setPosition(cocos2d::Vec2(664.0f, 418.0f));
  AddPressFeedback(address_box);
  address_box->setTouchEnabled(true);
  address_box->addClickEventListener(
      [this](cocos2d::Ref* /*sender*/) { FocusRoomCode(false); });
  options_->addChild(address_box);
  // 字号比标题小一点，用楷体：毛笔字体的数字不好认。
  address_label_ = MakeLabel("", 25.0f);
  address_label_->setPosition(12.0f, 8.0f);
  address_box->addChild(address_label_);

  // 房间号：只有连服务器时有用，所以放在右边一列，不挡着地址。
  auto* code_title = MakeLabel(internet ? "房间号" : "房间号（直连留空）", 18.0f, kDimText);
  code_title->setPosition(976.0f, 346.0f);
  options_->addChild(code_title);
  cocos2d::ui::Layout* code_box =
      MakeInputBox(cocos2d::Size(230.0f, 50.0f), &room_code_frame_);
  code_box->setPosition(cocos2d::Vec2(976.0f, 290.0f));
  AddPressFeedback(code_box);
  code_box->setTouchEnabled(true);
  code_box->addClickEventListener(
      [this](cocos2d::Ref* /*sender*/) { FocusRoomCode(true); });
  options_->addChild(code_box);
  room_code_label_ = MakeLabel("", 25.0f);
  room_code_label_->setPosition(12.0f, 8.0f);
  code_box->addChild(room_code_label_);
  auto* code_tip = MakeLabel(internet ? "向创建房间的人索取四位号码。"
                                      : "仅加入独立服务器的已有房间时填写。",
                             14.0f, kDimText, 230.0f);
  code_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  code_tip->setPosition(976.0f, 284.0f);
  options_->addChild(code_tip);

  BuildKeypad(options_, false);

  auto* local_button = MakeButton(
      internet ? "恢复内置地址" : "同机测试", cocos2d::Size(230, 50), kKeyColor, [this] {
        if (Busy()) return;
        address_ = internet_ ? BuiltInServerAddress() : "127.0.0.1";
        replace_address_ = true;
        FocusRoomCode(internet_);
      });
  local_button->setPosition(cocos2d::Vec2(976, 418));
  options_->addChild(local_button);

  auto* clear = MakeButton("清空当前输入", cocos2d::Size(230, 40), kKeyColor, [this] {
    if (Busy()) return;
    if (typing_room_code_) paste_error_.clear();
    (typing_room_code_ ? room_code_ : address_).clear();
    RefreshInputs();
  });
  clear->setPosition(cocos2d::Vec2(976, 372));
  options_->addChild(clear);

  auto* join_button = MakeButton("加入房间", cocos2d::Size(230, 64),
      cocos2d::Color3B(52, 82, 120), [this] { JoinRoom(); });
  join_button->setPosition(cocos2d::Vec2(976, 162));
  options_->addChild(join_button);
}

bool OnlineMenuScene::QuickMenu() const {
  return quick_ && quick_->isVisible();
}

void OnlineMenuScene::BuildWaitingBar() {
  using namespace cocos2d;
  // 等待时保留当前画面和四位号码，遮住可点区域，避免重复开房。
  auto* bar = ui::Layout::create();
  bar->setContentSize(Size(1280, 720));
  bar->setTouchEnabled(true);
  bar->setSwallowTouches(true);
  bar->setVisible(false);
  addChild(bar, 5);
  waiting_bar_ = bar;
  countdown_ = MakeLabel("", 18, kGold);
  countdown_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  countdown_->setPosition(1220, 92);
  bar->addChild(countdown_);
  auto* cancel = MakeButton("取消连接", Size(180, 64), Color3B(84, 76, 66),
                           [this] { Back(); });
  cancel->setPosition(Vec2(60, 60));
  bar->addChild(cancel);
  for (int i = 0; i < 3; ++i) {
    auto* dot = LayerColor::create(Color4B(232, 196, 110, 80), 6, 6);
    dot->setIgnoreAnchorPointForPosition(false);
    dot->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    dot->setPosition(276.0f + i * 15.0f, 92);
    dot->setRotation(45);
    bar->addChild(dot);
    auto* pulse = Sequence::create(DelayTime::create(i * 0.13f),
                                   FadeTo::create(0.28f, 240),
                                   FadeTo::create(0.46f, 80),
                                   DelayTime::create((2 - i) * 0.13f), nullptr);
    dot->runAction(RepeatForever::create(pulse));
  }
}

void OnlineMenuScene::ShowWaiting(bool waiting) {
  waiting_bar_->setVisible(waiting);
  if (waiting) retry_->setVisible(false);
  shown_seconds_ = -1;
  countdown_->setString("");
  back_->setVisible(!waiting);
  error_label_->setPositionX(waiting ? 332.0f : 280.0f);
}

void OnlineMenuScene::Back() {
  if (opening_) return;
  if (directory_ && directory_->isVisible()) {
    ShowDirectory(false);
    return;
  }
  if (Busy()) {
    connecting_.Cancel();
    pending_.reset();
    ShowWaiting(false);
    RefreshInputs();
    error_label_->setString("已取消连接，可以重新尝试。");
    return;
  }
  if (internet_ && !QuickMenu() && IsServerHost(address_)) {
    ShowQuickMenu(true);
  } else {
    cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
  }
}

void OnlineMenuScene::ShowQuickMenu(bool quick) {
  if (Busy()) return;
  if (quick && !IsServerHost(address_)) {
    ShowError("请先输入完整地址，或点「恢复内置地址」。");
    return;
  }
  if (quick_) quick_->setVisible(quick);
  if (quick) CheckServer();
  else browser_.Cancel();
  options_->setVisible(!quick);
  typing_room_code_ = quick;
  if (!quick && internet_) replace_address_ = true;
  RefreshInputs();
}

void OnlineMenuScene::PasteDigits() {
  if (Busy()) return;
  const RoomInvite invite = PasteRoomInvite();
  const auto error = invite.PasteError(internet_, address_ == BuiltInServerAddress());
  if (!error.empty()) {
    // 保留已输入的数字，下一次输入可直接换号。
    replace_code_ = true;
    RefreshInputs();
    paste_error_ = error;
    ShowError(error);
    return;
  }
  paste_error_.clear();
  room_code_ = invite.code;
  replace_code_ = true;
  RefreshInputs();
  if (invite.source == RoomInvite::Source::kCustomServer) {
    error_label_->setString("已填入 " + room_code_ + "，请核对自选服务器地址，再按回车加入。");
  } else if (QuickMenu() && address_ != "127.0.0.1") {
    error_label_->setString("已填入 " + room_code_ + "，按回车加入。也可直接输入新房号。");
  }
}

void OnlineMenuScene::BuildKeypad(cocos2d::Node* parent, bool digits_only) {
  // 四行三列：1 2 3 / 4 5 6 / 7 8 9 / . 0 删除
  const char* keys = digits_only ? "123456789C0<" : "123456789.0<";
  const cocos2d::Size key_size(92.0f, 50.0f);
  for (int i = 0; i < 12; ++i) {
    const char key = keys[i];
    const int row = i / 3;
    const int column = i % 3;
    const std::string text = key == '<' ? "删除" :
                             key == 'C' ? "清空" : std::string(1, key);
    auto* button = MakeButton(text, key_size, kKeyColor, [this, key] {
      if (Busy()) return;
      if (key == 'C') {
        paste_error_.clear();
        room_code_.clear();
        RefreshInputs();
      } else if (key == '<') {
        DeleteLastCharacter();
      } else {
        AppendCharacter(key);
      }
    });
    button->setPosition(
        cocos2d::Vec2(664.0f + static_cast<float>(column) * 104.0f,
                      354.0f - static_cast<float>(row) * 58.0f));
    parent->addChild(button);
  }
}

void OnlineMenuScene::AppendCharacter(char character) {
  if (Busy()) return;
  const bool is_digit = character >= '0' && character <= '9';
  if (typing_room_code_) {
    if (!is_digit) return;
    paste_error_.clear();
    if (replace_code_) room_code_.clear();
    replace_code_ = false;
    if (room_code_.size() >= static_cast<std::size_t>(kRoomCodeLength)) return;
    room_code_ += character;
  } else {
    if (replace_address_) {
      address_.clear();
      replace_address_ = false;
    }
    if ((!is_digit && character != '.') ||
        address_.size() >= kMaxAddressLength) {
      return;
    }
    address_ += character;
  }
  RefreshInputs();
}

void OnlineMenuScene::DeleteLastCharacter() {
  if (Busy()) return;
  if (typing_room_code_) {
    replace_code_ = false;
    paste_error_.clear();
  } else {
    replace_address_ = false;
  }
  std::string& text = typing_room_code_ ? room_code_ : address_;
  if (!text.empty()) text.pop_back();
  RefreshInputs();
}

void OnlineMenuScene::FocusRoomCode(bool room_code) {
  if (Busy()) return;
  typing_room_code_ = room_code;
  RefreshInputs();
}

void OnlineMenuScene::RefreshInputs() {
  retry_->setVisible(false);
  if (QuickMenu()) {
    RefreshDigits();
    if (!paste_error_.empty()) ShowError(paste_error_);
    return;
  }
  // 末尾的下划线当作光标，只画在正在输入的那个框里。
  address_label_->setString(address_ + (typing_room_code_ ? "" : "_"));
  room_code_label_->setString(room_code_ + (typing_room_code_ ? "_" : ""));
  address_label_->setScale(1.0f);
  FitLabelWidth(address_label_, 276.0f);
  error_label_->setColor(kGold);
  error_label_->setString(address_ == "127.0.0.1"
      ? "127.0.0.1 只连本机。另一台电脑请填写房主或服务器在共同网络中的地址。"
      : (typing_room_code_ ? "正在输入房间号。点上方地址框可切换服务器。"
                           : "请输入完整 IPv4 地址。可用 Tab 键切换输入框。"));
  address_frame_->setVisible(!typing_room_code_);
  room_code_frame_->setVisible(typing_room_code_);
}

void OnlineMenuScene::ShowError(const std::string& text) {
  retry_->setVisible(false);
  error_label_->setColor(kErrorText);
  error_label_->setString(text);
}

void OnlineMenuScene::ConnectionFailed(const RoomProblem& problem) {
  connecting_.Cancel();
  pending_.reset();
  ShowWaiting(false);
  replace_code_ = join_only_;
  ShowError(problem.text);
  retry_->setVisible(problem.retry);
  // 失败后更新入口的服务器状态，保留原房号和重试按钮。
  if (internet_ && QuickMenu() &&
      browser_.status() != RoomBrowser::Status::kChecking) CheckServer();
}

void OnlineMenuScene::HostRoom() {
  OnlineContext context;
  try {
    // 端口被占用等情况会抛出 NetworkError，what() 是给玩家看的中文说明。
    std::unique_ptr<ChannelListener> listener(new TcpListener(kDefaultPort));
    context.session = OnlineSession::CreateHost(
        std::move(listener), CreateHostedBattle, kDefaultCoopEncounterId);
  } catch (const NetworkError& error) {
    ShowError(std::string(error.what()) + "。请检查本机是否已经开房或启动了独立服务器。");
    return;
  }
  context.address_text = local_addresses_.empty()
      ? "未检测到局域网地址，请先检查网络"
      : "直连地址 " + local_addresses_[local_index_] + "    房间号留空";
  cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(context));
}

void OnlineMenuScene::ShowLocalAddress() {
  if (local_addresses_.empty()) {
    local_label_->setString("没有找到局域网地址，请检查网络。");
  } else {
    local_label_->setString("本机 " + local_addresses_[local_index_] + "  (" +
        std::to_string(local_index_ + 1) + "/" +
        std::to_string(local_addresses_.size()) + ")");
  }
  local_label_->setScale(1.0f);
  FitLabelWidth(local_label_, 330);
}

bool OnlineMenuScene::Busy() const {
  return opening_ || connecting_.busy() || pending_ != nullptr;
}

void OnlineMenuScene::JoinRoom() {
  if (Busy()) return;
  if (!paste_error_.empty()) {
    ShowError(paste_error_);
    return;
  }
  if ((internet_ && room_code_.empty()) || !IsValidRoomCode(room_code_)) {
    ShowError(internet_ ? "请先输入朋友发来的四位房间号。"
                        : "直连房主请留空房间号。加入独立服务器的已有房间请填四位号码。");
    return;
  }
  Connect(!room_code_.empty(), room_code_);
}

void OnlineMenuScene::Connect(bool join_only, const std::string& code,
                              bool public_room) {
  if (Busy()) return;
  if (!paste_error_.empty() && (join_only || !internet_ || !code.empty())) {
    ShowError(paste_error_);
    return;
  }
  const bool valid_address = internet_ ? IsServerHost(address_) : IsGameIpv4(address_);
  if (!valid_address) {
    ShowError("地址有误。请输入四段 0 到 255 的数字，例如 192.168.1.23，不用填端口。");
    return;
  }
  public_request_ = public_room;
  deadline_ = Clock::now() + kDialTimeout;
  requested_code_ = code;
  join_only_ = join_only;
  error_label_->setColor(kGold);
  ShowWaiting(true);
  error_label_->setString(join_only ? "正在加入房间 " + code
                                    : (internet_ ? "正在创建房间" : "正在连接房主"));
  const std::string address = address_;
  try {
    auto work = connecting_.Start([address, public_room] {
      return TcpChannel::ConnectWithRetry(address, kDefaultPort, public_room);
    });
    using Pool = cocos2d::AsyncTaskPool;
    Pool::getInstance()->enqueue(Pool::TaskType::TASK_NETWORK, std::move(work));
  } catch (const std::system_error&) {
    ConnectionFailed({"无法启动连接任务，请关闭多余的游戏窗口后重试。", true});
  }
}

void OnlineMenuScene::update(float /*delta*/) {
  if (opening_) return;
  if (internet_ && browser_.Poll(Clock::now())) {
    UpdateServerLabel();
    redraw_directory_ = true;
  }
  if (redraw_directory_ && directory_ && directory_->isVisible()) {
    DrawDirectory();
  }
  if (!Busy()) return;
  const auto left = deadline_ - Clock::now();
  const int seconds = left <= Clock::duration::zero() ? 0 :
      static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
          left).count() + 999) / 1000;
  if (shown_seconds_ != seconds) {
    shown_seconds_ = seconds;
    countdown_->setString(std::string(connecting_.busy() ? "1/2  连接" : "2/2  核对") +
                          "  ·  " + std::to_string(seconds) + " 秒");
  }
  if (connecting_.busy()) {
    if (!connecting_.ready()) {
      // 域名解析和网络线程排队也可能很慢，界面始终有取消和返回的出口。
      if (Clock::now() >= deadline_)
        ConnectionFailed(RoomProblem::Dial(NetworkError::Kind::kTimeout,
                                           internet_, address_ == BuiltInServerAddress()));
      return;
    }
    try {
      auto wire = connecting_.Take();
      if (!wire || !wire->is_open()) {
        ConnectionFailed({"连接中断，请检查网络后重试。", true});
        return;
      }
      pending_ = OnlineSession::CreateGuest(std::move(wire), requested_code_,
                                            join_only_);
    } catch (const NetworkError& error) {
      ConnectionFailed(RoomProblem::Dial(error.kind(), internet_,
                                         address_ == BuiltInServerAddress()));
      return;
    } catch (const std::exception&) {
      ConnectionFailed({"连接未完成，请重试。", true});
      return;
    }
    deadline_ = Clock::now() + kAnswerTimeout;
    shown_seconds_ = -1;
    error_label_->setString("已连接，正在确认版本和房间");
    return;
  }
  if (!pending_) return;
  pending_->Update();
  if (!pending_->refusal().empty()) {
    const std::string reason = pending_->refusal();
    if (internet_ && join_only_ && reason.find("没有这个房间") != std::string::npos) {
      History().Forget(address_, requested_code_);
      UpdateServerLabel();
    }
    if (public_request_ && reason.find("重连已过期") != std::string::npos) {
      ConnectionFailed({"服务器暂不支持公开房，请用「创建房间」邀请朋友。", false});
    } else {
      ConnectionFailed(RoomProblem::Refused(reason));
    }
  } else if (pending_->state() == SessionState::kLobby) {
    if ((internet_ || !requested_code_.empty()) && !pending_->is_dedicated()) {
      ConnectionFailed({"这是直连房主。请切到局域网联机，清空房间号再加入。", false});
    } else if (!requested_code_.empty() && pending_->room_code() != requested_code_) {
      ConnectionFailed({"返回的房间号不匹配，请核对服务器和房间号。", false});
    } else {
      OnlineContext context;
      context.internet = internet_;
      context.public_room = public_request_;
      if (join_only_) {
        for (const auto& row : browser_.rows()) {
          if (row.code == pending_->room_code()) context.public_room = true;
        }
      }
      context.remote_address = address_;
      opening_ = true;
      if (internet_) History().Remember(address_, pending_->room_code());
      context.session = std::move(pending_);
      cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(context));
      return;
    }
  } else if (pending_->state() == SessionState::kDisconnected) {
    ConnectionFailed({"进房前连接断开。请确认对方仍在线，双方协议一致后再试。", true});
  } else if (Clock::now() >= deadline_) {
    ConnectionFailed({"已连接，但未收到房间信息。请核对服务器和游戏版本后重试。", true});
  }
}

}  // namespace deckbuilder
