#include "ui/settings_panel.h"

#include <new>
#include <string>
#include <utility>

#include "ui/game_settings.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Size kPanelSize(640.0f, 520.0f);
const cocos2d::Size kChoiceSize(170.0f, 46.0f);
const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kOnColor(150, 60, 44);
const cocos2d::Color3B kOffColor(84, 76, 66);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kDimText(172, 164, 150);
constexpr float kRowLeft = 36.0f;
constexpr float kChoiceLeft = 420.0f;

}  // namespace

SettingsPanel* SettingsPanel::Create(std::function<void()> on_change,
                                     std::function<void()> on_close,
                                     QuitOption quit) {
  auto* panel = new (std::nothrow) SettingsPanel();
  if (panel != nullptr &&
      panel->Init(std::move(on_change), std::move(on_close),
                  std::move(quit))) {
    panel->autorelease();
    return panel;
  }
  delete panel;
  return nullptr;
}

bool SettingsPanel::Init(std::function<void()> on_change,
                         std::function<void()> on_close, QuitOption quit) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_change_ = std::move(on_change);
  on_close_ = std::move(on_close);
  quit_ = std::move(quit);
  Rebuild();
  scheduleUpdate();
  return true;
}

void SettingsPanel::update(float /*delta*/) {
  if (pending_ == Pending::kNone) {
    return;
  }
  const Pending what = pending_;
  pending_ = Pending::kNone;
  if (what == Pending::kQuit && !quit_armed_) {
    quit_armed_ = true;  // 第一次点：只换成确认的样子
    Rebuild();
    return;
  }
  if (what == Pending::kClose || what == Pending::kQuit) {
    // 回调里调用方多半会把本节点拿掉（退出时是换掉整个场景）：多持有
    // 一次引用，保证回调返回之前本对象还在。
    const std::function<void()> callback =
        what == Pending::kQuit ? quit_.on_quit : on_close_;
    retain();
    if (callback) {
      callback();
    }
    release();
    return;
  }
  // 点了别的，退出的确认就不算了。
  quit_armed_ = false;
  if (what == Pending::kSpeed) {
    settings::SetSpeedLevel((settings::SpeedLevel() + 1) %
                            settings::kSpeedLevels);
  } else if (what == Pending::kFullscreen) {
    settings::SetFullscreen(!settings::Fullscreen());
  } else if (what == Pending::kConfirm) {
    settings::SetConfirmEndTurn(!settings::ConfirmEndTurn());
  }
  Rebuild();
  if (on_change_) {
    on_change_();
  }
}

void SettingsPanel::Rebuild() {
  removeAllChildren();

  // 半透明的底，同时挡住下面画面上的点击。
  cocos2d::ui::Layout* mask = MakePanel(
      cocos2d::Size(kScreenWidth, kScreenHeight), cocos2d::Color3B::BLACK);
  mask->setBackGroundColorOpacity(170);
  mask->setTouchEnabled(true);
  addChild(mask);

  cocos2d::ui::Layout* panel = MakePanel(kPanelSize, kPanelColor);
  panel->setPosition(cocos2d::Vec2((kScreenWidth - kPanelSize.width) / 2,
                                   (kScreenHeight - kPanelSize.height) / 2));
  addChild(panel);

  auto* title = MakeLabel("设置", 36.0f, kGoldText);
  title->setPosition(kRowLeft, kPanelSize.height - 70.0f);
  panel->addChild(title);

  // 一行设置：左边是名字和一句说明，右边是一个点一下就换的按钮。
  const auto add_row =
      [this, panel](float y, const std::string& name, const std::string& note,
                    const std::string& value, bool on, Pending what) {
        auto* name_label = MakeLabel(name, 24.0f);
        name_label->setPosition(kRowLeft, y + 22.0f);
        panel->addChild(name_label);
        auto* note_label = MakeLabel(note, 14.0f, kDimText, 360.0f);
        note_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
        note_label->setPosition(kRowLeft, y + 18.0f);
        panel->addChild(note_label);
        cocos2d::ui::Layout* button =
            MakeButton(value, kChoiceSize, on ? kOnColor : kOffColor,
                       [this, what] { pending_ = what; });
        button->setPosition(cocos2d::Vec2(kChoiceLeft, y + 4.0f));
        panel->addChild(button);
      };

  const int speed = settings::SpeedLevel();
  add_row(350.0f, "战斗速度", "出牌、敌人行动这些动作播得多快。点一下换一档。",
          settings::SpeedName(speed), speed > 0, Pending::kSpeed);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  constexpr float confirm_y = 264.0f;
#else
  constexpr float confirm_y = 178.0f;
  add_row(264.0f, "全屏", "铺满整个屏幕；关掉就回到窗口。",
          settings::Fullscreen() ? "开" : "关", settings::Fullscreen(),
          Pending::kFullscreen);
#endif
  add_row(confirm_y, "结束回合提醒",
          "还有能量、手里还有打得出的牌时，点「结束回合」要再点一次才算数。",
          settings::ConfirmEndTurn() ? "开" : "关", settings::ConfirmEndTurn(),
          Pending::kConfirm);

  cocos2d::ui::Layout* close =
      MakeButton("返回", cocos2d::Size(160.0f, 44.0f), kOffColor,
                 [this] { pending_ = Pending::kClose; });
  close->setPosition(cocos2d::Vec2(kPanelSize.width - 196.0f, 26.0f));
  panel->addChild(close);

#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  const char* controls = "轻点出牌，长按手牌查看说明。按手机返回键取消选中或关闭牌堆。";
#else
  const char* controls = "战斗里的快捷键：数字键 1 到 9 和 0 选牌，E 结束回合，Esc 取消";
#endif
  auto* keys = MakeLabel(controls, 14.0f, kDimText);
  keys->setPosition(kRowLeft, 128.0f);
  panel->addChild(keys);

  if (quit_.on_quit) {
    cocos2d::ui::Layout* quit = MakeButton(
        quit_armed_ ? "确定退出？" : "退出到主菜单",
        cocos2d::Size(200.0f, 44.0f), quit_armed_ ? kOnColor : kOffColor,
        [this] { pending_ = Pending::kQuit; });
    quit->setPosition(cocos2d::Vec2(kRowLeft, 26.0f));
    panel->addChild(quit);
    // 确认的时候把后果写成显眼的颜色。
    auto* note =
        MakeLabel(quit_armed_ ? quit_.note + "，再点一次就退出" : quit_.note,
                  14.0f, quit_armed_ ? kGoldText : kDimText);
    note->setPosition(kRowLeft, 80.0f);
    panel->addChild(note);
  }
}

}  // namespace deckbuilder
