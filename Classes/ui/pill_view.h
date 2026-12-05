// 墨丸（一次性道具）的小图标和说明文字。战斗界面、冒险顶部的状态条和
// 墨坊用的是同一个样子。
#ifndef CLASSES_UI_PILL_VIEW_H_
#define CLASSES_UI_PILL_VIEW_H_

#include <string>

#include "cocos2d.h"

namespace deckbuilder {

// 一颗圆圆的药丸，里面写着名字的第一个字（朱砂丸是「朱」）。每种墨丸
// 一种颜色，按 id 定。selected 时外面多一圈金边。锚点在左下角，大小是
// diameter × diameter。
cocos2d::Node* MakePill(const std::string& item_id, const std::string& name,
                        float diameter, bool selected = false);

// 鼠标移到墨丸上时显示的说明：名字、效果、效果里出现的词的解释，最后
// 一句讲墨丸是什么。how_to_use 接在最后，例如「点一下选中，再点一下
// 使用」；不需要时传空字符串。
std::string PillTip(const std::string& name, const std::string& description,
                    const std::string& how_to_use);

}  // namespace deckbuilder

#endif  // CLASSES_UI_PILL_VIEW_H_
