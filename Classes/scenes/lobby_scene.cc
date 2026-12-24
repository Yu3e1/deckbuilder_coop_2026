#include "scenes/lobby_scene.h"

#include <cstddef>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "adventure/coop_adventure.h"
#include "core/content/game_content.h"
#include "net/message.h"
#include "net/server_address.h"
#include "scenes/adventure_flow.h"
#include "scenes/battle_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/online_menu_scene.h"
#include "ui/room_code.h"
#include "ui/coop_input.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kOptionColor(58, 52, 46);
const cocos2d::Color3B kSelectedColor(113, 53, 36);
// 「冒险」那个选项没选中时的颜色，和练习战区分开。
const cocos2d::Color3B kAdventureColor(49, 78, 72);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kReadyText(130, 220, 140);
// 位置上角色头像外面那圈边：准备好了是绿的，没准备是泥金色。
const cocos2d::Color3B kReadyRim(92, 138, 96);
const cocos2d::Color3B kWaitingRim(214, 178, 96);
const cocos2d::Color3B kErrorText(255, 110, 110);
const cocos2d::Color3B kEmptySeatColor(36, 33, 30);
const cocos2d::Color3B kGoldText(240, 210, 110);

// 四个位置排成一行。
constexpr float kSeatWidth = kChoiceWidth;
constexpr float kSeatHeight = 120.0f;
constexpr float kSeatGap = 16.0f;

// 位置的称呼。独立服务器上没有房主，按加入的先后叫 1 号位、2 号位……
std::string SeatName(std::size_t seat, bool dedicated) {
  if (seat == 0 && !dedicated) {
    return "房主";
  }
  return std::to_string(seat + 1) + " 号位";
}

// 角色 id 对应的名字。对方可能发来本机没有的 id，这时原样显示。
std::string CharacterName(const std::string& character_id) {
  if (character_id.empty()) {
    return "未选择";
  }
  try {
    return GameContent::Instance().CreateCharacter(character_id)->name();
  } catch (const std::out_of_range&) {
    return character_id;
  }
}

}  // namespace

