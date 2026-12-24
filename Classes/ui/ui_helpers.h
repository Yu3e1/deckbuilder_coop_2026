// 各个场景共用的界面小工具：文字、面板、按钮、血条、飘字。
// 这里的东西不用图片：形状全部用代码画（DrawNode），文字用 Resources/fonts
// 里的两种字体，配色统一放在 ui/theme.h。（人物图在 ui/unit_art.h。）
#ifndef CLASSES_UI_UI_HELPERS_H_
#define CLASSES_UI_UI_HELPERS_H_

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "core/battle/battle_snapshot.h"
#include "core/common/types.h"
#include "ui/CocosGUI.h"

namespace deckbuilder {

// 设计分辨率（与 AppDelegate 一致）。
constexpr float kScreenWidth = 1280.0f;
constexpr float kScreenHeight = 720.0f;

// 创建一段文字。wrap_width 大于 0 时按这个宽度自动换行。
// 锚点在左下角，方便按坐标排版。
// 字号不小于 theme::kTitleMinSize 的单行文字算标题，自动用毛笔字体；
// 其余（小字、会换行的成段文字、带数字的）用楷体。
cocos2d::Label* MakeLabel(
    const std::string& text, float font_size,
    const cocos2d::Color3B& color = cocos2d::Color3B::WHITE,
    float wrap_width = 0.0f);

// 不管字号大小都用毛笔字体的文字：牌名、敌人名这类比较小的标题。
// 毛笔字体里没有的符号（· 和 →）出现时退回楷体，不会显示成空白。
cocos2d::Label* MakeTitle(
    const std::string& text, float font_size,
    const cocos2d::Color3B& color = cocos2d::Color3B::WHITE);

// 文字比 room 宽时整体缩小到正好放得下（只用于单行文字）。
void FitLabelWidth(cocos2d::Label* label, float room);

// 整个屏幕的底：深墨色的桌面，上方透一点暖色，角上有几团淡淡的墨晕。
cocos2d::Node* MakeBackdrop();

// 创建一个纯色矩形面板，锚点在左下角。子节点坐标相对面板左下角。
// 够大的面板会带一圈细边，像裁好的纸。
cocos2d::ui::Layout* MakePanel(const cocos2d::Size& size,
                               const cocos2d::Color3B& color);

// 四列角色栏和练习对手栏共用一套尺寸。
constexpr float kChoiceWidth = 278.0f;
constexpr float kChoiceStep = 294.0f;
class PlayerCharacter;
void DrawCharacterChoice(cocos2d::ui::Layout* panel,
                         const PlayerCharacter& character);

// 只动按钮里的光和字，不改点击范围。由控件自己处理松开与移出取消。
void AddPressFeedback(cocos2d::ui::Layout* panel, cocos2d::Node* text = nullptr);

// 动态层中正在按住的按钮，松开前尽量保留原控件。
cocos2d::ui::Widget* PressedControl(cocos2d::Node* layer);

// 创建一个可以点击的按钮，文字居中，带一圈内框。
cocos2d::ui::Layout* MakeButton(const std::string& text,
                                const cocos2d::Size& size,
                                const cocos2d::Color3B& color,
                                const std::function<void()>& on_click);

// 一个输入框：深色的底，外面一圈金色的边。*focus_rim 收到那圈边，调用方
// 用 setVisible 控制它只在「正在输入这个框」时显示。锚点在左下角。
cocos2d::ui::Layout* MakeInputBox(const cocos2d::Size& size,
                                  cocos2d::Node** focus_rim);

// 画一个圆角矩形（左下角在原点）。border_width 为 0 时不画边。
cocos2d::DrawNode* MakeRoundedBox(
    const cocos2d::Size& size, float radius, const cocos2d::Color4F& fill,
    float border_width = 0.0f,
    const cocos2d::Color4F& border = cocos2d::Color4F::BLACK);

// 同一张透明图集里的玉石和宣纸，返回的精灵以中心为锚点。
enum class JadePart { Orb, Paper };
cocos2d::Sprite* MakeJadePart(JadePart part, const cocos2d::Size& size);

// 朱红的方印，里面一个白字或数字：牌的费用用它。锚点在左下角。
cocos2d::Node* MakeSeal(const std::string& text, float side,
                        const cocos2d::Color3B& color);

// 血条：朱红的是生命，右边叠着的靛蓝小块是护盾，中间写「生命 / 上限」。
// 锚点在左下角。
cocos2d::Node* MakeHpBar(const cocos2d::Size& size, int hp, int max_hp,
                         int block);

// 一枚状态小标记，例如「中毒 3」。锚点在左下角，宽度随文字。
cocos2d::Node* MakeStatusChip(const std::string& text,
                              const cocos2d::Color3B& color, float height);

// 在 parent 的 position 处冒出一行字，向上飘一小段后消失（伤害、回复）。
// delay：等这么多秒再冒出来，连着发生的几件事可以一个个地显示。
void SpawnFloatText(cocos2d::Node* parent, const std::string& text,
                    const cocos2d::Vec2& position,
                    const cocos2d::Color3B& color, float font_size = 30.0f,
                    float delay = 0.0f);

// 颜色调亮（amount 为正）或调暗（为负），每个分量加上 amount 后截到 0~255。
cocos2d::Color3B Shade(const cocos2d::Color3B& color, int amount);

// 牌面底部的一行目标说明，例如「目标：一个敌人」。不需要目标的牌返回空。
const char* TargetHint(TargetType type);

// 卡牌类型的中文名：攻击、技能、废牌。
const char* CardTypeName(CardType type);

// 一串笔画写成一行，用空格隔开，例如「点 横 竖 撇 捺」。
std::string StrokeSequenceText(const std::vector<Stroke>& strokes);

// 牌角上的笔画小方块：里面一个字（横、竖、撇、捺、点）。highlighted 为
// true 时用醒目的金色，表示这一笔正是字帖现在要写的。
cocos2d::ui::Layout* MakeStrokeBadge(Stroke stroke, float side,
                                     bool highlighted);

// 身上状态的一行文字，只写层数不为 0 的，例如「护盾 5  中毒 2  晕墨 1」。
// 一个都没有时返回空字符串。
std::string FormatStatuses(int block, int poison, int strength, int daze,
                           int fracture);

// 把敌人的意图写成界面上的一行，例如「攻击 6 → 砚卫」「攻击 8 → 全体」
// 「护盾 12」「攻击 4 → 砚卫，施加纸裂 2」「塞入 1 张污页」。
// 玩家名字从快照里取。
std::string FormatIntent(const Intent& intent, const BattleSnapshot& snapshot);

}  // namespace deckbuilder

#endif  // CLASSES_UI_UI_HELPERS_H_
