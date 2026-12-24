#include "scenes/battle_scene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "scenes/battle_setup_scene.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "ui/boss_ink.h"
#include "ui/card_view.h"
#include "ui/coop_input.h"
#include "ui/deck_picker.h"
#include "ui/game_settings.h"
#include "ui/glossary.h"
#include "ui/hand_layout.h"
#include "ui/pill_view.h"
#include "ui/settings_panel.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"
#include "ui/touch_preview.h"
#include "ui/unit_art.h"
#include "ui/unit_view.h"

namespace deckbuilder {

namespace {

// 出牌记录最多保留的行数，更早的不再显示。
constexpr std::size_t kMaxLogLines = 16;
constexpr float kLogPadding = 8.0f;

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kSelectedCardColor(190, 140, 40);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kIntentText(240, 210, 110);
const cocos2d::Color3B kHintText(200, 220, 200);
const cocos2d::Color3B kErrorText(255, 110, 110);

// 飘字的颜色。
const cocos2d::Color3B kDamageFloat(255, 110, 90);
const cocos2d::Color3B kPoisonFloat(160, 214, 120);
const cocos2d::Color3B kHealFloat(140, 226, 150);
const cocos2d::Color3B kBlockFloat(144, 220, 201);
const cocos2d::Color3B kEnergyColor(34, 105, 93);
const cocos2d::Color3B kRelicColor(126, 96, 46);
const cocos2d::Color3B kMateRelicColor(70, 92, 112);

// ---- 场面布局（设计分辨率 1280 × 720，原点在左下角）----
// 单位的「脚」踩在这条线上：玩家在左边，敌人在右边。
constexpr float kFloorY = 420.0f;
// 玩家形象的大小（1 是普通敌人的大小）。
constexpr float kPlayerScale = 1.12f;
constexpr float kSoloPlayerX = 170.0f;
// 多人时玩家从左往右排开：人越多，站得越密、形象越小，脚下那一列越窄。
// 下标是人数。
constexpr float kPartyFirstX[] = {0.0f, kSoloPlayerX, 110.0f, 82.0f, 70.0f};
constexpr float kPartyStep[] = {0.0f, 0.0f, 180.0f, 150.0f, 132.0f};
constexpr float kPartyScale[] = {0.0f, kPlayerScale, kPlayerScale, 0.94f, 0.9f};
// 三四个人时玩家会站到字帖的下面，字帖改用矮一些的样子，不挡住他们的头。
constexpr std::size_t kCompactPartySize = 3;
constexpr float kPartyColumn[] = {0.0f, 170.0f, 150.0f, 138.0f, 124.0f};
constexpr float kEnemyAreaLeft = 730.0f;
constexpr float kEnemyAreaRight = 1250.0f;
constexpr float kEnemySlotMax = 170.0f;
// 不需要目标的牌打出去时飞向场地中间。
const cocos2d::Vec2 kStageCenter(545.0f, 450.0f);
// 字帖在上方正中。
const cocos2d::Vec2 kCopybookPosition(380.0f, 540.0f);
const cocos2d::Size kHandCardSize(HandLayout::kWidth, HandLayout::kHeight);
constexpr float kHoverScale = HandLayout::kHoverScale;
constexpr float kHoverY = HandLayout::kHoverY;
// 抽牌堆在左下角，弃牌堆在右下角。
const cocos2d::Vec2 kDrawPilePosition(53.0f, 71.0f);
const cocos2d::Vec2 kDiscardPilePosition(1219.0f, 71.0f);
// 出牌记录在玩家角色和手牌之间。双人时玩家脚下多一行小字，所以矮一点。
const cocos2d::Vec2 kLogPosition(20.0f, 250.0f);
constexpr float kLogWidth = 620.0f;
constexpr float kLogHeightSolo = 86.0f;
constexpr float kLogHeightCoop = 68.0f;
// 鼠标停在遗物、牌堆、敌人上时弹出的说明有这么宽。
constexpr float kTipWidth = 250.0f;
// 敌人的说明框顶边离地面多远：正好在血条、名字、状态这一列的下面。
constexpr float kEnemyTipDrop = 104.0f;
// 角色的说明框：左边离角色中心多远，顶边在哪（字帖的下面）。
constexpr float kPlayerTipShift = 92.0f;
constexpr float kPlayerTipTop = 530.0f;
// 手牌的说明框右边最多到这里，再往右是「结束回合」按钮。
constexpr float kCardTipRightLimit = 1040.0f;

// ---- 动效 ----
// 回合横幅滑过去要留出的时间。
constexpr float kBannerGap = 0.5f;
// 一次伤害达到这个数算重击：笔触更宽，后退稍远。
constexpr int kHeavyHit = 12;
constexpr int kSlideActionTag = 201;
// 打出的牌飞到目标要这么久，伤害在它飞到的时候落下。
constexpr float kCardFlightTime = 0.20f;
// 结算画面等场上的动作播完再多等这么久才出来。
constexpr float kResultPause = 0.35f;

// 字帖面板：宣纸色的格子里写着墨色的字。
const cocos2d::Color3B kCopybookColor(233, 224, 201);
const cocos2d::Color3B kPaperColor(232, 224, 205);
const cocos2d::Color3B kInkColor(30, 28, 26);
const cocos2d::Color3B kWrittenStrokeText(24, 102, 91);
const cocos2d::Color3B kPassButtonColor(50, 110, 120);
// 墨丸那一排：在「结束回合」（双人时是「递牌」）的上面。
constexpr float kPillSize = 40.0f;
constexpr float kPillRowX = 1056.0f;
constexpr float kPillRowY = 252.0f;
const cocos2d::Color3B kDisabledButtonColor(70, 70, 74);

#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
const char kCancelCard[] = "（再点此牌取消）";
const char kCancelItem[] = "（按返回键取消）";
#else
const char kCancelCard[] = "（右键取消）";
const char kCancelItem[] = "（右键或 Esc 取消）";
#endif
const char kDefaultHint[] = "点手牌出牌，多个目标时再选对象";

const PlayerSnapshot* PassSender(const BattleSnapshot& state,
                                 const CardSnapshot& card) {
  if (card.passed_by < 0 ||
      static_cast<std::size_t>(card.passed_by) >= state.players.size()) {
    return nullptr;
  }
  return &state.players[static_cast<std::size_t>(card.passed_by)];
}

bool CanAssistWith(const PlayerSnapshot& giver, const CardSnapshot& card) {
  return giver.character_id != Blightscribe::kId ||
         card.target_type == TargetType::kSingleEnemy ||
         card.target_type == TargetType::kAllEnemies;
}

// 印章只附在手牌上方，不挤占费用、笔画和效果说明。
void AddPassSeal(cocos2d::Node* panel, const std::string& name, bool active) {
  using namespace cocos2d;
  const Color4F gold = active ? Color4F(0.96f, 0.82f, 0.54f, 1.0f)
                             : Color4F(0.70f, 0.68f, 0.62f, 1.0f);
  const Color4F ink(0.23f, 0.18f, 0.12f, 1.0f);
  auto* seal = MakeRoundedBox({43, 21}, 3, gold, 1, ink);
  seal->setPosition(8, kHandCardSize.height - 5);
  auto* rim = MakeRoundedBox({39, 17}, 2, Color4F(0, 0, 0, 0), 0.7f,
                             Color4F(0.51f, 0.35f, 0.15f, 0.85f));
  rim->setPosition(2, 2);
  seal->addChild(rim);
  auto* label = MakeTitle(name, 15, Color3B(67, 47, 26));
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  label->setPosition(21.5f, 10.5f);
  FitLabelWidth(label, 35);
  seal->addChild(label);
  panel->addChild(seal, 5);
}

// 名字后面括号里的称呼：「砚卫（3 号位）」→「3 号位」。没有括号时为空。
std::string SeatSuffix(const std::string& name) {
  const std::string open = "（";
  const std::string close = "）";
  const std::size_t begin = name.find(open);
  const std::size_t end = name.rfind(close);
  if (begin == std::string::npos || end == std::string::npos || end < begin) {
    return "";
  }
  return name.substr(begin + open.size(), end - begin - open.size());
}

std::string PhaseText(const BattleSnapshot& snapshot) {
  switch (snapshot.phase) {
    case BattlePhase::kNotStarted:
      return "准备中";
    case BattlePhase::kPlayerTurn:
      return "第 " + std::to_string(snapshot.turn_number) + " 回合 · 玩家回合";
    case BattlePhase::kEnemyTurn:
      return "第 " + std::to_string(snapshot.turn_number) + " 回合 · 敌方行动";
    case BattlePhase::kVictory:
      return "战斗胜利";
    case BattlePhase::kDefeat:
      return "战斗失败";
  }
  return "";
}

// 回合数写成汉字（横幅上用毛笔字，毛笔字体的数字不好看）。只管 1~99。
std::string ChineseNumber(int value) {
  static const char* const kDigits[] = {"零", "一", "二", "三", "四",
                                        "五", "六", "七", "八", "九"};
  if (value <= 0 || value > 99) {
    return std::to_string(value);
  }
  if (value < 10) {
    return kDigits[value];
  }
  std::string text = value >= 20 ? kDigits[value / 10] : "";
  text += "十";
  if (value % 10 != 0) {
    text += kDigits[value % 10];
  }
  return text;
}

// UTF-8 文字的第一个字占几个字节。
std::size_t Utf8Length(const std::string& text) {
  if (text.empty()) {
    return 0;
  }
  const unsigned char lead = static_cast<unsigned char>(text[0]);
  const std::size_t length = lead >= 0xF0   ? 4
                             : lead >= 0xE0 ? 3
                             : lead >= 0xC0 ? 2
                                            : 1;
  return std::min(length, text.size());
}

}  // namespace

BattleScene* BattleScene::CreateLocal(std::unique_ptr<Battle> battle,
                                      FinishedCallback on_finished) {
  // Cocos 的节点用引用计数管理：new 之后 autorelease，交给场景树持有。
  auto* scene = new (std::nothrow) BattleScene();
  if (scene != nullptr &&
      scene->InitLocal(std::move(battle), std::move(on_finished))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

BattleScene* BattleScene::CreateOnline(const OnlineContext& context,
                                       FinishedCallback on_finished) {
  auto* scene = new (std::nothrow) BattleScene();
  if (scene != nullptr && scene->InitOnline(context, std::move(on_finished))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

BattleScene::~BattleScene() {
  // 联机时会话比界面活得久（房间界面还要接着用），销毁前先取消订阅。
  if (is_online()) {
    online_.session->DetachBattleView();
  }
}

bool BattleScene::InitLocal(std::unique_ptr<Battle> battle,
                            FinishedCallback on_finished) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  on_finished_ = std::move(on_finished);
  BuildStaticLayout();

  local_controller_.reset(new LocalBattleController(std::move(battle)));
  // 先订阅再 Start，才能收到开场的事件和第一个快照。
  local_controller_->set_observer(this);
  local_controller_->Start();

  ShowHint(DefaultHint(), false);
  scheduleUpdate();
  return true;
}

bool BattleScene::InitOnline(const OnlineContext& context,
                             FinishedCallback on_finished) {
  if (!cocos2d::Scene::init() || context.session == nullptr) {
    return false;
  }
  online_ = context;
  on_finished_ = std::move(on_finished);
  BuildStaticLayout();
  // 会话会把开场以来还没送出的事件和最新快照补发过来。
  online_.session->AttachBattleView(this);

  ShowHint(DefaultHint(), false);
  scheduleUpdate();
  return true;
}

BattleController* BattleScene::controller() {
  if (is_online()) {
    return online_.session->battle_controller();
  }
  return local_controller_.get();
}

PlayerIndex BattleScene::local_player() const {
  // 单机时只有 0 号玩家。
  return is_online() ? online_.session->local_slot() : 0;
}

void BattleScene::UpdateOnline() {
  OnlineSession& session = *online_.session;
  session.Update();
  const bool reconnecting = session.reconnect_seconds() > 0;
  if (reconnecting_ != reconnecting) {
    reconnecting_ = reconnecting;
    // 断线前按住的牌、目标以及结束回合的二次确认不能跨过重连。
    if (input_.CancelUnsent()) last_used_index_ = -1;
    wait_notice_ = false;
    selected_card_ = -1;
    selected_item_ = -1;
    pass_mode_ = false;
    end_turn_armed_ = false;
    replace_controls_ = true;
    if (!input_.waiting()) ShowHint(DefaultHint(), false);
    MarkDirty();
  }
  connection_notice_.Update(this, session, 690, 695);
  connection_notice_.UpdateResponse(this, session, 949, 684);
  hint_label_->setVisible(!connection_notice_.visible());
  switch (session.state()) {
    case SessionState::kInBattle:
      break;
    case SessionState::kDisconnected:
      if (!disconnected_) {
        disconnected_ = true;
        input_.Reset();
        MarkDirty();
      }
      break;
    case SessionState::kLobby:
    case SessionState::kWaitingForGuest:
    case SessionState::kConnecting:
      // 主机让大家回到了房间（有人点了「返回房间」）：回到房间界面，
      // 可以再打一场。
      leaving_ = true;
      cocos2d::Director::getInstance()->replaceScene(
          LobbyScene::Create(online_));
      break;
  }
}

void BattleScene::BuildStaticLayout() {
  // 石台边缘在原图自底向上约 53% 处，放在角色脚底略上方。
  addChild(MakeBackdrop());
  if (auto* scene = cocos2d::Sprite::create("images/terrace.png")) {
    const float height = (kFloorY + 24) / 0.53f;
    scene->setAnchorPoint(cocos2d::Vec2::ZERO);
    scene->setScale(1280 / scene->getContentSize().width,
                    height / scene->getContentSize().height);
    scene->setOpacity(100);
    addChild(scene);
  }
  auto* header = cocos2d::DrawNode::create();
  header->drawSolidRect({0, 670}, {1280, 720}, {0.06f, 0.09f, 0.1f, 0.66f});
  addChild(header);
  auto* ground = cocos2d::LayerGradient::create(
      cocos2d::Color4B(24, 35, 36, 0), cocos2d::Color4B(15, 21, 23, 255));
  ground->setContentSize(cocos2d::Size(1280, 460));
  addChild(ground);

  turn_label_ = MakeLabel("", 22.0f, kIntentText);
  turn_label_->setPosition(20.0f, 682.0f);
  addChild(turn_label_);

  hint_label_ = MakeLabel("", 20.0f, kHintText);
  hint_label_->setPosition(330.0f, 683.0f);
  addChild(hint_label_);

  // 从下往上的次序：场上的单位 → 能量、牌堆、遗物 → 字帖、出牌记录、按钮
  // → 手牌 → 飞行中的牌和指向箭头 → 飘字 → 回合横幅 → 鼠标说明 → 结算。
  stage_layer_ = cocos2d::Node::create();
  addChild(stage_layer_);
  hud_layer_ = cocos2d::Node::create();
  addChild(hud_layer_);
  copybook_layer_ = cocos2d::Node::create();
  addChild(copybook_layer_);
  log_layer_ = cocos2d::Node::create();
  addChild(log_layer_);
  action_layer_ = cocos2d::Node::create();
  addChild(action_layer_);
  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_, 3);
  card_fx_layer_ = cocos2d::Node::create();
  addChild(card_fx_layer_, 4);
  aim_node_ = cocos2d::DrawNode::create();
  addChild(aim_node_, 4);
  float_layer_ = cocos2d::Node::create();
  addChild(float_layer_, 5);
  banner_layer_ = cocos2d::Node::create();
  addChild(banner_layer_, 6);
  tip_layer_ = cocos2d::Node::create();
  addChild(tip_layer_, 8);
  // 结算层放在最上面，战斗结束时才填内容。
  result_layer_ = cocos2d::Node::create();
  addChild(result_layer_, 10);
  // 点开的牌堆盖在战斗上面、结算下面；设置面板盖住一切。
  pile_layer_ = cocos2d::Node::create();
  addChild(pile_layer_, 9);
  settings_layer_ = cocos2d::Node::create();
  addChild(settings_layer_, 11);

  cocos2d::ui::Layout* settings_button =
      MakeButton("设置", cocos2d::Size(72.0f, 32.0f),
                 cocos2d::Color3B(84, 76, 66), [this] {
                   settings_open_ = true;
                   settings_dirty_ = true;
                 });
  settings_button->setPosition(cocos2d::Vec2(1192.0f, 678.0f));
  addChild(settings_button, 2);
  log_layer_->setVisible(false);
  auto* report = MakeButton("战报", cocos2d::Size(72, 32),
                           cocos2d::Color3B(53, 78, 76), [this] {
    log_layer_->setVisible(!log_layer_->isVisible());
  });
  report->setPosition(cocos2d::Vec2(1108, 678));
  addChild(report, 2);

  // 鼠标移动：手牌放大、指向箭头、说明文字都跟着它。右键取消选中的牌。
  auto* mouse = cocos2d::EventListenerMouse::create();
  mouse->onMouseMove = [this](cocos2d::EventMouse* event) {
    // 引擎给的就是设计分辨率下、原点在左下角的坐标。
    OnMouseMoved(cocos2d::Vec2(event->getCursorX(), event->getCursorY()));
  };
  mouse->onMouseDown = [this](cocos2d::EventMouse* event) {
    if (event->getMouseButton() == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT)
      OnKeyPressed(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE);
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  mouse_.set(-1000.0f, -1000.0f);
  auto* observer = cocos2d::Node::create();
  addChild(observer, 100);
  ObserveHold(observer, [this](cocos2d::Vec2 point) {
    OnMouseMoved(point);
  }, &touch_previewed_);
#endif

  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode key,
                                  cocos2d::Event* /*event*/) {
    OnKeyPressed(key);
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
}

void BattleScene::onEnter() {
  cocos2d::Scene::onEnter();
  settings::ApplyBattleSpeed(true);
}

void BattleScene::onExit() {
  settings::ApplyBattleSpeed(false);
  cocos2d::Scene::onExit();
}

void BattleScene::update(float delta) {
  if (leaving_) {
    return;
  }
  clock_ += delta;
  if (is_online()) {
    UpdateOnline();
    if (leaving_) {
      return;
    }
  }
  if (input_.queued()) {
    if (BattleController* current = controller()) {
      const bool remote = is_online() && !online_.session->is_host();
      submitted_at_ = clock_;
      wait_notice_ = false;
      current->Submit(input_.Take(remote));
    } else {
      input_.Reset();
    }
  }
  if (input_.waiting() && !reconnecting_ && !wait_notice_ &&
      clock_ - submitted_at_ > 0.25f) {
    wait_notice_ = true;
    ShowHint(std::string(input_.PendingLabel()) + "，无需重复点击", false);
    MarkDirty();
  }
  if (settings_dirty_) {
    settings_dirty_ = false;
    RefreshSettings();
    OnMouseMoved(mouse_);
  }
  if (has_pending_pile_view_) {
    has_pending_pile_view_ = false;
    pile_view_ = pending_pile_view_;
    MarkDirty();
  }
  // 战斗结束时结算画面要等场上的动作播完，到时候再画一次。
  if (result_waiting_ && clock_ >= fx_time_ + kResultPause) {
    result_waiting_ = false;
    MarkDirty();
  }
  // 控件松开或移出后，补绘队友操作期间暂缓的那一层。
  if (refresh_after_press_ && !PressedControl(hand_layer_) &&
      !PressedControl(action_layer_) && !PressedControl(hud_layer_)) {
    MarkDirty();
  }
  if (dirty_) {
    dirty_ = false;
    Refresh();
  }
}

// ---- BattleObserver ----

void BattleScene::OnBattleEvent(const BattleEvent& event) {
  if (input_.waiting()) input_.Observe(event, LocalPlayerName());
  if (snapshot_.players.size() > 1 && pending_notice_.empty()) {
    pending_notice_ = CoopNotice(event, LocalPlayerName());
  }
  // 事件的文字格式只在 operator<< 里写了一处，界面直接复用。
  std::ostringstream line;
  line << event;
  log_lines_.push_back(line.str());
  while (log_lines_.size() > kMaxLogLines) {
    log_lines_.pop_front();
  }
  // 写完一个字、搁笔换字：在顶部提示一次。事件比快照先到，这时 snapshot_
  // 里还是写完之前的字帖，正好取到这个字的效果。
  if (event.type == EventType::kGlyphCompleted) {
    pending_notice_ = "写成了「" + event.detail + "」";
    if (snapshot_.copybook.active &&
        snapshot_.copybook.current.name == event.detail) {
      pending_notice_ += "：" + snapshot_.copybook.current.effect;
    }
  } else if (event.type == EventType::kGlyphChanged && event.value == 1) {
    pending_notice_ = "搁笔太久，字帖换成了「" + event.detail + "」";
  }
  ScheduleEventFx(event);
  // 事件可能来自队友。等快照确认按钮含义是否改变。
  dirty_ = true;
}

void BattleScene::OnSnapshot(const BattleSnapshot& snapshot) {
  float_rows_.clear();
  const auto seat = static_cast<std::size_t>(local_player());
  if (!SameBattleChoices(snapshot_, snapshot, seat)) {
    // 释放鼠标后、下一帧提交前可能收到队友的新快照。不能用旧下标操作新手牌。
    if (input_.CancelUnsent()) {
      last_used_index_ = -1;
      pass_mode_ = false;
      selected_card_ = -1;
      selected_item_ = -1;
      pending_notice_ = "手牌或回合已变化，请重新确认操作";
    }
    end_turn_armed_ = false;
    replace_controls_ = true;
  }
  // 递牌接收人改变时，不把原本要给甲的牌自动改送给乙。
  if (pass_mode_) {
    const PassOptions before(snapshot_, seat), after(snapshot, seat);
    if (before.count() != after.count() ||
        before.only_target() != after.only_target()) {
      replace_controls_ = true;
    }
  }
  // 联机时队友出牌也会带来新快照。只要自己的手牌没变，就保留已选中的牌，
  // 否则下标可能已经指向另一张牌，必须取消选中。
  const std::size_t local = static_cast<std::size_t>(local_player());
  bool keep_selection = false;
  if (selected_card_ >= 0 && local < snapshot_.players.size() &&
      local < snapshot.players.size()) {
    const std::vector<CardSnapshot>& before = snapshot_.players[local].hand;
    const std::vector<CardSnapshot>& after = snapshot.players[local].hand;
    keep_selection = before.size() == after.size() &&
                     snapshot.turn_number == snapshot_.turn_number &&
                     !snapshot.players[local].ended_turn && snapshot.players[local].alive;
    for (std::size_t i = 0; keep_selection && i < before.size(); ++i) {
      keep_selection = before[i].id == after[i].id &&
                       before[i].upgraded == after[i].upgraded &&
                       before[i].passed_by == after[i].passed_by;
    }
  }
  // 选中的墨丸同理：自己的墨丸没变才保留。
  bool keep_item = false;
  if (selected_item_ >= 0 && local < snapshot_.players.size() &&
      local < snapshot.players.size()) {
    const std::vector<ItemSnapshot>& before = snapshot_.players[local].items;
    const std::vector<ItemSnapshot>& after = snapshot.players[local].items;
    keep_item = before.size() == after.size() &&
                snapshot.turn_number == snapshot_.turn_number &&
                snapshot.players[local].alive && !snapshot.players[local].ended_turn;
    for (std::size_t i = 0; keep_item && i < before.size(); ++i) {
      keep_item = before[i].id == after[i].id;
    }
  }
  snapshot_ = snapshot;
  if (!keep_selection) {
    selected_card_ = -1;
  }
  if (!keep_item) {
    selected_item_ = -1;
  }
  if (pass_mode_ && !CanPassCard()) {
    // 取消旧点击，以免松开时从递牌变成了自己出牌。
    replace_controls_ = true;
    if (!BattleIsOver()) pending_notice_ = "没有队友能接牌，已取消递牌";
    pass_mode_ = false;
    selected_card_ = -1;
  }
  // 队友出牌会刷新快照，但不能把递牌指引改成普通出牌指引。
  if (pass_mode_) {
    ShowHint(DefaultHint(), false);
    pending_notice_.clear();
  } else if (!pending_notice_.empty()) {
    ShowHint(pending_notice_, false);
    pending_notice_.clear();
  } else if (end_turn_armed_) {
    ShowHint("还有能量，再点一次确认结束回合", false);
  } else if (!keep_selection && !keep_item) {
    ShowHint(DefaultHint(), false);
  }
  dirty_ = true;
}

void BattleScene::OnCommandRejected(RejectReason reason) {
  input_.Reset();
  pulse_energy_ = reason == RejectReason::kNotEnoughEnergy;
  last_used_index_ = -1;
  // 被拒绝的操作不消耗能量和卡牌，这里只需要告诉玩家原因。
  selected_card_ = -1;
  selected_item_ = -1;
  pass_mode_ = false;
  ShowHint(ToMessage(reason), true);
  MarkDirty();
}

// ---- 动效时间线、飘字和鼠标 ----

std::string BattleScene::LocalPlayerName() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  return local < snapshot_.players.size() ? snapshot_.players[local].name : "";
}

UnitView* BattleScene::UnitByName(const std::string& name) const {
  const auto found = views_by_name_.find(name);
  return found == views_by_name_.end() ? nullptr : found->second;
}

float BattleScene::TakeFaceDelay(const std::string& name) {
  const auto found = unit_fx_until_.find(name);
  if (found == unit_fx_until_.end()) {
    return 0.0f;
  }
  const float delay = found->second - clock_;
  unit_fx_until_.erase(found);
  return std::max(0.0f, delay);
}

void BattleScene::ScheduleRoleInk(const BattleEvent& event, float delay) {
  for (const auto& player : snapshot_.players) {
    const auto mark = RoleInk::Choose(player, event);
    if (mark == RoleInk::Mark::kNone) continue;
    // 毒墨落在受术者身上，其余笔触跟随角色本人。
    const auto& name = mark == RoleInk::Mark::kVenom ? event.target : player.name;
    auto* view = UnitByName(name);
    if (view && !view->fallen() && role_ink_[name].Start(mark, fx_time_)) {
      view->PlayRoleInk(mark, delay);
    }
  }
}

void BattleScene::ScheduleEventFx(const BattleEvent& event) {
  // 一次操作带来的一串事件在同一帧里到达。这里不让它们同时播，而是排在
  // 一条时间线上：fx_time_ 是下一件事开始的时刻，每排一件就往后推一点。
  fx_time_ = std::max(fx_time_, clock_);
  const float delay = fx_time_ - clock_;
  // 与原有动作同时播放，不推迟下一张牌或下一个敌人的行动。
  ScheduleRoleInk(event, delay);
  switch (event.type) {
    case EventType::kTurnStart: {
      enemy_acting_ = event.detail == kEnemyPhaseText;
      // 回合交替时手牌整个换了一批（弃掉旧的、抽新的），即使新抽到的牌和
      // 刚弃掉的同名，也不能当成「留在手里没动」。
      hand_reset_ = true;
      ShowBanner(enemy_acting_ ? "敌方回合"
                               : "第" + ChineseNumber(event.value) + "回合",
                 delay);
      fx_time_ += kBannerGap;
      break;
    }
    case EventType::kEnemyAction:
      if (UnitView* actor = UnitByName(event.source)) {
        actor->PlayEnemyAction(delay);
      }
      fx_time_ += 0.2f;
      break;
    case EventType::kIntentChosen:
      // 旧招执行完再显示新招，跨过半血时也不能提前替换。
      unit_fx_until_[event.source] = fx_time_;
      break;
    case EventType::kCardPlayed:
      if (event.source == LocalPlayerName()) {
        card_fx_.push_back({event.detail, event.target, delay});
        hovered_card_ = -1;
      }
      // 这张牌第一次打出伤害时，出牌的人往前冲一下。
      lunge_source_ = event.source;
      fx_time_ += kCardFlightTime;
      break;
    case EventType::kAssist: {
      // 按座位找接牌者，避免两个相同角色的动效落在同一人身上。
      if (event.value < 0 ||
          static_cast<std::size_t>(event.value) >= player_views_.size()) break;
      auto* receiver = player_views_[static_cast<std::size_t>(event.value)];
      receiver->PlayInk(UnitView::Ink::Assist, delay);
      SpawnFloatText(float_layer_, event.detail,
                     receiver->HeadPosition() + cocos2d::Vec2(34, -33),
                     cocos2d::Color3B(244, 207, 139), 21.0f, delay);
      fx_time_ += 0.10f;
      break;
    }
    case EventType::kCardPassed:
      if (event.source == LocalPlayerName()) {
        card_fx_.push_back({event.detail, event.target, delay});
        hovered_card_ = -1;
      } else if (event.target == LocalPlayerName()) {
        if (const auto* receiver = UnitByName(event.target)) {
          SpawnFloatText(float_layer_, "接牌 · " + event.detail,
                         receiver->HeadPosition() + cocos2d::Vec2(0, 8),
                         cocos2d::Color3B(160, 217, 180), 19.0f, delay);
        }
      }
      break;
    case EventType::kItemUsed:
      // 墨丸打出伤害时，用它的人也往前冲一下；自己用的在顶部提示一句。
      lunge_source_ = event.source;
      if (event.source == LocalPlayerName()) {
        pending_notice_ = "用掉了【" + event.detail + "】";
      }
      fx_time_ += 0.12f;
      break;
    case EventType::kDamage:
    case EventType::kHpLost:
    case EventType::kPoisonTick: {
      SpawnEventText(event, delay);
      const bool heavy = event.value >= kHeavyHit;
      if (UnitView* target = UnitByName(event.target)) {
        if (event.value > 0) {
          target->PlayHit(delay, heavy);
        }
        if (event.type == EventType::kDamage) {
          target->PlayInk(event.value > 0 ? UnitView::Ink::Hit
                                         : UnitView::Ink::Guard, delay, heavy);
        }
      }
      if (event.type == EventType::kDamage && !lunge_source_.empty() &&
          event.source == lunge_source_) {
        if (UnitView* attacker = UnitByName(event.source)) {
          attacker->PlayLunge(std::max(0.0f, delay - 0.1f));
        }
        lunge_source_.clear();
      }
      unit_fx_until_[event.target] = fx_time_;
      fx_time_ += enemy_acting_ ? 0.26f : 0.1f;
      break;
    }
    case EventType::kHealed:
    case EventType::kBlockGained:
      SpawnEventText(event, delay);
      if (event.value > 0 && (event.type == EventType::kHealed ||
                              !role_ink_[event.target].ReplacesGuard(fx_time_))) {
        if (auto* target = UnitByName(event.target)) {
          target->PlayInk(event.type == EventType::kHealed ? UnitView::Ink::Heal
                                                          : UnitView::Ink::Guard,
                          delay);
        }
      }
      unit_fx_until_[event.target] = fx_time_;
      fx_time_ += enemy_acting_ ? 0.14f : 0.06f;
      break;
    case EventType::kUnitDied:
      if (UnitView* fallen = UnitByName(event.target)) {
        fallen->PlayDeath(delay + 0.12f);
      }
      unit_fx_until_[event.target] = fx_time_;
      fx_time_ += 0.3f;
      break;
    case EventType::kEnemySummoned:
      appear_at_[event.detail] = fx_time_;
      fx_time_ += 0.25f;
      break;
    case EventType::kPlayerLeft:
      // 有人掉线了：在顶部说一声，他的角色随后倒下（kUnitDied）。
      pending_notice_ = "【" + event.target + "】离开了战斗，其余的人接着打";
      break;
    default:
      break;
  }
  // 敌方回合的动作播完之前不接受操作（玩家自己出牌不用等）。
  if (enemy_acting_ || event.type == EventType::kTurnStart) {
    input_lock_until_ = fx_time_;
  }
}

void BattleScene::SpawnEventText(const BattleEvent& event, float delay) {
  std::string text;
  cocos2d::Color3B color = kDamageFloat;
  switch (event.type) {
    case EventType::kDamage:
      // 伤害全被护盾挡下时 value 是 0。
      text = event.value > 0 ? "-" + std::to_string(event.value) : "挡下";
      color = event.value > 0 ? kDamageFloat : kBlockFloat;
      break;
    case EventType::kHpLost:
      text = "-" + std::to_string(event.value);
      break;
    case EventType::kPoisonTick:
      text = "中毒 -" + std::to_string(event.value);
      color = kPoisonFloat;
      break;
    case EventType::kHealed:
      text = "+" + std::to_string(event.value);
      color = kHealFloat;
      break;
    case EventType::kBlockGained:
      text = "护盾 +" + std::to_string(event.value);
      color = kBlockFloat;
      break;
    default:
      return;
  }
  const UnitView* unit = UnitByName(event.target);
  if (unit == nullptr) {
    return;  // 例如刚被召唤出来、还没画过的敌人
  }
  // 同一角色同一批结算可能先后收到牌面护盾和护墨。纵向分行，
  // 让四人局最左边的角色也能完整看到每个数字。
  const int row = float_rows_[event.target]++ % 3;
  const float rise = row == 0 ? 0.0f : (row == 1 ? 34.0f : 65.0f);
  float shift = 0.0f;
  if (snapshot_.players.size() == 1 && snapshot_.enemies.size() == 1) {
    shift += unit->is_enemy() ? -120.0f : 120.0f;
  }
  const bool heavy = event.value >= kHeavyHit &&
                     event.type != EventType::kBlockGained &&
                     event.type != EventType::kHealed;
  // 多人局上方有字帖，护盾数值从下摆处飘起，避开脸和手中的灯。
  auto origin = unit->HeadPosition();
  if (event.type == EventType::kBlockGained && !unit->is_enemy() &&
      snapshot_.players.size() > 1) {
    origin = unit->getPosition() + cocos2d::Vec2(0, 23);
  }
  SpawnFloatText(float_layer_, text, origin + cocos2d::Vec2(shift, rise),
                 color, heavy ? 35.0f : 25.0f, delay);
}

void BattleScene::ShowBanner(const std::string& text, float delay) {
  // 一条横幅从左边滑进来，停一下，再从右边滑出去。
  const cocos2d::Size size(kScreenWidth, 72.0f);
  auto* strip = cocos2d::ui::Layout::create();
  strip->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
  strip->setContentSize(size);
  strip->setBackGroundColorType(
      cocos2d::ui::Layout::BackGroundColorType::SOLID);
  strip->setBackGroundColor(cocos2d::Color3B(12, 10, 9));
  strip->setBackGroundColorOpacity(170);
  auto* edge = cocos2d::DrawNode::create();
  const cocos2d::Color4F gold(0.84f, 0.70f, 0.38f, 0.8f);
  edge->drawSegment(cocos2d::Vec2(0.0f, 1.0f), cocos2d::Vec2(size.width, 1.0f),
                    1.0f, gold);
  edge->drawSegment(cocos2d::Vec2(0.0f, size.height - 1.0f),
                    cocos2d::Vec2(size.width, size.height - 1.0f), 1.0f, gold);
  strip->addChild(edge);
  auto* label = MakeTitle(text, 44.0f, kIntentText);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(size.width / 2, size.height / 2);
  strip->addChild(label);

  // 首领战把横幅放在状态栏与手牌之间，避免挡住出手和转阶笔触。
  const bool boss_fight = std::any_of(
      snapshot_.enemies.begin(), snapshot_.enemies.end(),
      [this](const EnemySnapshot& e) { return BossHint::Read(e, snapshot_).boss; });
  const float y = boss_fight ? 238.0f : 452.0f;
  strip->setPosition(cocos2d::Vec2(-kScreenWidth, y));
  strip->setVisible(false);
  banner_layer_->addChild(strip);
  strip->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay), cocos2d::Show::create(),
      cocos2d::EaseOut::create(
          cocos2d::MoveTo::create(0.16f, cocos2d::Vec2(0.0f, y)), 2.5f),
      cocos2d::DelayTime::create(0.36f),
      cocos2d::EaseIn::create(
          cocos2d::MoveTo::create(0.16f, cocos2d::Vec2(kScreenWidth, y)), 2.5f),
      cocos2d::RemoveSelf::create(), nullptr));
}

