// 玩家可以改的几项设置：战斗动画的速度、全屏、结束回合前的提醒。
// 存在引擎的 UserDefault 里（各平台自己的用户数据目录），下次打开还在。
#ifndef CLASSES_UI_GAME_SETTINGS_H_
#define CLASSES_UI_GAME_SETTINGS_H_

namespace deckbuilder {
namespace settings {

// 战斗速度分三档：0 是正常，1 是 1.5 倍，2 是 2 倍。
constexpr int kSpeedLevels = 3;
int SpeedLevel();
void SetSpeedLevel(int level);
// 这一档对应的倍数。
float SpeedFactor();
// 这一档写在按钮上的名字，例如「1.5 倍」。
const char* SpeedName(int level);

// 还有能量、手里还有打得出的牌时点「结束回合」，要不要再确认一次。
bool ConfirmEndTurn();
void SetConfirmEndTurn(bool on);

// 全屏。SetFullscreen 立刻切换窗口并记下来。
bool Fullscreen();
void SetFullscreen(bool on);
// 程序启动时调用一次：上次是全屏就切到全屏。
void ApplyAtStartup();

// 进入战斗时调用：把整个游戏的时间流速调成玩家选的倍数；离开战斗时
// 传 false 调回正常，菜单和地图不加速。
void ApplyBattleSpeed(bool in_battle);

}  // namespace settings
}  // namespace deckbuilder

#endif  // CLASSES_UI_GAME_SETTINGS_H_
