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
#include "scenes/adventure_flow.h"
#include "scenes/battle_scene.h"
#include "scenes/main_menu_scene.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kOptionColor(58, 52, 46);
const cocos2d::Color3B kSelectedColor(160, 112, 36);
// 「冒险」那个选项没选中时的颜色，和练习战区分开。
const cocos2d::Color3B kAdventureColor(110, 58, 46);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kReadyText(130, 220, 140);
// 位置上角色头像外面那圈边：准备好了是绿的，没准备是泥金色。
const cocos2d::Color3B kReadyRim(92, 138, 96);
const cocos2d::Color3B kWaitingRim(214, 178, 96);
const cocos2d::Color3B kErrorText(255, 110, 110);
const cocos2d::Color3B kEmptySeatColor(36, 33, 30);
const cocos2d::Color3B kGoldText(240, 210, 110);

// 四个位置排成一行。
constexpr float kSeatWidth = 278.0f;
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
  if (StateSignature() != drawn_signature_) {
    Refresh();
  }
}

std::string LobbyScene::StateSignature() const {
  const OnlineSession& session = *context_.session;
  // 房间状态直接复用联机消息的编码：所有字段都包含在内。
  std::string signature = EncodeMessage(Message::Lobby(session.lobby()));
  signature += static_cast<char>(session.state());
  signature += static_cast<char>(session.local_slot());
  signature += session.is_dedicated() ? 'S' : 'H';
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
        return "进不去：" + session.refusal() + "。请点「离开房间」";
      }
      return session.is_dedicated() ? "和服务器的连接已断开，请离开后重新连接"
                                    : "连接已断开，请离开房间后重新加入";
    case SessionState::kLobby:
    case SessionState::kInBattle:
      break;
  }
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
  dynamic_layer_->removeAllChildren();

  // update() 里只读状态；按钮回调里调用会话的方法，下一帧再重画。
  const std::shared_ptr<OnlineSession> session = context_.session;
  const GameContent& content = GameContent::Instance();
  const LobbyState& lobby = session->lobby();
  const std::size_t local = static_cast<std::size_t>(session->local_slot());
  const bool in_room = session->state() == SessionState::kLobby ||
                       session->state() == SessionState::kWaitingForGuest;

  // ---- 顶部：连着谁、房间号 ----
  // 对面是房主还是独立服务器，要握手之后才知道，所以这行字每次重画。
  const bool dedicated = session->is_dedicated();
  std::string address_text = context_.address_text;
  if (!session->is_host()) {
    address_text = context_.internet
                       ? "在线房间"
                       : (dedicated ? "已连接到独立服务器：" : "已连接到房主：") +
                             context_.remote_address;
  }
  auto* address = MakeLabel(address_text, 20.0f, kGoldText);
  address->setPosition(260.0f, 658.0f);
  dynamic_layer_->addChild(address);
  // 服务器上的房间有房间号：朋友在联机入口填同一个号就进这一间。
  if (!session->room_code().empty()) {
    auto* code = MakeTitle("房间号 " + session->room_code(), 30.0f, kGoldText);
    code->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
    code->setPosition(1220.0f, 664.0f);
    dynamic_layer_->addChild(code);
    auto* code_tip = MakeLabel("把它告诉朋友", 16.0f, kDimText);
    code_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
    code_tip->setPosition(1220.0f, 640.0f);
    dynamic_layer_->addChild(code_tip);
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
    // 右边是这个位置选的角色的头像；准备好了边是绿的。
    if (slot.connected && !slot.character_id.empty()) {
      cocos2d::Node* icon =
          MakeUnitIcon(CharacterName(slot.character_id), 88.0f,
                       slot.ready ? kReadyRim : kWaitingRim);
      icon->setPosition(kSeatWidth - 104.0f, 16.0f);
      panel->addChild(icon);
    }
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
        MakePanel(cocos2d::Size(570.0f, 130.0f),
                  character_id == my_character ? kSelectedColor : kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * 590.0f, 325.0f));

    auto* name = MakeLabel(
        character->name() + "    生命 " + std::to_string(character->max_hp()),
        26.0f);
    name->setPosition(20.0f, 86.0f);
    panel->addChild(name);

    cocos2d::Sprite* art = MakeUnitArt(character->name(), 124.0f);
    if (art != nullptr) {
      art->setPosition(570.0f - 62.0f, 3.0f);
      panel->addChild(art);
    }
    auto* mechanic = MakeLabel(character->MechanicDescription(), 18.0f,
                               cocos2d::Color3B::WHITE,
                               art != nullptr ? 430.0f : 530.0f);
    mechanic->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    mechanic->setPosition(20.0f, 76.0f);
    panel->addChild(mechanic);

    if (in_room) {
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
    encounter_text = "选择玩什么（谁都可以换，换了之后大家要重新准备）";
  } else if (session->is_host()) {
    encounter_text = "选择玩什么";
  }
  if (lobby.encounter_id == kAdventureEncounterId) {
    encounter_text += "    冒险：各人各的牌组和生命，走哪条路投票，战斗一起打";
  }
  auto* encounter_title = MakeLabel(encounter_text, 20.0f, kDimText);
  encounter_title->setPosition(60.0f, 286.0f);
  dynamic_layer_->addChild(encounter_title);
  // 第一个是联机冒险，后面是一场一场的练习战。一行四个，和上面的位置对齐。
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
        options[i].name, cocos2d::Size(kSeatWidth, 44.0f), color,
        [session, encounter_id, can_choose] {
          if (can_choose) {
            session->SelectEncounter(encounter_id);
          }
        });
    button->setPosition(cocos2d::Vec2(
        60.0f + static_cast<float>(i % 4) * (kSeatWidth + kSeatGap),
        230.0f - static_cast<float>(i / 4) * 52.0f));
    dynamic_layer_->addChild(button);
  }

  // ---- 状态和准备按钮 ----
  auto* status = MakeLabel(StatusText(), 22.0f);
  status->setPosition(60.0f, 136.0f);
  dynamic_layer_->addChild(status);

  // 主机写给房间里所有人看的一句话：开战失败的原因、有人离开等。
  if (!lobby.notice.empty()) {
    auto* notice = MakeLabel(lobby.notice, 18.0f, kErrorText);
    notice->setPosition(60.0f, 106.0f);
    dynamic_layer_->addChild(notice);
  }

  if (in_room) {
    const bool ready = lobby.slots[local].ready;
    cocos2d::ui::Layout* ready_button = MakeButton(
        ready ? "取消准备" : "准备", cocos2d::Size(280.0f, 60.0f),
        ready ? cocos2d::Color3B(150, 60, 44) : cocos2d::Color3B(74, 118, 80),
        [session, ready] { session->SetReady(!ready); });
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
  cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
}

}  // namespace deckbuilder