int BattleScene::HandIndexAt(const cocos2d::Vec2& point) const {
  // 使用该帧的实际位置、旋转和缩放。牌仍在抽取时不让鼠标抢走入场动画。
  const auto contains = [this, &point](std::size_t index) {
    if (index >= hand_panels_.size()) return false;
    auto* panel = hand_panels_[index];
    if (!panel->isVisible() || panel->getScale() < 0.96f) return false;
    const auto p = panel->convertToNodeSpace(point);
    return cocos2d::Rect(0, 0, kHandCardSize.width, kHandCardSize.height).containsPoint(p);
  };
  if (hovered_card_ >= 0 && contains(static_cast<std::size_t>(hovered_card_)))
    return hovered_card_;
  for (std::size_t i = hand_panels_.size(); i > 0; --i) {
    if (contains(i - 1)) return static_cast<int>(i - 1);
  }
  return -1;
}

void BattleScene::OnMouseMoved(const cocos2d::Vec2& position) {
  mouse_ = position;
  const int previous = hovered_card_;
  // 结算画面盖上来之后手牌不再跟着鼠标抬起。
  hovered_card_ = BattleIsOver() || disconnected_ || OverlayOpen()
                      ? -1
                      : HandIndexAt(position);
  if (hovered_card_ != previous) {
    PoseHandCard(previous, true);
    PoseHandCard(hovered_card_, true);
  }

  int enemy = -1;
  for (const auto& entry : enemy_views_) {
    if (entry.second->isVisible() && !entry.second->fallen() &&
        entry.second->Contains(position)) {
      enemy = entry.first;
    }
  }
  // 结算画面或者牌堆盖在上面时，场上的单位不再弹说明。
  const bool covered = OverlayOpen() || BattleIsOver() || disconnected_;
  hovered_enemy_ = hovered_card_ >= 0 || covered ? -1 : enemy;
  const int previous_player = hovered_player_;
  hovered_player_ = -1;
  if (hovered_card_ < 0 && hovered_enemy_ < 0 && !covered) {
    for (std::size_t i = 0; i < player_views_.size(); ++i) {
      if (player_views_[i]->Contains(position)) {
        hovered_player_ = static_cast<int>(i);
      }
    }
  }
  // 换目标后撤下上一名队友的报错，提示与当前箭头指向一致。
  if (!covered && pass_mode_ && selected_card_ >= 0 &&
      previous_player != hovered_player_) {
    ShowHint(DefaultHint(), false);
  }
  UpdateAim();
  UpdateTip();
}

