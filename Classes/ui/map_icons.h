// 冒险地图上各种节点的小图标：普通战是一支毛笔，精英战是带角的墨面具，
// 奇遇是一个问号，墨坊是一块墨锭，休整是一盏灯，宝箱是一个书匣，首领是
// 一方朱红大印。全部用代码画，画在宣纸色的卷轴上，所以主色是墨色。
#ifndef CLASSES_UI_MAP_ICONS_H_
#define CLASSES_UI_MAP_ICONS_H_

#include "adventure/map_node.h"
#include "cocos2d.h"

namespace deckbuilder {

// 一个节点图标，中心在返回节点的原点，大约占 size × size。
// strength 是墨的浓淡，1 是正常，走不到的节点用很淡的（0.3 左右）。
cocos2d::Node* MakeMapIcon(NodeType type, float size, float strength = 1.0f);

}  // namespace deckbuilder

#endif  // CLASSES_UI_MAP_ICONS_H_
