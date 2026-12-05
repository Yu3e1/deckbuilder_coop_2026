// 人物图片：按单位的名字找到 Resources/images/units 里对应的图。
// 每个单位有两张：一张竖幅的大图（战斗里站在场上的形象），一张圆形的
// 小头像（选角色、房间、地图提示里用）。图片由 scripts/make_unit_art.py
// 从原图处理出来。没有图的单位，各处会退回用代码画的毛笔字形象。
#ifndef CLASSES_UI_UNIT_ART_H_
#define CLASSES_UI_UNIT_ART_H_

#include <string>

#include "cocos2d.h"

namespace deckbuilder {

// 大图里人物的宽高比（宽 ÷ 高）。
constexpr float kUnitArtAspect = 0.75f;

// 去掉名字后面的编号和括号：「书蠹 2」→「书蠹」，「砚卫（房主）」→「砚卫」。
std::string UnitBaseName(const std::string& name);

// 这个单位有没有图片（图片文件也确实在）。
bool HasUnitArt(const std::string& name);

// 大图。height 是显示出来的高度，宽度是 height × kUnitArtAspect；
// 锚点在底边的中点。没有图时返回 nullptr。
cocos2d::Sprite* MakeUnitArt(const std::string& name, float height);

// 圆形小头像，外面一圈 rim 颜色的边。side 是直径，锚点在左下角。
// 没有图时画一枚写着名字第一个字的圆牌，所以调用的地方不用再判断。
cocos2d::Node* MakeUnitIcon(const std::string& name, float side,
                            const cocos2d::Color3B& rim);

}  // namespace deckbuilder

#endif  // CLASSES_UI_UNIT_ART_H_