void BattleScene::PoseHandCard(int index, bool animated) {
  if (index < 0 || static_cast<std::size_t>(index) >= hand_panels_.size()) {
    return;
  }
  const std::size_t i = static_cast<std::size_t>(index);
  cocos2d::Node* panel = hand_panels_[i];
  const HandSlot& slot = hand_slots_[i];
  const bool lifted = index == hovered_card_;
  // 指着的那张：摆正、放大、抬到能看全，压在别的牌上面，四周亮起光晕。
  const cocos2d::Vec2 position =
      lifted ? cocos2d::Vec2(slot.position.x, kHoverY) : slot.position;
  const float rotation = lifted ? 0.0f : slot.rotation;
  const float scale = lifted ? kHoverScale : 1.0f;
  panel->stopAllActions();
  panel->setVisible(true);
  panel->setLocalZOrder(lifted ? 100 : index);
  SetCardGlow(panel, lifted);
  if (!animated) {
    panel->setPosition(position);
    panel->setRotation(rotation);
    panel->setScale(scale);
    return;
  }
  constexpr float kTime = 0.12f;
  panel->runAction(cocos2d::EaseSineOut::create(cocos2d::Spawn::create(
      cocos2d::MoveTo::create(kTime, position),
      cocos2d::RotateTo::create(kTime, rotation),
      cocos2d::ScaleTo::create(kTime, scale), nullptr)));
}

