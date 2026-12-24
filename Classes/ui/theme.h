// 全游戏共用的配色和字体：「纸、墨、朱砂」。
// 界面的各个场景只从这里取颜色和字体，想换一套风格只改这一个文件。
#ifndef CLASSES_UI_THEME_H_
#define CLASSES_UI_THEME_H_

#include "cocos2d.h"

namespace deckbuilder {
namespace theme {

// 字体文件在 Resources/fonts 里，随游戏一起分发，所以每台电脑上的效果相同。
// 标题、牌名、首领名用毛笔楷书；说明、日志这类小字用清楚的楷体。
//
// 正文字体是从霞鹜文楷 GB 里只留下常用字（GB2312 的 6763 个汉字、英文、
// 常用标点，共约 7500 个字符）裁出来的，文件小很多；按它的许可，裁剪后的
// 版本换了名字。界面文字如果用到这个范围以外的生僻字，会显示成空白，
// 那时要重新裁一份把字加进去。
constexpr char kTitleFont[] = "fonts/MaShanZheng-Regular.ttf";
constexpr char kBodyFont[] = "fonts/MoyuanKai-Regular.ttf";
// 字号不小于这个值的文字算标题，MakeLabel 会自动换成毛笔字体。
constexpr float kTitleMinSize = 26.0f;

// ---- 纸 ----
const cocos2d::Color3B kPaper(238, 229, 206);       // 宣纸：牌面、字帖
const cocos2d::Color3B kPaperShade(216, 204, 176);  // 宣纸上的浅色分隔
// ---- 墨 ----
const cocos2d::Color3B kInk(34, 30, 26);       // 写在纸上的字
const cocos2d::Color3B kInkSoft(104, 94, 80);  // 纸上的次要文字
const cocos2d::Color3B kDesk(21, 20, 19);      // 最底下的桌面
const cocos2d::Color3B kDeskGlow(46, 40, 34);  // 桌面上方透出来的暖色
const cocos2d::Color3B kBoard(47, 43, 39);  // 面板：比桌面浅一层的墨色
// ---- 朱砂和几种点缀色 ----
const cocos2d::Color3B kCinnabar(178, 50, 40);  // 朱砂：印章、攻击牌、生命
const cocos2d::Color3B kIndigo(52, 82, 120);  // 靛蓝：技能牌、护盾
const cocos2d::Color3B kPlum(94, 72, 108);    // 暗紫：废牌
const cocos2d::Color3B kGold(214, 178, 96);  // 泥金：稀有、选中、提示
const cocos2d::Color3B kMoss(92, 138, 96);   // 苔绿：回复、可以选
const cocos2d::Color3B kAsh(92, 90, 88);  // 灰：打不出的牌、不可用
const cocos2d::Color4F kAllyAim(0.46f, 0.84f, 0.62f, 0.95f);  // 支援箭头和队友光圈

}  // namespace theme
}  // namespace deckbuilder

#endif  // CLASSES_UI_THEME_H_
