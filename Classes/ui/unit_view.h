// 战斗场上的一个单位（玩家角色或敌人）：站在地上的形象、脚下的血条和状态、
// 头顶的意图，以及受击、前冲、倒下这些动作。形象用 Resources/images/units
// 里的人物图；没有图的单位用代码画一枚写着字的圆牌。其余全部用代码画。
#ifndef CLASSES_UI_UNIT_VIEW_H_
#define CLASSES_UI_UNIT_VIEW_H_

#include <functional>
#include <string>

#include "cocos2d.h"
#include "core/enemy/enemy.h"
#include "ui/CocosGUI.h"
#include "ui/boss_hint.h"
#include "ui/role_ink.h"

namespace deckbuilder {

// 一个单位此刻要显示的全部内容。战斗界面每次拿到新快照就填一份交给
// UnitView::SetFace，UnitView 自己决定哪些要重画。
struct UnitFace {
  std::string name;
  bool alive = true;
  int hp = 0;
  int max_hp = 0;
  int block = 0;
  int poison = 0;
  int strength = 0;
  int daze = 0;
  int fracture = 0;
  // 名字下面的一行小字，例如「已结束回合」「手牌 5」。没有时为空。
  std::string caption;
  // 玩家的能量；负数表示不显示（敌人没有能量）。
  int energy = -1;
  // 敌人头顶的意图。has_intent 为 false 时不画。
  bool has_intent = false;
  Intent intent;
  BossHint boss;
  // 多人战斗时写在意图下面的攻击对象，例如「→ 砚卫」。单人时为空。
  std::string intent_target;
  // 脚下这一列（血条、名字、状态）可以用的宽度。
  float column_width = 150.0f;
};

// 节点的原点是单位的「脚」：形象画在原点上方，血条和名字画在原点下方。
// 这个节点在整场战斗里一直存在（不随快照重建），所以动作不会被打断。
class UnitView : public cocos2d::Node {
 public:
  // name：单位的名字，用来找它的人物图（没有图时决定圆牌上写哪个字、
  // 用什么颜色）。
  // size_scale：形象的大小，1 是普通敌人，首领大一些。
  static UnitView* Create(const std::string& name, bool is_enemy,
                          float size_scale);

  // 更新要显示的内容。delay 秒之后才换上去：伤害动作播到这个单位时，
  // 血条才跟着变。内容和上一次相同时什么也不做。
  void SetFace(const UnitFace& face, float delay);

  // 可选目标脚下显示金圈。指向队友时变绿，指向敌人时变红。
  void SetTargetable(bool on);
  // 光环变亮：鼠标正指着它。
  void SetAimed(bool on);
  // 点到这个单位时调用。
  void set_on_click(std::function<void()> on_click) {
    on_click_ = std::move(on_click);
  }

  // 以下动作都在 delay 秒之后开始。
  enum class Ink { Hit, Guard, Heal, Assist };
  void PlayInk(Ink kind, float delay, bool heavy = false);
  void PlayRoleInk(RoleInk::Mark mark, float delay);
  // 受击后短暂后退，重击距离稍长。
  void PlayHit(float delay, bool heavy);
  // 出手：朝对面冲一小步再回来。
  void PlayLunge(float delay);
  void PlayEnemyAction(float delay);
  // 上场：从地上的一摊墨里升起来（被召唤出来的敌人）。
  void PlayAppear(float delay);
  // 倒下：塌成一摊墨。敌人随后整个消失，玩家留下灰色的形象。
  void PlayDeath(float delay);

  // 飘字冒出来的位置（头顶），相对父节点。
  cocos2d::Vec2 HeadPosition() const;
  // 形象的中心，相对父节点：牌飞向它、箭头指向它。
  cocos2d::Vec2 BodyPosition() const;
  // 父节点坐标系里的一个点是不是落在这个单位身上。
  bool Contains(const cocos2d::Vec2& point) const;

  bool is_enemy() const { return is_enemy_; }
  // 倒下的动作已经播过（或者正在播）。
  bool fallen() const { return fallen_; }

 private:
  UnitView() = default;
  bool Init(const std::string& name, bool is_enemy, float size_scale);
  // 重画形象。grey 为 true 时画成灰色（倒下的玩家）。
  void BuildFigure(bool grey);
  // BuildFigure 里有人物图时走的那一支。
  void BuildArtFigure(bool grey);
  // 按 face_ 重画血条、名字、状态和意图。
  void ApplyFace();
  void BuildInfo();
  void BuildIntent();
  void UpdateRing();

  std::string name_;
  bool is_enemy_ = false;
  float radius_ = 58.0f;
  // 形象的最高处、形象的中心，各比「脚」高多少。
  float top_ = 0.0f;
  float body_y_ = 0.0f;
  // 有没有人物图。没有时画圆牌。
  bool has_art_ = false;
  cocos2d::Color3B tint_;
  std::string glyph_;

  UnitFace face_;
  UnitFace pending_face_;
  bool has_face_ = false;
  bool targetable_ = false;
  bool aimed_ = false;
  bool fallen_ = false;
  std::function<void()> on_click_;

  // 以下节点由本节点的节点树持有。
  cocos2d::DrawNode* ring_ = nullptr;
  cocos2d::Node* sway_ = nullptr;  // 平时轻轻上下浮动
  cocos2d::Node* figure_ = nullptr;  // 受击、前冲、倒下的动作加在这一层
  cocos2d::Sprite* art_ = nullptr;  // 人物图；没有图时为空
  cocos2d::Node* info_ = nullptr;
  cocos2d::Node* intent_ = nullptr;
  cocos2d::ui::Layout* hit_area_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_UNIT_VIEW_H_