void BattleScene::UpdateAim() {
  const bool item_aiming =
      SelectedItemNeedsTarget() &&
      static_cast<std::size_t>(selected_item_) < item_centers_.size();
  const bool card_aiming =
      !item_aiming && selected_card_ >= 0 &&
      static_cast<std::size_t>(selected_card_) < hand_slots_.size();
  const bool aiming = (item_aiming || card_aiming) && !BattleIsOver();
  // 选中的牌是给队友的（或者正要递出去）：箭头指向队友，不指向敌人。
  const bool ally_aiming = card_aiming && SelectedCardNeedsAlly();
  for (const auto& entry : enemy_views_) {
    entry.second->SetAimed(aiming && !ally_aiming &&
                           entry.first == hovered_enemy_);
  }
  for (std::size_t i = 0; i < player_views_.size(); ++i) {
    const int index = static_cast<int>(i);
    player_views_[i]->SetAimed(aiming && ally_aiming &&
                               index == hovered_player_ &&
                               CanAimAtAlly(index));
  }
  aim_node_->clear();
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  if (mouse_.x < 0 || mouse_.y < 0) return;
#endif
  if (!aiming) {
    return;
  }
  // 从选中的牌（或者选中的墨丸）到鼠标（或者鼠标指着的目标）画一条弯弯的
  // 箭头：一串由小到大的圆点，末端一个三角。指到敌人身上时变成红色，
  // 指到队友身上时变成绿色。
  const cocos2d::Vec2 from =
      item_aiming
          ? item_centers_[static_cast<std::size_t>(selected_item_)] +
                cocos2d::Vec2(0.0f, kPillSize / 2 + 4.0f)
          : hand_slots_[static_cast<std::size_t>(selected_card_)].position +
                cocos2d::Vec2(0.0f, kHandCardSize.height + 4.0f);
  cocos2d::Vec2 to = mouse_;
  bool locked = false;
  if (ally_aiming) {
    if (CanAimAtAlly(hovered_player_) &&
        static_cast<std::size_t>(hovered_player_) < player_views_.size()) {
      to = player_views_[static_cast<std::size_t>(hovered_player_)]
               ->BodyPosition();
      locked = true;
    }
  } else {
    const auto found = enemy_views_.find(hovered_enemy_);
    if (found != enemy_views_.end()) {
      to = found->second->BodyPosition();
      locked = true;
    }
  }
  if (to.y < from.y - 40.0f) {
    return;  // 鼠标还在手牌那一带，不画
  }
  // 墨丸离敌人近，弯得小一点。
  const cocos2d::Vec2 control(
      (from.x + to.x) / 2,
      std::max(from.y, to.y) + (item_aiming ? 60.0f : 150.0f));
  const cocos2d::Color4F color =
      !locked       ? cocos2d::Color4F(0.92f, 0.78f, 0.42f, 0.9f)
      : ally_aiming ? theme::kAllyAim
                    : cocos2d::Color4F(1.0f, 0.36f, 0.26f, 0.95f);
  const auto curve = [&](float t) {
    const float u = 1.0f - t;
    return from * (u * u) + control * (2.0f * u * t) + to * (t * t);
  };
  constexpr int kDots = 16;
  for (int i = 0; i < kDots; ++i) {
    const float t = static_cast<float>(i) / kDots;
    aim_node_->drawSolidCircle(curve(t), 3.0f + 4.0f * t, 0.0f, 12, color);
  }
  cocos2d::Vec2 direction = to - curve(0.94f);
  if (direction.getLengthSq() < 0.01f) {
    direction = cocos2d::Vec2(0.0f, -1.0f);
  }
  direction.normalize();
  const cocos2d::Vec2 side(-direction.y, direction.x);
  const cocos2d::Vec2 head[] = {to + direction * 10.0f,
                                to - direction * 16.0f + side * 14.0f,
                                to - direction * 16.0f - side * 14.0f};
  aim_node_->drawPolygon(head, 3, color, 0.0f, color);
}

void BattleScene::UpdateTip() {
  // 说明框放在哪：跟着鼠标、敌人脚下、角色旁边、指着的手牌旁边，或者
  // 墨丸那一排的左边。
  enum class Place {
    kCursor,
    kUnderEnemy,
    kBesidePlayer,
    kBesideCard,
    kBesidePills
  };
  Place place = Place::kCursor;
  std::string text;
  if (!OverlayOpen() && !BattleIsOver() && !disconnected_) {
    for (const HoverTip& tip : tips_) {
      if (tip.area.containsPoint(mouse_)) {
        text = tip.text;
      }
    }
    // 指着的是墨丸：说明放到旁边去，不盖住墨丸和下面的按钮。
    for (const cocos2d::Vec2& center : item_centers_) {
      if (!text.empty() && center.getDistance(mouse_) <= kPillSize / 2 + 6.0f) {
        place = Place::kBesidePills;
      }
    }
  }
  const auto found = enemy_views_.find(hovered_enemy_);
  // 正在选目标时不弹敌人的说明，免得挡住箭头。
  if (text.empty() && selected_card_ < 0 && !SelectedItemNeedsTarget() &&
      found != enemy_views_.end() &&
      static_cast<std::size_t>(hovered_enemy_) < snapshot_.enemies.size()) {
    const EnemySnapshot& enemy =
        snapshot_.enemies[static_cast<std::size_t>(hovered_enemy_)];
    if (enemy.alive) {
      const auto boss = BossHint::Read(enemy, snapshot_);
      text = "【" + enemy.name + "】下一步「" + enemy.intent.name + "」";
      if (!boss.broken) text += "：" + FormatIntent(enemy.intent, snapshot_);
      if (!boss.detail.empty()) text += "\n" + boss.detail;
      const std::string notes =
          StatusNotes(enemy.block, enemy.poison, enemy.strength, enemy.daze,
                      enemy.fracture);
      if (!notes.empty()) {
        text += "\n" + notes;
      }
      place = Place::kUnderEnemy;
    }
  }
  // 正在选队友时同样不弹角色的说明。
  if (text.empty() && hovered_player_ >= 0 && !SelectedCardNeedsAlly() &&
      static_cast<std::size_t>(hovered_player_) < snapshot_.players.size() &&
      static_cast<std::size_t>(hovered_player_) < player_views_.size()) {
    const PlayerSnapshot& player =
        snapshot_.players[static_cast<std::size_t>(hovered_player_)];
    // 角色的特性只在第一次用到时去内容库里取一次。
    auto note = mechanic_notes_.find(player.character_id);
    if (note == mechanic_notes_.end()) {
      std::string mechanic;
      try {
        mechanic = GameContent::Instance()
                       .CreateCharacter(player.character_id)
                       ->MechanicDescription();
      } catch (const std::exception&) {
        // 内容库里没有这个角色（测试用的角色）：只显示状态。
      }
      note = mechanic_notes_.emplace(player.character_id, mechanic).first;
    }
    text = "【" + player.name + "】" + note->second;
    if (!player.pass_skill.empty()) {
      text += "\n递牌 · " + player.pass_skill + "　队友出牌后" + player.pass_effect;
      if (player.alive && !player.ended_turn) {
        text += "\n能量 " + std::to_string(player.energy) + " · 手牌 " +
                std::to_string(player.hand.size()) + " · 已出 " +
                std::to_string(player.cards_played) + " 张";
        text += player.passed_card ? "\n已递牌" : "\n未递牌";
        text += player.assist_used ? " · 已获得援助" : " · 本回合尚可受援";
      }
    }
    const std::string notes =
        StatusNotes(player.block, player.poison, player.strength, player.daze,
                    player.fracture);
    if (!notes.empty()) {
      text += "\n" + notes;
    }
    // 三四个人时左上角只排得下自己的遗物，队友的写在这里。
    if (snapshot_.players.size() >= kCompactPartySize &&
        hovered_player_ != local_player() && !player.relics.empty()) {
      std::string relics;
      for (const RelicSnapshot& relic : player.relics) {
        relics += (relics.empty() ? "" : "、") + relic.name;
      }
      text += "\n遗物：" + relics;
    }
    place = Place::kBesidePlayer;
  }
  if (text.empty() && hovered_card_ >= 0 &&
      static_cast<std::size_t>(hovered_card_) < hand_slots_.size()) {
    const CardSnapshot& card =
        hand_slots_[static_cast<std::size_t>(hovered_card_)].card;
    text = KeywordNotes(card.description);
    const PlayerSnapshot* giver = PassSender(snapshot_, card);
    const auto& me = snapshot_.players[static_cast<std::size_t>(local_player())];
    if (pass_mode_ && !me.pass_skill.empty()) {
      text = "递出 · " + me.pass_skill + "\n队友打出后" + me.pass_effect +
             (giver ? "\n转递后只保留你的援助。" : "\n每名接牌者每回合限一次。");
    } else if (giver && !giver->pass_skill.empty()) {
      std::string note = giver->name + " · " + giver->pass_skill + "\n";
      if (me.assist_used) {
        note += "本回合已受援，这张牌仍能正常打出。";
      } else if (!card.playable) {
        note += "这张牌无法打出，不触发援助。";
      } else if (!CanAssistWith(*giver, card)) {
        note += "此牌不指定敌人，不消耗援助次数。";
      } else {
        note += "打出后" + giver->pass_effect + "。\n每回合只可受援一次。";
      }
      text = note + (text.empty() ? "" : "\n" + text);
    }
    const CopybookSnapshot& copybook = snapshot_.copybook;
    const bool wanted =
        copybook.active &&
        static_cast<std::size_t>(copybook.progress) <
            copybook.current.strokes.size() &&
        copybook.current.strokes[static_cast<std::size_t>(copybook.progress)] ==
            card.stroke;
    // 笔画只在正好该写这一笔时提醒，免得每张牌都弹一句同样的话。
    const std::string stroke = wanted ? StrokeNote(card.stroke, true) : "";
    if (!stroke.empty()) {
      text += (text.empty() ? "" : "\n") + stroke;
    }
    place = Place::kBesideCard;
  }
  if (text != tip_text_) {
    tip_text_ = text;
    tip_layer_->removeAllChildren();
    if (!text.empty()) {
      auto* label =
          MakeLabel(text, 14.0f, cocos2d::Color3B(236, 228, 210), kTipWidth);
      const cocos2d::Size size(kTipWidth + 20.0f,
                               label->getContentSize().height + 16.0f);
      cocos2d::ui::Layout* box = MakePanel(size, cocos2d::Color3B(28, 25, 22));
      label->setPosition(10.0f, 8.0f);
      box->addChild(label);
      tip_layer_->addChild(box);
      tip_layer_->setContentSize(size);
    }
  }
  if (!tip_text_.empty()) {
    // 放在鼠标右下方；靠近屏幕边缘时挪回来。
    const cocos2d::Size size = tip_layer_->getContentSize();
    float x = mouse_.x + 18.0f;
    float y = mouse_.y - size.height - 14.0f;
    if (y < 4.0f) {
      y = mouse_.y + 18.0f;
    }
    if (place == Place::kUnderEnemy) {
      // 敌人的说明放在它脚下那一列的下面，不挡血条和状态。
      x = found->second->getPositionX() - size.width / 2;
      y = kFloorY - kEnemyTipDrop - size.height;
    } else if (place == Place::kBesidePlayer) {
      // 角色的说明放在它右边、字帖下面。
      x = player_views_[static_cast<std::size_t>(hovered_player_)]
              ->getPositionX() +
          kPlayerTipShift;
      y = kPlayerTipTop - size.height;
    } else if (place == Place::kBesideCard) {
      // 牌的说明贴在放大的那张牌右边；右边放不下就放左边。
      const HandSlot& slot =
          hand_slots_[static_cast<std::size_t>(hovered_card_)];
      const float half = kHandCardSize.width * kHoverScale / 2 + 8.0f;
      x = slot.position.x + half;
      if (x + size.width > kCardTipRightLimit) {
        x = slot.position.x - half - size.width;
      }
      // 多人时利用角色下方的空隙，把较长的援助说明移到牌名上方。
      const bool show_assist = slot.card.passed_by != kNoTarget || pass_mode_;
      const float top = show_assist ? kFloorY - 83.0f
                                    : kHoverY + kHandCardSize.height * kHoverScale;
      y = top - size.height;
    } else if (place == Place::kBesidePills) {
      x = kPillRowX - size.width - 12.0f;
      y = kPillRowY - 6.0f;
    }
    x = std::max(4.0f, std::min(x, kScreenWidth - size.width - 4.0f));
    tip_layer_->setPosition(x, std::max(4.0f, y));
  }
}

// ---- 绘制 ----

void BattleScene::Refresh() {
  // 左上角的回合文字等场上的动作播完再换，和横幅对得上。
  const std::string phase = PhaseText(snapshot_);
  cocos2d::Label* label = turn_label_;
  turn_label_->stopAllActions();
  turn_label_->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(std::max(0.0f, fx_time_ - clock_)),
      cocos2d::CallFunc::create([label, phase] { label->setString(phase); }),
      nullptr));
  // 只保留鼠标正按住的控件层，敌人、队友、字帖和战报正常更新。
  const bool keep = !replace_controls_ && !disconnected_ &&
                    !BattleIsOver() && !OverlayOpen();
  const bool hold_hud = keep && PressedControl(hud_layer_);
  const bool hold_hand = keep && PressedControl(hand_layer_);
  const bool hold_actions = keep && PressedControl(action_layer_);
  refresh_after_press_ = hold_hud || hold_hand || hold_actions;
  replace_controls_ = false;
  RefreshUnits();
  if (!hold_hud) RefreshHud();
  if (!hold_hand) RefreshHand();
  RefreshCopybook();
  if (!hold_actions) RefreshActions();
  RefreshLog();
  RefreshResult();
  RefreshPileView();
  UpdateAim();
  UpdateTip();
}