LobbyScene* LobbyScene::Create(const OnlineContext& context) {
  auto* scene = new (std::nothrow) LobbyScene();
  if (scene != nullptr && scene->InitWithContext(context)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool LobbyScene::InitWithContext(const OnlineContext& context) {
  if (!cocos2d::Scene::init() || context.session == nullptr) {
    return false;
  }
  context_ = context;

  addChild(MakeBackdrop());

  auto* title = MakeLabel("联机房间", 40.0f);
  title->setPosition(60.0f, 650.0f);
  addChild(title);

  dynamic_layer_ = cocos2d::Node::create();
  addChild(dynamic_layer_);

  auto* leave = MakeButton("离开房间", cocos2d::Size(180.0f, 60.0f),
                           cocos2d::Color3B(84, 76, 66), [this] { Leave(); });
  leave->setPosition(cocos2d::Vec2(60.0f, 30.0f));
  addChild(leave);

  Refresh();
  scheduleUpdate();
  return true;
}

void LobbyScene::update(float /*delta*/) {
  if (leaving_) {
    return;
  }
  OnlineSession& session = *context_.session;
  session.Update();
  connection_notice_.Update(this, session, 590, 60);
  connection_notice_.UpdateResponse(this, session, 258, 640);

  if (session.in_adventure()) {
    // 玩的是「冒险」，在场的人都准备好了：一局联机冒险已经开始。
    leaving_ = true;
    EnterCoopAdventure(context_);
    return;
  }
  if (session.state() == SessionState::kInBattle) {
    // 在场的人都准备好了，战斗已经在会话里开始。开场的事件由会话暂存，
    // 战斗界面接上后补发。
    leaving_ = true;
    cocos2d::Director::getInstance()->replaceScene(
        BattleScene::CreateOnline(context_));
    return;
  }
  if (StateSignature() == drawn_signature_) return;
  // 队友选角时，保留按下的按钮，松开后再画最新的房间信息。
  if (session.state() == SessionState::kLobby &&
      session.reconnect_seconds() == 0 &&
      drawn_seat_ == session.local_slot() &&
      SameLobbyChoices(drawn_lobby_, session.lobby(),
                       static_cast<std::size_t>(drawn_seat_)) &&
      PressedControl(dynamic_layer_)) return;
  Refresh();
}

std::string LobbyScene::StateSignature() const {
  const OnlineSession& session = *context_.session;
  // 房间状态直接复用联机消息的编码：所有字段都包含在内。
  std::string signature = EncodeMessage(Message::Lobby(session.lobby()));
  signature += static_cast<char>(session.state());
  signature += static_cast<char>(session.local_slot());
  signature += session.is_dedicated() ? 'S' : 'H';
  signature += session.reconnect_seconds() > 0 ? 'R' : 'C';
  signature += session.room_code();
  signature += session.refusal();
  return signature;
}

std::string LobbyScene::StatusText() const {
  const OnlineSession& session = *context_.session;
  const LobbySlot& me =
      session.lobby().slots[static_cast<std::size_t>(session.local_slot())];
  switch (session.state()) {
    case SessionState::kWaitingForGuest:
      return "等待队友加入……可以先选好角色";
    case SessionState::kConnecting:
      return "正在进入房间……";
    case SessionState::kDisconnected:
      // 对面不让进的时候会先说明原因（房间满了、正在战斗、版本不同）。
      if (!session.refusal().empty()) {
        if (context_.internet && session.refusal().find("重连") != std::string::npos) {
          return "重连已结束。点「离开房间」，再点「再加入」尝试回房。";
        }
        return session.refusal() + "　请点「离开房间」";
      }
      return session.is_dedicated() ? "连接已断开，离开后可从最近房间重新加入"
                                    : "连接已断开，请离开房间后重新加入";
    case SessionState::kLobby:
    case SessionState::kInBattle:
      break;
  }
  if (session.reconnect_seconds() > 0)
    return "暂时无法操作房间。恢复连接后可继续选角、准备。";
  const bool alone = session.lobby().ConnectedCount() < kMinOnlinePlayers;
  if (me.character_id.empty()) {
    return alone ? "房间里只有你，等朋友进来。可以先选一个角色"
                 : "请选择一个角色";
  }
  if (!me.ready) {
    return "选好后点「准备」。至少 " + std::to_string(kMinOnlinePlayers) +
           " 人，在场的人都准备好就" +
           (session.lobby().encounter_id == kAdventureEncounterId
                ? "出发冒险"
                : "开始战斗");
  }
  return alone ? "已准备，等朋友进来……" : "已准备，等待其他人……";
}

void LobbyScene::Refresh() {
  drawn_signature_ = StateSignature();
  drawn_seat_ = context_.session->local_slot();
  drawn_lobby_ = context_.session->lobby();
  dynamic_layer_->removeAllChildren();

  // update() 里只读状态；按钮回调里调用会话的方法，下一帧再重画。
  const std::shared_ptr<OnlineSession> session = context_.session;
  const GameContent& content = GameContent::Instance();
  const LobbyState& lobby = session->lobby();
  const std::size_t local = static_cast<std::size_t>(session->local_slot());
  const bool in_room = session->reconnect_seconds() == 0 &&
                       (session->state() == SessionState::kLobby ||
                        session->state() == SessionState::kWaitingForGuest);

  // ---- 顶部：连着谁、房间号 ----
  // 对面是房主还是独立服务器，要握手之后才知道，所以这行字每次重画。
  const bool dedicated = session->is_dedicated();
  std::string address_text = context_.address_text;
  if (!session->is_host()) {
    if (dedicated && context_.remote_address == BuiltInServerAddress()) {
      address_text = "默认服务器";
    } else {
      address_text = (dedicated ? "服务器 " : "房主 ") + context_.remote_address;
    }
  }
  auto* address = MakeLabel(NetworkVersion() + "    " + address_text, 20.0f, kGoldText);
  FitLabelWidth(address, dedicated ? 354.0f : 835.0f);
  address->setPosition(258.0f, session->is_host() ? 658.0f : 670.0f);
  dynamic_layer_->addChild(address);
  // 服务器上的房间有房间号：朋友在联机入口填同一个号就进这一间。
  if (!session->room_code().empty()) {
    const std::string number = session->room_code();
    const std::string prefix = context_.public_room ? "公开房  " : "房间号  ";
    auto* code = MakeTitle(prefix + number, 36.0f, kGoldText);
    code->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
    code->setPosition(1220.0f, 662.0f);
    dynamic_layer_->addChild(code);
    const char* note = context_.public_room ? "同服玩家可从列表加入" : "发邀请或四位房号给朋友";
    auto* tip = MakeLabel(in_room ? note : "", 16.0f, kDimText);
    tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
    tip->setPosition(1220.0f, 640.0f);
    dynamic_layer_->addChild(tip);
    if (in_room) {
      auto* copy = MakeButton("复制房号", cocos2d::Size(144, 48), kOptionColor,
                             [number, tip] {
        const bool copied = CopyRoomCode(number);
        tip->setString(copied ? "已复制，可以发给朋友了" : "请手动复制四位房号");
        tip->setColor(copied ? kReadyText : kErrorText);
      });
      copy->setPosition(cocos2d::Vec2(630, 649));
      dynamic_layer_->addChild(copy);

      const bool builtin = context_.remote_address == BuiltInServerAddress();
      auto* invite = MakeButton("复制邀请", cocos2d::Size(152, 48), kAdventureColor,
                                [number, tip, builtin] {
        const bool ok = CopyRoomInvite(number, builtin);
        tip->setString(ok ? (builtin ? "邀请已复制，发给朋友即可" : "已复制邀请，请另行核对地址")
                          : "复制失败，请发送四位房号");
        tip->setColor(ok ? kReadyText : kErrorText);
      });
      invite->setPosition(cocos2d::Vec2(788, 649));
      dynamic_layer_->addChild(invite);
    }
  }

  // ---- 四个位置 ----
  for (std::size_t i = 0; i < lobby.slots.size(); ++i) {
    const LobbySlot& slot = lobby.slots[i];
    cocos2d::ui::Layout* panel =
        MakePanel(cocos2d::Size(kSeatWidth, kSeatHeight),
                  slot.connected ? kPanelColor : kEmptySeatColor);
    panel->setPosition(cocos2d::Vec2(
        60.0f + static_cast<float>(i) * (kSeatWidth + kSeatGap), 510.0f));

    std::string name = SeatName(i, dedicated);
    if (i == local && session->state() != SessionState::kConnecting &&
        session->state() != SessionState::kDisconnected) {
      name += "（你）";
    }
    auto* name_label =
        MakeLabel(name, 24.0f, slot.connected ? cocos2d::Color3B::WHITE : kDimText);
    name_label->setPosition(16.0f, 78.0f);
    panel->addChild(name_label);

    if (!slot.connected) {
      auto* empty = MakeLabel("空位", 20.0f, kDimText);
      empty->setPosition(16.0f, 30.0f);
      panel->addChild(empty);
    } else {
      auto* character =
          MakeLabel(CharacterName(slot.character_id), 20.0f, kDimText);
      character->setPosition(16.0f, 46.0f);
      panel->addChild(character);
      auto* ready = MakeLabel(slot.ready ? "已准备" : "未准备", 20.0f,
                              slot.ready ? kReadyText : kDimText);
      ready->setPosition(16.0f, 16.0f);
      panel->addChild(ready);
    }
    // 角色变化时只淡入该位置的新头像。
    if (slot.connected && !slot.character_id.empty()) {
      cocos2d::Node* icon =
          MakeUnitIcon(CharacterName(slot.character_id), 88.0f,
                       slot.ready ? kReadyRim : kWaitingRim);
      icon->setPosition(kSeatWidth - 104.0f, 16.0f);
      if (last_characters_[i] != slot.character_id) {
        icon->setCascadeOpacityEnabled(true);
        icon->setOpacity(0);
        icon->runAction(cocos2d::FadeIn::create(0.14f));
      }
      panel->addChild(icon);
    }
    last_characters_[i] = slot.character_id;
    dynamic_layer_->addChild(panel);
  }

  // ---- 选角色 ----
  auto* character_title = MakeLabel("选择角色", 22.0f, kDimText);
  character_title->setPosition(60.0f, 468.0f);
  dynamic_layer_->addChild(character_title);

  const std::string& my_character = lobby.slots[local].character_id;
  for (std::size_t i = 0; i < content.character_ids().size(); ++i) {
    const std::string character_id = content.character_ids()[i];
    const std::unique_ptr<PlayerCharacter> character =
        content.CreateCharacter(character_id);
    cocos2d::ui::Layout* panel =
        MakePanel(cocos2d::Size(kSeatWidth, 130.0f),
                  character_id == my_character ? kSelectedColor : kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * kChoiceStep, 325.0f));

    auto* portrait = MakeUnitIcon(character->name(), 50.0f, kWaitingRim);
    portrait->setPosition(14, 69);
    panel->addChild(portrait);
    auto* name = MakeTitle(character->name(), 24.0f);
    name->setPosition(76, 78);
    panel->addChild(name);
    auto* hp = MakeLabel("生命 " + std::to_string(character->max_hp()),
                         17.0f, kGoldText);
    hp->setPosition(188, 82);
    panel->addChild(hp);
    auto* mechanic = MakeLabel(character->MechanicDescription(), 16.0f,
                               cocos2d::Color3B::WHITE, kSeatWidth - 28);
    mechanic->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    mechanic->setPosition(14, 62);
    panel->addChild(mechanic);

    if (in_room && my_character != character_id) {
      AddPressFeedback(panel);
      panel->setTouchEnabled(true);
      panel->addClickEventListener(
          [session, character_id](cocos2d::Ref* /*sender*/) {
            session->SelectCharacter(character_id);
          });
    }
    dynamic_layer_->addChild(panel);
  }

  // ---- 对手 ----
  // 选中的对手记在房间状态里，所以每个人看到的总是同一个。房主开的房间里
  // 只有房主能换；独立服务器上谁都能换，换了之后要重新准备。
  const bool can_choose = in_room && session->can_choose_encounter();
  std::string encounter_text = "玩什么由房主选择";
  if (dedicated) {
    encounter_text = "选择玩法（更换后需重新准备）";
  } else if (session->is_host()) {
    encounter_text = "选择玩什么";
  }
  if (lobby.encounter_id == kAdventureEncounterId) {
    encounter_text += "    冒险时投票选路，一起战斗";
  } else if (can_choose && lobby.encounter_id == kDefaultCoopEncounterId) {
    encounter_text += "    第一次玩，推荐选「入门：纸魅」";
  }
  auto* encounter_title = MakeLabel(encounter_text, 20.0f, kDimText);
  encounter_title->setPosition(60.0f, 286.0f);
  dynamic_layer_->addChild(encounter_title);
  // 第一个是联机冒险，后面是一场一场的练习战。共九项，分两行显示。
  struct Option {
    std::string id;
    std::string name;
  };
  std::vector<Option> options;
  options.push_back({kAdventureEncounterId, kAdventureEncounterName});
  for (const Encounter& encounter : content.encounters()) {
    options.push_back({encounter.id, encounter.name});
  }
  for (std::size_t i = 0; i < options.size(); ++i) {
    const std::string encounter_id = options[i].id;
    cocos2d::Color3B color = kOptionColor;
    if (encounter_id == lobby.encounter_id) {
      color = kSelectedColor;
    } else if (i == 0) {
      color = kAdventureColor;
    }
    cocos2d::ui::Layout* button = MakeButton(
        options[i].name, cocos2d::Size(220.0f, 44.0f), color,
        [session, encounter_id, can_choose] {
          if (can_choose) {
            session->SelectEncounter(encounter_id);
          }
        });
    button->setPosition(cocos2d::Vec2(
        60.0f + static_cast<float>(i % 5) * 235.0f,
        230.0f - static_cast<float>(i / 5) * 52.0f));
    button->setTouchEnabled(can_choose);
    dynamic_layer_->addChild(button);
  }

  // ---- 状态和准备按钮 ----
  if (in_room) {
    const std::string joined = std::to_string(lobby.ConnectedCount());
    auto* counts = MakeLabel("在场 " + joined + "/" + std::to_string(lobby.slots.size()) +
                             "　准备 " + std::to_string(lobby.ReadyCount()) + "/" + joined,
                             20.0f, kGoldText);
    counts->setPosition(60, 137);
    dynamic_layer_->addChild(counts);
  }
  auto* status = MakeLabel(StatusText(), 22.0f);
  FitLabelWidth(status, in_room ? 910.0f : 1150.0f);
  status->setPosition(in_room ? 298.0f : 60.0f, 136.0f);
  dynamic_layer_->addChild(status);

  // 主机写给房间里所有人看的一句话：开战失败的原因、有人离开等。
  if (!lobby.notice.empty()) {
    auto* notice = MakeLabel(lobby.notice, 18.0f, kErrorText);
    notice->setPosition(60.0f, 106.0f);
    dynamic_layer_->addChild(notice);
  }

  if (in_room) {
    const bool ready = lobby.slots[local].ready;
    const bool chosen = !my_character.empty();
    cocos2d::ui::Layout* ready_button = MakeButton(
        !chosen ? "请先选角色" : ready ? "取消准备" : "准备",
        cocos2d::Size(280.0f, 60.0f),
        !chosen ? kOptionColor : ready ? cocos2d::Color3B(150, 60, 44)
                                      : cocos2d::Color3B(74, 118, 80),
        [session, ready] { session->SetReady(!ready); });
    ready_button->setTouchEnabled(chosen);
    ready_button->setPosition(cocos2d::Vec2(940.0f, 30.0f));
    dynamic_layer_->addChild(ready_button);
  }
}

void LobbyScene::Leave() {
  if (leaving_) {
    return;
  }
  leaving_ = true;
  // 本场景销毁时会话随之析构，连接自动关闭，对方会收到断开通知。
  cocos2d::Scene* next = context_.internet
      ? static_cast<cocos2d::Scene*>(OnlineMenuScene::ReturnToServer(context_.remote_address))
      : nullptr;
  cocos2d::Director::getInstance()->replaceScene(next ? next : MainMenuScene::create());
}

}  // namespace deckbuilder
