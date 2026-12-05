// 设置面板：盖在当前画面上的一层，可以改战斗速度、全屏和结束回合提醒。
// 主菜单、冒险的顶部状态条和战斗界面都从这里打开同一个面板。
// 冒险和战斗里打开时，面板上还有一个「退出到主菜单」：中途不想打了，
// 这一局直接作废。
#ifndef CLASSES_UI_SETTINGS_PANEL_H_
#define CLASSES_UI_SETTINGS_PANEL_H_

#include <functional>
#include <string>

#include "cocos2d.h"

namespace deckbuilder {

class SettingsPanel : public cocos2d::Node {
 public:
  // 面板上的「退出到主菜单」。on_quit 为空时不显示这个按钮（主菜单用）。
  struct QuitOption {
    // 按钮上方的一行说明：退出以后什么不会保留。
    std::string note;
    // 玩家点了两次（第二次是确认）之后调用，由调用方收尾并切换场景。
    std::function<void()> on_quit;
  };

  // on_change：改了任何一项之后调用（战斗界面用它立刻换速度）。
  // on_close：玩家点了「返回」。面板不会自己消失，由调用方把它拿掉。
  // 几个回调都在本节点的 update 里调用，不在按钮的点击回调里。
  static SettingsPanel* Create(std::function<void()> on_change,
                               std::function<void()> on_close,
                               QuitOption quit = QuitOption());

  void update(float delta) override;

 private:
  SettingsPanel() = default;
  bool Init(std::function<void()> on_change, std::function<void()> on_close,
            QuitOption quit);
  void Rebuild();

  std::function<void()> on_change_;
  std::function<void()> on_close_;
  QuitOption quit_;
  // 退出要点两次：第一次只是把按钮换成「确定退出？」。
  bool quit_armed_ = false;
  // 点击先记下来，下一帧再处理：不在按钮自己的回调里重建按钮。
  enum class Pending { kNone, kSpeed, kFullscreen, kConfirm, kClose, kQuit };
  Pending pending_ = Pending::kNone;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_SETTINGS_PANEL_H_