void BattleScene::RefreshUnits() {
  const bool coop = snapshot_.players.size() > 1;
  const float settle = std::max(0.0f, fx_time_ - clock_);
  // 人数一场战斗里不变（有人离开只是角色倒下），所以站位只算一次。
  const std::size_t party =
      std::min<std::size_t>(snapshot_.players.size(), kMaxPlayers);
  const bool picking_ally = SelectedCardNeedsAlly() && !BattleIsOver();

  // 玩家站在左边。
  for (std::size_t i = 0; i < snapshot_.players.size(); ++i) {
    const PlayerSnapshot& player = snapshot_.players[i];
    if (i >= player_views_.size()) {
      UnitView* view =
          UnitView::Create(player.name, false, kPartyScale[party]);
      view->setPosition(
          kPartyFirstX[party] + static_cast<float>(i) * kPartyStep[party],
          kFloorY);
      const int index = static_cast<int>(i);
      view->set_on_click([this, index] { OnPlayerClicked(index); });
      stage_layer_->addChild(view);
      player_views_.push_back(view);
      views_by_name_[player.name] = view;
    }
    const bool is_local = static_cast<PlayerIndex>(i) == local_player();
    UnitFace face;
    face.name = player.name;
    face.alive = player.alive;
    face.hp = player.hp;
    face.max_hp = player.max_hp;
    face.block = player.block;
    face.poison = player.poison;
    face.strength = player.strength;
    face.daze = player.daze;
    face.fracture = player.fracture;
    face.energy = player.energy;
    face.column_width = kPartyColumn[party];
    if (coop) {
      const bool compact = party >= kCompactPartySize;
      if (compact) face.name = UnitBaseName(player.name);
      const std::string seat = compact ? SeatSuffix(player.name) : "";
      if (is_local) {
        face.caption = player.ended_turn ? "你 · 已结束" :
                       seat.empty() ? "你" : "你 · " + seat;
      } else {
        face.caption = AllyCaption(player, seat, pass_mode_);
      }
    }
    player_views_[i]->SetFace(face, TakeFaceDelay(player.name));
    // 正在选队友时，可以选的人脚下亮起光环。
    player_views_[i]->SetTargetable(picking_ally &&
                                    CanAimAtAlly(static_cast<int>(i)));
  }

  // 敌人站在右边，只给还活着的留位置；有人倒下或者被召唤出来时，
  // 其余的滑到新的位置。
  std::size_t alive_count = 0;
  for (const EnemySnapshot& enemy : snapshot_.enemies) {
    if (enemy.alive) {
      ++alive_count;
    }
  }
  const float area = kEnemyAreaRight - kEnemyAreaLeft;
  const float slot =
      alive_count == 0
          ? kEnemySlotMax
          : std::min(kEnemySlotMax, area / static_cast<float>(alive_count));
  const float first = (kEnemyAreaLeft + kEnemyAreaRight) / 2 -
                      slot * static_cast<float>(alive_count - 1) / 2;
  std::size_t slot_index = 0;
  for (std::size_t i = 0; i < snapshot_.enemies.size(); ++i) {
    const EnemySnapshot& enemy = snapshot_.enemies[i];
    const int index = static_cast<int>(i);
    const cocos2d::Vec2 target(first + slot * static_cast<float>(slot_index),
                               kFloorY);
    if (enemy.alive) {
      ++slot_index;
    }
    auto found = enemy_views_.find(index);
    if (found == enemy_views_.end()) {
      if (!enemy.alive) {
        continue;  // 接上战斗时已经倒下的，不用画
      }
      // 生命越多的敌人越大，首领明显大一圈；位置挤的时候不超过一格的宽度。
      float scale = 0.88f + static_cast<float>(enemy.max_hp) / 220.0f;
      // 招式名和图标还要上下浮动，给顶栏留出空间。
      scale = std::max(0.9f, std::min(scale, 1.15f));
      scale = std::min(scale, slot / 134.0f);
      UnitView* view = UnitView::Create(enemy.name, true, scale);
      view->setPosition(target);
      view->set_on_click([this, index] { OnEnemyClicked(index); });
      stage_layer_->addChild(view);
      const auto appear = appear_at_.find(enemy.name);
      if (appear != appear_at_.end()) {
        view->PlayAppear(std::max(0.0f, appear->second - clock_));
        // 等换位结束再从渊影脚边向新墨滴牵出一缕墨线。
        if (enemy.id == InkDrop::kId) {
          for (std::size_t j = 0; j < i; ++j) {
            const auto& source = snapshot_.enemies[j];
            if (!source.alive || source.id != AbyssShade::kId) continue;
            const cocos2d::Vec2 foot(0, 18);
            BossInk::Connect(stage_layer_, enemy_targets_.at(static_cast<int>(j)) + foot,
                             target + foot, settle + 0.23f);
            break;
          }
        }
        appear_at_.erase(appear);
      }
      found = enemy_views_.emplace(index, view).first;
      enemy_targets_[index] = target;
      views_by_name_[enemy.name] = view;
    }
    UnitView* view = found->second;
    if (enemy.alive && enemy_targets_[index].distance(target) > 0.5f) {
      enemy_targets_[index] = target;
      view->stopActionByTag(kSlideActionTag);
      cocos2d::Action* slide = cocos2d::Sequence::create(
          cocos2d::DelayTime::create(settle),
          cocos2d::EaseOut::create(cocos2d::MoveTo::create(0.25f, target),
                                   2.0f),
          nullptr);
      slide->setTag(kSlideActionTag);
      view->runAction(slide);
    }

    UnitFace face;
    face.name = enemy.name;
    face.alive = enemy.alive;
    face.hp = enemy.hp;
    face.max_hp = enemy.max_hp;
    face.block = enemy.block;
    face.poison = enemy.poison;
    face.strength = enemy.strength;
    face.daze = enemy.daze;
    face.fracture = enemy.fracture;
    face.has_intent = enemy.alive;
    face.intent = enemy.intent;
    face.boss = BossHint::Read(enemy, snapshot_);
    face.column_width = std::min(150.0f, slot - 20.0f);
    if (coop && enemy.intent.damage > 0) {
      const PlayerIndex who = enemy.intent.target_player;
      if (who == kNoTarget) {
        face.intent_target = "打全体";
      } else if (who >= 0 &&
                 static_cast<std::size_t>(who) < snapshot_.players.size()) {
        face.intent_target =
            "打" + snapshot_.players[static_cast<std::size_t>(who)].name;
      }
    }
    float delay = TakeFaceDelay(enemy.name);
    // 飞牌到位后才亮起最后一段月轮，或揭去封简。
    if (face.boss.sign != BossHint::Sign::kNone && !enemy_acting_) {
      delay = std::max(delay, settle);
    }
    view->SetFace(face, delay);
    view->SetTargetable(
        enemy.alive &&
        ((selected_card_ >= 0 && !picking_ally) || SelectedItemNeedsTarget()) &&
        !BattleIsOver());
  }
}

void BattleScene::RefreshHud() {
  hud_layer_->removeAllChildren();
  tips_.clear();
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (local >= snapshot_.players.size()) {
    return;
  }
  const PlayerSnapshot& me = snapshot_.players[local];

  // 玉石与数字分层，点数始终来自当前快照。
  auto* energy = cocos2d::Node::create();
  energy->setPosition(kDrawPilePosition.x, 179);
  if (auto* jade = MakeJadePart(JadePart::Orb, cocos2d::Size(84, 84))) {
    if (me.energy <= 0) jade->setColor({148, 154, 152});
    energy->addChild(jade);
  } else {
    auto* disc = cocos2d::DrawNode::create();
    disc->drawSolidCircle({0, 0}, 40, 0, 64, {0.82f, 0.69f, 0.44f, 1});
    disc->drawSolidCircle({0, 0}, 37, 0, 64,
        cocos2d::Color4F(me.energy > 0 ? kEnergyColor : theme::kAsh));
    energy->addChild(disc);
  }
  auto* value = MakeTitle(std::to_string(me.energy), 44, {255, 242, 210});
  value->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  value->enableOutline({24, 42, 36, 220}, 1);
  FitLabelWidth(value, 54);
  energy->addChild(value);
  hud_layer_->addChild(energy);
  if (pulse_energy_) {
    pulse_energy_ = false;
    energy->runAction(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(0.07f, 1.12f),
        cocos2d::EaseSineOut::create(cocos2d::ScaleTo::create(0.13f, 1.0f)),
        nullptr));
  }
  auto* energy_caption = MakeLabel("能量", 13.0f, kIntentText);
  energy_caption->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_TOP);
  energy_caption->setPosition(kDrawPilePosition.x, 133.0f);
  hud_layer_->addChild(energy_caption);

  const auto add_pile = [this](const cocos2d::Vec2& center, int count,
                               const std::string& name, const std::string& tip,
                               PileView view) {
    // 三张叠在一起的牌背，上面写张数。
    const cocos2d::Size size(46.0f, 62.0f);
    for (int layer = 2; layer >= 0; --layer) {
      cocos2d::DrawNode* back = MakeRoundedBox(
          size, 6.0f, cocos2d::Color4F(0.23f, 0.20f, 0.18f, 1.0f), 1.0f,
          cocos2d::Color4F(0.93f, 0.90f, 0.81f, 0.55f));
      const float shift = static_cast<float>(layer) * 3.0f;
      back->setPosition(center.x - size.width / 2 + shift - 3.0f,
                        center.y - size.height / 2 + shift - 3.0f);
      hud_layer_->addChild(back);
    }
    auto* number = MakeLabel(std::to_string(count), 22.0f);
    number->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    number->setPosition(center.x - 3.0f, center.y - 3.0f);
    hud_layer_->addChild(number);
    auto* caption = MakeLabel(name, 12.0f, kDimText);
    caption->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_TOP);
    caption->setPosition(center.x, center.y - size.height / 2 - 5.0f);
    hud_layer_->addChild(caption);
    const cocos2d::Rect area(center.x - 32.0f, center.y - 54.0f, 64.0f, 96.0f);
    tips_.push_back({area, tip});
    // 透明的一块，点它就打开这个牌堆。
    auto* hit = cocos2d::ui::Layout::create();
    hit->setContentSize(area.size);
    hit->setPosition(area.origin);
    hit->setTouchEnabled(true);
    hit->addClickEventListener([this, view](cocos2d::Ref* /*sender*/) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
      if (touch_previewed_) return;
#endif
      has_pending_pile_view_ = true;
      pending_pile_view_ = view;
    });
    hud_layer_->addChild(hit);
  };
  add_pile(kDrawPilePosition, me.draw_pile_size, "抽牌堆",
           "抽牌堆：每回合开始从这里抽牌。抽完了就把弃牌堆洗回来。点一下看里面"
           "有什么。",
           PileView::kDraw);
  std::string discard_tip =
      "弃牌堆：打出的牌和回合结束时剩下的手牌放到这里。点一下看里面有什么。";
  if (me.exhaust_pile_size > 0) {
    discard_tip += "另有 " + std::to_string(me.exhaust_pile_size) +
                   " 张牌已经消耗，这场战斗不会再抽到。";
    auto* exhausted = MakeLabel(
        "已消耗 " + std::to_string(me.exhaust_pile_size), 12.0f, kDimText);
    exhausted->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_BOTTOM);
    exhausted->setPosition(kDiscardPilePosition.x,
                           kDiscardPilePosition.y + 40.0f);
    hud_layer_->addChild(exhausted);
  }
  add_pile(kDiscardPilePosition, me.discard_pile_size, "弃牌堆", discard_tip,
           PileView::kDiscard);

  // 右边、「结束回合」上面：自己的墨丸。点一下选中，再点一下用掉。
  item_centers_.clear();
  if (!me.items.empty()) {
    auto* caption = MakeLabel("墨丸", 13.0f, kDimText);
    caption->setPosition(kPillRowX, kPillRowY + kPillSize + 6.0f);
    hud_layer_->addChild(caption);
  }
  for (std::size_t i = 0; i < me.items.size(); ++i) {
    const ItemSnapshot& item = me.items[i];
    const cocos2d::Vec2 origin(
        kPillRowX + static_cast<float>(i) * (kPillSize + 12.0f), kPillRowY);
    const bool selected = static_cast<int>(i) == selected_item_;
    cocos2d::Node* pill = MakePill(item.id, item.name, kPillSize, selected);
    pill->setPosition(origin);
    hud_layer_->addChild(pill);
    item_centers_.push_back(origin +
                            cocos2d::Vec2(kPillSize / 2, kPillSize / 2));
    const cocos2d::Rect area(origin.x - 4.0f, origin.y - 4.0f, kPillSize + 8.0f,
                             kPillSize + 8.0f);
    tips_.push_back({area, PillTip(item.name, item.description,
                                   item.target_type == TargetType::kSingleEnemy
                                       ? "点一下选中，再点一个敌人使用"
                                       : "点一下选中，再点一下使用")});
    auto* hit = cocos2d::ui::Layout::create();
    hit->setContentSize(area.size);
    hit->setPosition(area.origin);
    hit->setTouchEnabled(!reconnecting_);
    const int index = static_cast<int>(i);
    const int shown = AimOptions(snapshot_, local, item.target_type).only_target();
    hit->addClickEventListener([this, index, shown](cocos2d::Ref*) {
      OnItemClicked(index, shown);
    });
    hud_layer_->addChild(hit);
  }

  // 左上角一排遗物小印，鼠标移上去看效果。双人时队友的排在后面；三四个
  // 人时排不下，只画自己的，队友的在鼠标停到他身上时的说明里。
  float x = 20.0f;
  constexpr float kRelicSide = 26.0f;
  constexpr float kRelicY = 644.0f;
  const bool own_relics_only = snapshot_.players.size() >= kCompactPartySize;
  for (std::size_t i = 0; i < snapshot_.players.size(); ++i) {
    // 先画自己的，再画队友的。
    const std::size_t who = i == 0 ? local : (i <= local ? i - 1 : i);
    const PlayerSnapshot& player = snapshot_.players[who];
    if (player.relics.empty() || (own_relics_only && who != local)) {
      continue;
    }
    if (who != local) {
      auto* mate = MakeLabel("队友", 13.0f, kDimText);
      mate->setPosition(x + 6.0f, kRelicY + 5.0f);
      hud_layer_->addChild(mate);
      x += mate->getContentSize().width + 12.0f;
    }
    for (const RelicSnapshot& relic : player.relics) {
      const std::string glyph = relic.name.substr(0, Utf8Length(relic.name));
      cocos2d::Node* seal = MakeSeal(
          glyph, kRelicSide, who == local ? kRelicColor : kMateRelicColor);
      seal->setPosition(x, kRelicY);
      hud_layer_->addChild(seal);
      tips_.push_back({cocos2d::Rect(x, kRelicY, kRelicSide, kRelicSide),
                       "【" + relic.name + "】" + relic.description});
      x += kRelicSide + 5.0f;
    }
    x += 10.0f;
  }
}

BattleScene::HandSlot BattleScene::LayoutHandSlot(std::size_t index,
                                                  std::size_t count,
                                                  bool selected) const {
  const HandLayout pose(index, count, selected);
  HandSlot slot;
  slot.position.set(pose.x, pose.y);
  slot.rotation = pose.rotation;
  return slot;
}

void BattleScene::SpawnCardGhost(const HandSlot& from,
                                 const cocos2d::Vec2& target, float delay) {
  // 一张不能点的牌，从它原来的位置飞向目标，边飞边缩小，到了就消失。
  cocos2d::ui::Layout* ghost = MakeHandCard(FaceOf(from.card), kHandCardSize);
  ghost->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
  ghost->setPosition(from.position);
  ghost->setRotation(from.rotation);
  ghost->setScale(from.scale);
  ghost->setCascadeOpacityEnabled(true);
  card_fx_layer_->addChild(ghost);
  constexpr float kTime = kCardFlightTime;
  constexpr float kEndScale = 0.2f;
  const cocos2d::Vec2 end =
      target - cocos2d::Vec2(0.0f, kHandCardSize.height * kEndScale / 2);
  // 从实际抬起的位置沿浅弧落向目标，最后一小段淡出。
  const auto travel = end - from.position;
  cocos2d::ccBezierConfig arc;
  arc.controlPoint_1 = from.position + travel * 0.27f + cocos2d::Vec2(0, 36);
  arc.controlPoint_2 = from.position + travel * 0.76f + cocos2d::Vec2(0, 28);
  arc.endPosition = end;
  ghost->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay),
      cocos2d::Spawn::create(
          cocos2d::EaseSineInOut::create(cocos2d::BezierTo::create(kTime, arc)),
          cocos2d::ScaleTo::create(kTime, kEndScale),
          cocos2d::RotateTo::create(kTime, 0.0f),
          cocos2d::Sequence::create(cocos2d::DelayTime::create(kTime * 0.65f),
                                    cocos2d::FadeOut::create(kTime * 0.35f), nullptr),
          nullptr),
      cocos2d::RemoveSelf::create(), nullptr));
}

void BattleScene::RefreshHand() {
  // 上一次摆好的手牌：用来判断哪些牌是留下来的（滑到新位置）、哪些是新
  // 抽到的（从抽牌堆飞进来）、哪些离开了手里（飞向目标或弃牌堆）。
  std::vector<HandSlot> old = std::move(hand_slots_);
  for (std::size_t i = 0; i < old.size() && i < hand_panels_.size(); ++i) {
    auto* visible = hand_panels_[i];
    if (!visible->isVisible()) continue;
    old[i].position = visible->getPosition();
    old[i].rotation = visible->getRotation();
    old[i].scale = visible->getScale();
  }
  hand_slots_.clear();
  hand_layer_->removeAllChildren();
  hand_panels_.clear();
  // 回合交替过：旧牌全部算弃掉，新牌全部算刚抽到。
  std::vector<bool> used(old.size(), false);
  const bool reset = hand_reset_;
  hand_reset_ = false;

  // 自己刚打出或递出的牌：飞向目标（没有目标就飞到场地中间）。
  for (const CardFx& fx : card_fx_) {
    int from = -1;
    if (last_used_index_ >= 0 &&
        static_cast<std::size_t>(last_used_index_) < old.size() &&
        !used[static_cast<std::size_t>(last_used_index_)] &&
        old[static_cast<std::size_t>(last_used_index_)].card.name ==
            fx.card_name) {
      from = last_used_index_;
    }
    for (std::size_t j = 0; from < 0 && j < old.size(); ++j) {
      if (!used[j] && old[j].card.name == fx.card_name) {
        from = static_cast<int>(j);
      }
    }
    if (from < 0) {
      continue;
    }
    used[static_cast<std::size_t>(from)] = true;
    const UnitView* unit = UnitByName(fx.target);
    SpawnCardGhost(old[static_cast<std::size_t>(from)],
                   unit != nullptr ? unit->BodyPosition() : kStageCenter,
                   fx.delay);
  }
  card_fx_.clear();
  if (!input_.busy()) last_used_index_ = -1;

  const std::size_t local = static_cast<std::size_t>(local_player());
  if (local >= snapshot_.players.size()) {
    return;
  }
  const PlayerSnapshot& me = snapshot_.players[local];
  // 字帖现在要写的那一笔；没有字帖时是 kNone，哪张牌都不会高亮。
  Stroke wanted = Stroke::kNone;
  const CopybookSnapshot& copybook = snapshot_.copybook;
  if (copybook.active && static_cast<std::size_t>(copybook.progress) <
                             copybook.current.strokes.size()) {
    wanted =
        copybook.current.strokes[static_cast<std::size_t>(copybook.progress)];
  }
  // 新抽到的牌等场上的动作播完再飞进来，一张接一张。
  const float settle = std::max(0.0f, fx_time_ - clock_);
  int drawn = 0;
  if (BattleIsOver() || hovered_card_ >= static_cast<int>(me.hand.size())) {
    hovered_card_ = -1;
  }
  for (std::size_t i = 0; i < me.hand.size(); ++i) {
    const CardSnapshot& card = me.hand[i];
    CardFace face = FaceOf(card);
    face.selected = static_cast<int>(i) == selected_card_;
    face.dimmed = DimHandCard(card, me.energy, pass_mode_);
    face.stroke_wanted = card.stroke != Stroke::kNone && card.stroke == wanted;

    cocos2d::ui::Layout* panel = MakeHandCard(face, kHandCardSize);
    const PlayerSnapshot* giver = PassSender(snapshot_, card);
    if (giver && !giver->pass_skill.empty()) {
      const bool available = !me.assist_used && card.playable &&
                             CanAssistWith(*giver, card);
      AddPassSeal(panel, giver->pass_skill, available);
    }
    panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
    HandSlot slot = LayoutHandSlot(i, me.hand.size(), face.selected);
    slot.card = card;
    const AimOptions shown(snapshot_, local, card.target_type);
    slot.shown_target = shown.only_target();
    slot.had_ally = card.target_type == TargetType::kAlly && !shown.empty();

    const int hand_index = static_cast<int>(i);
    AddPressFeedback(panel);
    panel->setTouchEnabled(!reconnecting_);
    panel->addClickEventListener([this, hand_index](cocos2d::Ref* sender) {
      // 面板已按显示层级命中，不能用刷新前缓存的悬停下标替代。
      if (static_cast<cocos2d::ui::Layout*>(sender)->getScale() >= 0.96f)
        OnCardClicked(hand_index);
    });
    hand_layer_->addChild(panel, hand_index);
    hand_panels_.push_back(panel);
    hand_slots_.push_back(slot);

    int from = -1;
    for (std::size_t j = 0; !reset && from < 0 && j < old.size(); ++j) {
      if (!used[j] && old[j].card.id == card.id &&
          old[j].card.passed_by == card.passed_by &&
          old[j].card.upgraded == card.upgraded) {
        from = static_cast<int>(j);
      }
    }
    if (hand_index == hovered_card_ && from >= 0) {
      used[static_cast<std::size_t>(from)] = true;
      PoseHandCard(hand_index, false);
    } else if (from >= 0) {
      used[static_cast<std::size_t>(from)] = true;
      const HandSlot& before = old[static_cast<std::size_t>(from)];
      panel->setPosition(before.position);
      panel->setRotation(before.rotation);
      if (before.position.distance(slot.position) > 0.5f ||
          std::abs(before.rotation - slot.rotation) > 0.1f ||
          std::abs(before.scale - 1.0f) > 0.01f) {
        panel->setScale(before.scale);
        panel->runAction(cocos2d::EaseSineOut::create(cocos2d::Spawn::create(
            cocos2d::MoveTo::create(0.12f, slot.position),
            cocos2d::RotateTo::create(0.12f, slot.rotation),
            cocos2d::ScaleTo::create(0.12f, 1.0f), nullptr)));
      }
    } else {
      panel->setPosition(kDrawPilePosition);
      panel->setScale(0.2f);
      panel->setRotation(-30.0f);
      panel->setVisible(false);
      panel->runAction(cocos2d::Sequence::create(
          cocos2d::DelayTime::create(settle +
                                     0.05f * static_cast<float>(drawn)),
          cocos2d::Show::create(),
          cocos2d::Spawn::create(
              cocos2d::EaseOut::create(
                  cocos2d::MoveTo::create(0.2f, slot.position), 2.0f),
              cocos2d::ScaleTo::create(0.2f, 1.0f),
              cocos2d::RotateTo::create(0.2f, slot.rotation), nullptr),
          nullptr));
      ++drawn;
    }
  }

  // 剩下没对上的旧牌是回合结束时弃掉的：飞进弃牌堆。
  int discarded = 0;
  for (std::size_t j = 0; j < old.size(); ++j) {
    if (!used[j]) {
      SpawnCardGhost(old[j], kDiscardPilePosition,
                     0.03f * static_cast<float>(discarded));
      ++discarded;
    }
  }
}

void BattleScene::RefreshCopybook() {
  copybook_layer_->removeAllChildren();
  const CopybookSnapshot& book = snapshot_.copybook;
  // 三四个人时用矮一些的样子：顶边不动，下面让出玩家的头。
  const bool compact = snapshot_.players.size() >= kCompactPartySize;
  const cocos2d::Size size(330.0f, compact ? 94.0f : 130.0f);
  const float title_y = size.height - 22.0f;
  cocos2d::ui::Layout* panel = MakePanel(size, kCopybookColor);
  panel->setPosition(kCopybookPosition +
                     cocos2d::Vec2(0.0f, 130.0f - size.height));
  if (snapshot_.enemies.size() == 1 && snapshot_.players.size() == 1)
    panel->setPositionX(475);
  copybook_layer_->addChild(panel);
  const cocos2d::Color3B muted(90, 79, 63), red(167, 46, 31);
  for (float x : {-5.0f, size.width}) {
    auto* roller = MakePanel(cocos2d::Size(5, size.height+8),
                             cocos2d::Color3B(110, 76, 48));
    roller->setPosition(cocos2d::Vec2(x, -4));
    panel->addChild(roller);
  }

  auto* title = MakeLabel("字帖", 14.0f, muted);
  title->setPosition(10.0f, title_y);
  panel->addChild(title);

  if (!book.active) {
    auto* empty = MakeLabel("牌组里的笔画凑不出字", 15.0f, muted);
    empty->setPosition(10.0f, size.height / 2 - 10.0f);
    panel->addChild(empty);
    return;
  }

  auto* count =
      MakeLabel("已写成 " + std::to_string(book.completed_count) + " 个字",
                13.0f, muted);
  count->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
  count->setPosition(size.width - 10.0f, title_y);
  panel->addChild(count);

  // 左边：宣纸色的格子里是正在写的字。
  const float box_side = compact ? 58.0f : 76.0f;
  cocos2d::ui::Layout* box =
      MakePanel(cocos2d::Size(box_side, box_side), kPaperColor);
  box->setPosition(cocos2d::Vec2(10.0f, compact ? 8.0f : 26.0f));
  panel->addChild(box);
  auto* glyph = MakeLabel(book.current.name, compact ? 46.0f : 60.0f, kInkColor);
  glyph->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  glyph->setPosition(box_side / 2, box_side / 2);
  box->addChild(glyph);

  // 右边第一行：笔顺。写过的是青色，下一笔是朱红色并且下面有一道线，
  // 还没轮到的是灰色。
  const float stroke_left = box_side + 22.0f;
  const float stroke_step = 30.0f;
  const float stroke_y = compact ? 44.0f : 80.0f;
  for (std::size_t i = 0; i < book.current.strokes.size(); ++i) {
    const bool written = static_cast<int>(i) < book.progress;
    const bool next = static_cast<int>(i) == book.progress;
    const float x = stroke_left + static_cast<float>(i) * stroke_step;
    auto* stroke = MakeTitle(ToName(book.current.strokes[i]), 22.0f,
                             written ? kWrittenStrokeText
                             : next  ? red
                                     : muted);
    stroke->setPosition(x, stroke_y);
    panel->addChild(stroke);
    if (next) {
      cocos2d::ui::Layout* underline =
          MakePanel(cocos2d::Size(22.0f, 3.0f), red);
      underline->setPosition(cocos2d::Vec2(x - 1.0f, stroke_y - 5.0f));
      panel->addChild(underline);
    }
  }

  if (compact) {
    // 矮的样子：效果只留两行小字，下一个字写在标题那一行。
    auto* effect = MakeLabel("写成：" + book.current.effect, 12.0f,
                             kInkColor,
                             size.width - stroke_left - 10.0f);
    effect->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    effect->setPosition(stroke_left, stroke_y - 8.0f);
    panel->addChild(effect);
    if (!book.next.name.empty()) {
      auto* next = MakeLabel("下一个字：" + book.next.name, 12.0f, muted);
      next->setPosition(stroke_left, title_y + 1.0f);
      panel->addChild(next);
    }
    return;
  }

  auto* effect = MakeLabel("写成：" + book.current.effect, 13.0f,
                           kInkColor, size.width - 108.0f);
  effect->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  effect->setPosition(stroke_left, 70.0f);
  panel->addChild(effect);

  if (!book.next.name.empty()) {
    auto* next = MakeLabel("下一个字：" + book.next.name + "（" +
                               StrokeSequenceText(book.next.strokes) + "）",
                           12.0f, muted);
    next->setPosition(stroke_left, 6.0f);
    panel->addChild(next);
  }
}

void BattleScene::RefreshActions() {
  action_layer_->removeAllChildren();
  // 右下角、弃牌堆上面：「结束回合」；双人时它上面再多一个「递牌」。
  const auto local = static_cast<std::size_t>(local_player());
  const bool ended = local < snapshot_.players.size() &&
                     (snapshot_.players[local].ended_turn ||
                      !snapshot_.players[local].alive);
  const cocos2d::Size size(200.0f, 50.0f);
  const bool pending = input_.waiting() && wait_notice_;
  const bool blocked = ended || reconnecting_ || pending || disconnected_;
  cocos2d::ui::Layout* end_turn = MakeButton(
      reconnecting_ ? "正在重连" : pending ? input_.PendingLabel() :
          ended ? "等待队友" :
          end_turn_armed_ ? "确定结束？" : "结束回合", size,
      blocked ? kDisabledButtonColor :
          end_turn_armed_ ? kSelectedCardColor : cocos2d::Color3B(150, 60, 44),
      [this] { OnEndTurnClicked(); });
  end_turn->setTouchEnabled(!blocked);
  end_turn->setPosition(cocos2d::Vec2(HandLayout::kActionLeft, 136.0f));
  action_layer_->addChild(end_turn);
  if (snapshot_.players.size() < 2) {
    return;
  }

  const bool passed =
      local < snapshot_.players.size() && snapshot_.players[local].passed_card;
  const PassOptions options(snapshot_, local);
  const bool available = !blocked && CanPassCard();
  const std::string text = pass_mode_ ? "取消递牌" : passed ? "已递牌"
                         : ended ? "递牌" : options.label();
  const cocos2d::Color3B color = pass_mode_ ? kSelectedCardColor
                               : available ? kPassButtonColor
                                           : kDisabledButtonColor;
  cocos2d::ui::Layout* pass = MakeButton(text, cocos2d::Size(200.0f, 44.0f),
                                         color, [this] { OnPassClicked(); });
  pass->setTouchEnabled(!blocked && (available || pass_mode_));
  pass->setPosition(cocos2d::Vec2(HandLayout::kActionLeft, 196.0f));
  action_layer_->addChild(pass);
}

void BattleScene::RefreshLog() {
  if (snapshot_.players.empty()) {
    return;
  }
  const float height =
      snapshot_.players.size() > 1 ? kLogHeightCoop : kLogHeightSolo;
  if (log_label_ == nullptr) {
    // 第一次拿到快照、知道是单人还是双人之后才建面板。
    cocos2d::ui::Layout* panel =
        MakePanel(cocos2d::Size(kLogWidth, height), kPanelColor);
    panel->setPosition(kLogPosition);
    panel->setBackGroundColorOpacity(190);
    log_layer_->addChild(panel);
    log_label_ = MakeLabel("", 14.0f, cocos2d::Color3B(215, 215, 220),
                           kLogWidth - 2.0f * kLogPadding);
    log_label_->setPosition(kLogPadding, kLogPadding);
    panel->addChild(log_label_);
  }
  // 只显示放得下的最新几条：一条记录可能折成两行，所以从全部开始，
  // 放不下就去掉最旧的一条再量一次。
  const float room = height - 2.0f * kLogPadding;
  for (std::size_t first = 0; first < log_lines_.size(); ++first) {
    std::string text;
    for (std::size_t i = first; i < log_lines_.size(); ++i) {
      if (!text.empty()) {
        text += "\n";
      }
      text += log_lines_[i];
    }
    log_label_->setString(text);
    if (log_label_->getContentSize().height <= room) {
      return;
    }
  }
}

void BattleScene::RefreshResult() {
  result_layer_->removeAllChildren();
  if (!BattleIsOver() && !disconnected_) {
    return;
  }
  // 最后一击的动作（敌人倒下、飘字）播完再盖上结算画面。
  if (!disconnected_ && clock_ < fx_time_ + kResultPause) {
    result_waiting_ = true;
    return;
  }

  // 半透明遮罩，同时挡住下面的手牌和按钮。
  cocos2d::ui::Layout* mask = MakePanel(
      cocos2d::Size(kScreenWidth, kScreenHeight), cocos2d::Color3B::BLACK);
  mask->setBackGroundColorOpacity(170);
  mask->setTouchEnabled(true);
  result_layer_->addChild(mask);

  std::string title_text;
  cocos2d::Color3B title_color = kErrorText;
  if (BattleIsOver()) {
    const bool victory = snapshot_.phase == BattlePhase::kVictory;
    title_text = victory ? "胜利" : "失败";
    title_color = victory ? kIntentText : kErrorText;
  } else {
    title_text = "连接已断开";
  }
  auto* title = MakeLabel(title_text, 80.0f, title_color);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  title->setPosition(kScreenWidth / 2, 450.0f);
  result_layer_->addChild(title);

  std::string detail = "共 " + std::to_string(snapshot_.turn_number) + " 回合";
  if (disconnected_) {
    detail = online_.session->refusal();
    if (detail.empty()) {
      detail = online_.session->is_dedicated()
                   ? "与服务器断开。请等队友回到房间，再用房号加入。"
                   : "与房主断开。请等房主回到房间，再从局域网联机加入。";
    }
    const auto& code = online_.session->room_code();
    if (!code.empty()) detail += "　房间号 " + code;
  } else if (is_online() && !on_finished_ &&
             !online_.session->can_return_to_lobby()) {
    detail += "    等待房主返回房间";
  }
  auto* detail_label = MakeLabel(detail, 24.0f);
  detail_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  FitLabelWidth(detail_label, 1100.0f);
  detail_label->setPosition(kScreenWidth / 2, 370.0f);
  result_layer_->addChild(detail_label);

  const cocos2d::Size button_size(240.0f, 60.0f);
  const cocos2d::Vec2 left_position(kScreenWidth / 2 - 260.0f, 250.0f);
  const cocos2d::Vec2 right_position(kScreenWidth / 2 + 20.0f, 250.0f);
  const cocos2d::Vec2 middle_position(kScreenWidth / 2 - 120.0f, 250.0f);

  // 冒险模式：只有一个「继续」，胜利去选牌或地图，失败去结算。
  // 联机冒险里断线了就没有「继续」，只剩下面的「离开」。
  if (on_finished_ && !disconnected_) {
    cocos2d::ui::Layout* next =
        MakeButton("继续", button_size, cocos2d::Color3B(74, 118, 80), [this] {
          if (leaving_) {
            return;
          }
          leaving_ = true;
          // 回调里会切换场景。本场景要到下一帧才销毁，这里继续用成员是安全的。
          on_finished_(snapshot_);
        });
    next->setPosition(middle_position);
    result_layer_->addChild(next);
    return;
  }

  // 左边的按钮：单机是「再来一场」；联机时房主有「返回房间」，
  // 连着独立服务器时两个人都有；连着房主的客机和断线时没有。
  bool has_left_button = false;
  if (!is_online()) {
    cocos2d::ui::Layout* again =
        MakeButton("再来一场", button_size, cocos2d::Color3B(74, 118, 80), [] {
          cocos2d::Director::getInstance()->replaceScene(
              BattleSetupScene::create());
        });
    again->setPosition(left_position);
    result_layer_->addChild(again);
    has_left_button = true;
  } else if (!disconnected_ && !reconnecting_ && online_.session->can_return_to_lobby()) {
    // 只通知会话；下一帧 UpdateOnline 发现状态变了再切换场景。
    // 另一边收到主机发来的房间状态后也会自己切回房间。
    const std::shared_ptr<OnlineSession> session = online_.session;
    cocos2d::ui::Layout* back =
        MakeButton("返回房间", button_size, cocos2d::Color3B(74, 118, 80),
                   [session] { session->ReturnToLobby(); });
    back->setPosition(left_position);
    result_layer_->addChild(back);
    has_left_button = true;
  }

  cocos2d::ui::Layout* menu = MakeButton(
      is_online() ? "离开" : "返回主菜单", button_size,
      cocos2d::Color3B(84, 76, 66), [this] {
        leaving_ = true;
        // 联机时本场景销毁后会话析构，连接随之关闭。
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  menu->setPosition(has_left_button ? right_position : middle_position);
  result_layer_->addChild(menu);
}

// ---- 操作 ----

void BattleScene::OnCardClicked(int hand_index) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  if (touch_previewed_) return;
#endif
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (BattleIsOver() || OverlayOpen() || local >= snapshot_.players.size() ||
      InputLocked()) {
    return;
  }
  const std::vector<CardSnapshot>& hand = snapshot_.players[local].hand;
  if (hand_index < 0 || static_cast<std::size_t>(hand_index) >= hand.size()) {
    return;
  }
  const CardSnapshot& card = hand[static_cast<std::size_t>(hand_index)];

  end_turn_armed_ = false;
  selected_item_ = -1;

  // 已知无法出牌时立即提示，避免让玩家先选目标再等服务器拒绝。递牌不耗能。
  if (DimHandCard(card, snapshot_.players[local].energy, pass_mode_)) {
    OnCommandRejected(card.playable ? RejectReason::kNotEnoughEnergy
                                    : RejectReason::kUnplayable);
    return;
  }

  // 先处理取消。即使队友刚好击倒了一个目标，再点已选中的牌也只会放下它。
  if (selected_card_ == hand_index) {
    selected_card_ = -1;
    ShowHint(DefaultHint(), false);
    MarkDirty();
    return;
  }

  if (pass_mode_) {
    const PassOptions options(snapshot_, local);
    if (options.count() == 0) {
      ShowHint(options.label(), true);
      return;
    }
    if (options.count() > 1) {
      selected_card_ = hand_index;
      ShowHint(DefaultHint(), false);
      MarkDirty();
      return;
    }
    pass_mode_ = false;
    selected_card_ = -1;
    last_used_index_ = hand_index;
    QueueCommand(Command::PassCard(local_player(), hand_index, options.only_target()));
    return;
  }

  const auto index = static_cast<std::size_t>(hand_index);
  if (index >= hand_slots_.size()) return;
  const AimOptions targets(snapshot_, local, card.target_type);
  if (hand_slots_[index].had_ally && targets.empty()) {
    selected_card_ = -1;
    ShowHint("队友已倒下，本次没有出牌", false);
    MarkDirty();
    return;
  }
  if (targets.needs_choice(hand_slots_[index].shown_target)) {
    selected_card_ = hand_index;
    const char* choose = card.target_type == TargetType::kAlly
        ? "再点一名队友" : "再点一个敌人";
    ShowHint("已选中【" + card.name + "】，" + choose + kCancelCard, false);
    MarkDirty();
    return;
  }
  // 没有队友的支援牌沿用规则层的单人效果。
  selected_card_ = -1;
  last_used_index_ = hand_index;
  QueueCommand(Command::PlayCard(local_player(), hand_index, targets.only_target()));
}

bool BattleScene::SelectedItemNeedsTarget() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (selected_item_ < 0 || local >= snapshot_.players.size()) {
    return false;
  }
  const std::vector<ItemSnapshot>& items = snapshot_.players[local].items;
  return static_cast<std::size_t>(selected_item_) < items.size() &&
         items[static_cast<std::size_t>(selected_item_)].target_type ==
             TargetType::kSingleEnemy;
}

void BattleScene::OnItemClicked(int item_index, int shown_target) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  if (touch_previewed_) return;
#endif
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (BattleIsOver() || OverlayOpen() || local >= snapshot_.players.size() ||
      InputLocked()) {
    return;
  }
  const PlayerSnapshot& me = snapshot_.players[local];
  if (item_index < 0 ||
      static_cast<std::size_t>(item_index) >= me.items.size()) {
    return;
  }
  if (!me.alive || me.ended_turn ||
      snapshot_.phase != BattlePhase::kPlayerTurn) {
    ShowHint("现在不能用墨丸", true);
    return;
  }
  const ItemSnapshot& item = me.items[static_cast<std::size_t>(item_index)];
  const bool needs_target = item.target_type == TargetType::kSingleEnemy;
  end_turn_armed_ = false;
  selected_card_ = -1;
  pass_mode_ = false;

  // 第一下只是选中：墨丸用掉就没有了，不能一碰就用。
  if (selected_item_ != item_index) {
    selected_item_ = item_index;
    ShowHint("已选中【" + item.name + "】：" +
                 (needs_target ? "再点一个敌人使用" : "再点它一次就用掉") +
                 kCancelItem,
             false);
    MarkDirty();
    return;
  }
  if (!needs_target) {
    selected_item_ = -1;
    QueueCommand(Command::UseItem(local_player(), item_index));
    return;
  }
  const AimOptions targets(snapshot_, local, item.target_type);
  if (targets.only_target() != kNoTarget && !targets.needs_choice(shown_target)) {
    selected_item_ = -1;
    QueueCommand(Command::UseItem(local_player(), item_index, targets.only_target()));
  } else {
    ShowHint("【" + item.name + "】要指定敌人：点一个敌人", false);
  }
}

void BattleScene::OnEnemyClicked(int enemy_index) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  if (touch_previewed_) return;
#endif
  if (BattleIsOver() || OverlayOpen() || InputLocked()) return;
  if (enemy_index < 0 ||
      static_cast<std::size_t>(enemy_index) >= snapshot_.enemies.size() ||
      !snapshot_.enemies[static_cast<std::size_t>(enemy_index)].alive) {
    if (SelectedItemNeedsTarget() || (selected_card_ >= 0 && !SelectedCardNeedsAlly()))
      ShowHint("这个敌人已倒下，请重新选择目标", false);
    return;
  }
  if (SelectedItemNeedsTarget()) {
    const int item_index = selected_item_;
    selected_item_ = -1;
    QueueCommand(Command::UseItem(local_player(), item_index, enemy_index));
    return;
  }
  if (selected_card_ < 0) {
    ShowHint("先点一张需要指定敌人的牌", false);
    return;
  }
  if (SelectedCardNeedsAlly()) {
    ShowHint(pass_mode_ ? "递牌是给队友的：点一名队友"
                        : "这张牌是给队友的：点一名队友",
             false);
    return;
  }
  const int hand_index = selected_card_;
  selected_card_ = -1;
  last_used_index_ = hand_index;
  QueueCommand(Command::PlayCard(local_player(), hand_index, enemy_index));
}

void BattleScene::OnPlayerClicked(int player_index) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  if (touch_previewed_) return;
#endif
  // 平时点角色没有反应（说明文字是鼠标停上去就有的）。
  if (BattleIsOver() || OverlayOpen() || !SelectedCardNeedsAlly() ||
      InputLocked()) {
    return;
  }
  if (player_index == local_player()) {
    ShowHint("不能选自己，点一名队友", true);
    return;
  }
  if (!IsLivingTeammate(player_index)) {
    ShowHint("这名队友已经倒下了，换一个人", true);
    return;
  }
  if (pass_mode_) {
    const auto reason = PassOptions::Check(
        snapshot_.players[static_cast<std::size_t>(player_index)]);
    if (reason != RejectReason::kNone) {
      ShowHint(ToMessage(reason), true);
      return;
    }
  }
  const int hand_index = selected_card_;
  const bool passing = pass_mode_;
  selected_card_ = -1;
  pass_mode_ = false;
  last_used_index_ = hand_index;
  QueueCommand(passing ? Command::PassCard(local_player(), hand_index,
                                           player_index)
                       : Command::PlayCard(local_player(), hand_index,
                                           player_index));
}

bool BattleScene::SelectedCardNeedsAlly() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (selected_card_ < 0 || local >= snapshot_.players.size()) {
    return false;
  }
  if (pass_mode_) {
    return true;
  }
  const std::vector<CardSnapshot>& hand = snapshot_.players[local].hand;
  return static_cast<std::size_t>(selected_card_) < hand.size() &&
         hand[static_cast<std::size_t>(selected_card_)].target_type ==
             TargetType::kAlly;
}

bool BattleScene::CanAimAtAlly(int index) const {
  if (!IsLivingTeammate(index)) return false;
  return !pass_mode_ ||
         PassOptions::Check(snapshot_.players[static_cast<std::size_t>(index)]) ==
             RejectReason::kNone;
}

bool BattleScene::IsLivingTeammate(int player_index) const {
  return player_index >= 0 && player_index != local_player() &&
         static_cast<std::size_t>(player_index) < snapshot_.players.size() &&
         snapshot_.players[static_cast<std::size_t>(player_index)].alive;
}

void BattleScene::OnEndTurnClicked() {
  if (BattleIsOver() || InputLocked()) {
    return;
  }
  selected_card_ = -1;
  selected_item_ = -1;
  pass_mode_ = false;
  // 还有牌能打时先提醒一次，再点一次才结束（可以在设置里关掉）。
  if (settings::ConfirmEndTurn() && !end_turn_armed_ && HasPlayableCard()) {
    end_turn_armed_ = true;
    ShowHint("还有能量，手里还有打得出的牌。再点一次才结束回合", false);
    MarkDirty();
    return;
  }
  end_turn_armed_ = false;
  QueueCommand(Command::EndTurn(local_player()));
}

bool BattleScene::HasPlayableCard() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (snapshot_.phase != BattlePhase::kPlayerTurn ||
      local >= snapshot_.players.size()) {
    return false;
  }
  const PlayerSnapshot& me = snapshot_.players[local];
  if (!me.alive || me.ended_turn) {
    return false;
  }
  for (const CardSnapshot& card : me.hand) {
    if (card.playable && card.cost <= me.energy) {
      return true;
    }
  }
  return false;
}

bool BattleScene::OverlayOpen() const {
  return pile_view_ != PileView::kNone || settings_open_;
}

void BattleScene::OnKeyPressed(cocos2d::EventKeyboard::KeyCode key) {
  using KeyCode = cocos2d::EventKeyboard::KeyCode;
  if (leaving_ || settings_open_) {
    return;
  }
  if (key == KeyCode::KEY_ESCAPE) {
    if (pile_view_ != PileView::kNone) {
      has_pending_pile_view_ = true;
      pending_pile_view_ = PileView::kNone;
      return;
    }
    // 先取消鼠标按下的对象。即便在同一帧松开，也不能再触发原来的点击。
    bool pressed = false;
    for (auto* layer : {hand_layer_, action_layer_, hud_layer_}) {
      if (auto* button = PressedControl(layer)) {
        button->setTouchEnabled(false);
        pressed = true;
      }
    }
    if (pressed || selected_card_ >= 0 || selected_item_ >= 0 ||
        pass_mode_ || end_turn_armed_) {
      selected_card_ = -1;
      selected_item_ = -1;
      pass_mode_ = false;
      end_turn_armed_ = false;
      ShowHint(DefaultHint(), false);
      MarkDirty();
    }
    return;
  }
  if (OverlayOpen() || BattleIsOver()) {
    return;
  }
  if (key == KeyCode::KEY_E) {
    OnEndTurnClicked();
    return;
  }
  // 数字键 1 到 9 是第 1 到第 9 张手牌，0 是第 10 张。
  const int code = static_cast<int>(key);
  const int first = static_cast<int>(KeyCode::KEY_1);
  if (code >= first && code <= static_cast<int>(KeyCode::KEY_9)) {
    OnCardClicked(code - first);
  } else if (key == KeyCode::KEY_0) {
    OnCardClicked(9);
  }
}

void BattleScene::RefreshSettings() {
  settings_layer_->removeAllChildren();
  if (!settings_open_) {
    return;
  }
  // 还没打完时可以中途退出；打完了结算页上本来就有离开的按钮。
  SettingsPanel::QuitOption quit;
  if (!BattleIsOver() && !disconnected_) {
    if (is_online()) {
      if (on_finished_) {
        quit.note = online_.session->is_host()
                        ? "你是房主：退出后房间关闭，大家的这一局都结束"
                        : "你的角色会倒下，队友接着走；你回不到这一局了";
      } else {
        quit.note = online_.session->is_host()
                        ? "你是房主：退出后房间关闭，这场战斗结束"
                        : "你的角色会倒下，其余的人接着打";
      }
    } else if (on_finished_) {
      quit.note = "这一局冒险的进度和存档都不保留";
    } else {
      quit.note = "这场练习战不保留";
    }
    quit.on_quit = [this] {
      if (leaving_) {
        return;
      }
      leaving_ = true;
      if (on_quit_) {
        on_quit_();
      }
      // 联机时本场景销毁后会话析构，连接随之关闭：别人那边看到的是
      // 「队友离开了战斗」。
      cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
    };
  }
  settings_layer_->addChild(SettingsPanel::Create(
      [] { settings::ApplyBattleSpeed(true); },
      [this] {
        settings_open_ = false;
        settings_dirty_ = true;
      },
      quit));
}

void BattleScene::RefreshPileView() {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (pile_view_ == PileView::kNone || local >= snapshot_.players.size()) {
    pile_view_ = PileView::kNone;
    pile_shown_ = PileView::kNone;
    pile_shown_ids_.clear();
    pile_layer_->removeAllChildren();
    return;
  }
  const PlayerSnapshot& me = snapshot_.players[local];
  const std::vector<std::string>& ids =
      pile_view_ == PileView::kDraw      ? me.draw_pile_ids
      : pile_view_ == PileView::kDiscard ? me.discard_pile_ids
                                         : me.exhaust_pile_ids;
  // 内容没变就不重画：玩家翻到第几页不会被新来的快照打断。
  if (pile_shown_ == pile_view_ && pile_shown_ids_ == ids) {
    return;
  }
  pile_shown_ = pile_view_;
  pile_shown_ids_ = ids;
  pile_layer_->removeAllChildren();

  // 很深的半透明底，同时挡住下面战斗画面上的点击。
  cocos2d::ui::Layout* mask = MakePanel(
      cocos2d::Size(kScreenWidth, kScreenHeight), cocos2d::Color3B(14, 12, 11));
  mask->setBackGroundColorOpacity(236);
  mask->setTouchEnabled(true);
  pile_layer_->addChild(mask);

  // 上面一排三个页签，点一下换一个牌堆。
  struct Tab {
    PileView view;
    std::string name;
    std::size_t count;
  };
  const Tab tabs[] = {
      {PileView::kDraw, "抽牌堆", me.draw_pile_ids.size()},
      {PileView::kDiscard, "弃牌堆", me.discard_pile_ids.size()},
      {PileView::kExhaust, "已消耗", me.exhaust_pile_ids.size()},
  };
  float x = 30.0f;
  for (const Tab& tab : tabs) {
    const PileView view = tab.view;
    cocos2d::ui::Layout* button = MakeButton(
        tab.name + " " + std::to_string(tab.count),
        cocos2d::Size(170.0f, 44.0f),
        view == pile_view_ ? kSelectedCardColor : cocos2d::Color3B(84, 76, 66),
        [this, view] {
          has_pending_pile_view_ = true;
          pending_pile_view_ = view;
        });
    button->setPosition(cocos2d::Vec2(x, 660.0f));
    pile_layer_->addChild(button);
    x += 184.0f;
  }

  const char* note =
      pile_view_ == PileView::kDraw
          ? "之后会抽到的牌。这里按名字排列，不是抽牌的顺序。"
      : pile_view_ == PileView::kDiscard
          ? "打出的牌和回合结束时剩下的手牌。抽牌堆抽完后，它们会洗回去。"
          : "带「消耗」的牌打出后放在这里，这场战斗不会再抽到。";
  auto* note_label = MakeLabel(note, 16.0f, kDimText);
  note_label->setPosition(32.0f, 628.0f);
  pile_layer_->addChild(note_label);

  cocos2d::ui::Layout* close =
      MakeButton("返回战斗", cocos2d::Size(180.0f, 44.0f),
                 cocos2d::Color3B(150, 60, 44), [this] {
                   has_pending_pile_view_ = true;
                   pending_pile_view_ = PileView::kNone;
                 });
  close->setPosition(cocos2d::Vec2(1070.0f, 660.0f));
  pile_layer_->addChild(close);

  if (ids.empty()) {
    auto* empty = MakeLabel("这里现在没有牌", 26.0f, kDimText);
    empty->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    empty->setPosition(kScreenWidth / 2, 380.0f);
    pile_layer_->addChild(empty);
    return;
  }
  DeckPicker* grid = DeckPicker::Create(ids, {}, nullptr);
  grid->setPosition(19.0f, 190.0f);
  pile_layer_->addChild(grid);
}

void BattleScene::OnPassClicked() {
  if (BattleIsOver() || InputLocked()) {
    return;
  }
  if (pass_mode_) {
    pass_mode_ = false;
    selected_card_ = -1;
    ShowHint(DefaultHint(), false);
    MarkDirty();
    return;
  }
  if (!CanPassCard()) {
    const std::size_t local = static_cast<std::size_t>(local_player());
    const bool passed = local < snapshot_.players.size() &&
                        snapshot_.players[local].passed_card;
    ShowHint(passed ? ToMessage(RejectReason::kAlreadyPassed) : "现在不能递牌",
             true);
    return;
  }
  pass_mode_ = true;
  end_turn_armed_ = false;
  selected_card_ = -1;
  selected_item_ = -1;
  ShowHint(DefaultHint(), false);
  MarkDirty();
}

bool BattleScene::CanPassCard() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (snapshot_.phase != BattlePhase::kPlayerTurn ||
      snapshot_.players.size() < 2 || local >= snapshot_.players.size()) {
    return false;
  }
  const PlayerSnapshot& me = snapshot_.players[local];
  if (!me.alive || me.ended_turn || me.passed_card || me.hand.empty()) {
    return false;
  }
  return PassOptions(snapshot_, local).count() > 0;
}

bool BattleScene::InputLocked() {
  if (disconnected_ || reconnecting_ || leaving_ || input_.busy() || OverlayOpen() ||
      has_pending_pile_view_) return true;
  const auto local = static_cast<std::size_t>(local_player());
  if (local >= snapshot_.players.size()) return true;
  if (snapshot_.players[local].ended_turn || !snapshot_.players[local].alive) {
    ShowHint(DefaultHint(), false);
    return true;
  }
  if (clock_ >= input_lock_until_) {
    return false;
  }
  ShowHint("敌人正在行动，稍等一下", false);
  return true;
}

void BattleScene::QueueCommand(const Command& command) {
  input_.Queue(command);
}

void BattleScene::ShowHint(const std::string& text, bool is_error) {
  hint_label_->setString(text);
  hint_label_->setScale(1.0f);
  FitLabelWidth(hint_label_, is_online() ? 606.0f : 758.0f);
  hint_label_->setColor(is_error ? kErrorText : kHintText);
}

std::string BattleScene::DefaultHint() const {
  const std::size_t local = static_cast<std::size_t>(local_player());
  if (snapshot_.phase == BattlePhase::kPlayerTurn &&
      local < snapshot_.players.size()) {
    const PlayerSnapshot& me = snapshot_.players[local];
    if (!me.alive) {
      return "你已经倒下，等待队友打完这场战斗";
    }
    if (me.ended_turn) {
      return "你已结束回合，等待队友";
    }
    if (pass_mode_) {
      if (CanAimAtAlly(hovered_player_)) {
        const auto target = static_cast<std::size_t>(hovered_player_);
        const auto& receiver = snapshot_.players[target];
        std::string hint = PassHint(me, selected_card_, receiver.name);
        if (selected_card_ >= 0 &&
            static_cast<std::size_t>(selected_card_) < me.hand.size()) {
          const auto note = PassAdvice(me.hand[static_cast<std::size_t>(selected_card_)],
                                       receiver);
          if (!note.empty()) hint += " · " + note;
        }
        return hint;
      }
      return PassHint(me, selected_card_);
    }
    std::string hint;
    if (me.character_id == LanternKeeper::kId &&
        LanternKeeper::IsLanternTurn(snapshot_.turn_number) &&
        me.cards_played < LanternKeeper::kLightAt) {
      hint = "续灯 " + std::to_string(me.cards_played) + "/" +
             std::to_string(LanternKeeper::kLightAt) + " · 满后回 1 能量";
    }
    for (const auto& enemy : snapshot_.enemies) {
      const auto boss = BossHint::Read(enemy, snapshot_);
      if (boss.sign == BossHint::Sign::kNone) continue;
      if (!hint.empty()) hint += "    ";
      if (boss.broken) return hint + boss.note + " · 本次不加盾和蓄力";
      if (boss.sign == BossHint::Sign::kMoon) {
        if (!boss.detail.empty()) return hint + boss.detail;
        return hint + "同一人出满 " + std::to_string(boss.total) + " 张牌可打断衔月";
      }
      return hint + (boss.total ? "本回合合力写成一字即可破印" : boss.note);
    }
    if (!hint.empty()) return hint;
  }
  return kDefaultHint;
}

bool BattleScene::BattleIsOver() const {
  return snapshot_.phase == BattlePhase::kVictory ||
         snapshot_.phase == BattlePhase::kDefeat;
}

}  // namespace deckbuilder
