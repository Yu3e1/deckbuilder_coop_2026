// 冒险地图：一张竖着的长卷，显示整章的节点和路线，玩家点击选择下一个节点。
#ifndef CLASSES_SCENES_ADVENTURE_MAP_SCENE_H_
#define CLASSES_SCENES_ADVENTURE_MAP_SCENE_H_

#include <cstddef>
#include <string>

#include "cocos2d.h"
#include "adventure/map_node.h"
#include "scenes/adventure_flow.h"
#include "scenes/online_context.h"
#include "ui/CocosGUI.h"

namespace deckbuilder {

// 画面只读取 AdventureRun 的状态；玩家的点击只会变成一次
// AdventureRun::EnterNode。能不能进入由 AdventureRun 判断，界面不做规则。
//
// 布局：最上面是冒险共用的状态条（RunTopBar）；左边是一张竖着的长卷，
// 从卷尾（下）往卷首（上）走，首领在最上面；右边一栏是章节名、图例、
// 下一步能去哪里、刚刚发生了什么，以及「存档退出」和「放弃冒险」。
//
// 长卷比屏幕高：用鼠标滚轮或者按住拖动上下看，进入时自动停在现在能走的
// 那一层。上下两根卷轴木杆固定在窗口边上，纸从它们下面滑过去。
//
// 节点是画在纸上的小图标（ui/map_icons.h）。现在可以进入的外面有一圈
// 一闪一闪的朱红，走过的盖一个朱圈，因为选了另一条路而去不了的很淡。
// 走过的路是朱红实线，还没走的是墨色虚线。鼠标移到节点上弹出说明，
// 战斗节点会列出这一战每个敌人的头像。
//
// 联机冒险用的也是这个界面，只有几处不同：点节点是投票，不是直接进去
// （每个节点旁边排着投了它的人的头像，在场的人都投了才出发）；右边一栏
// 的图例换成队伍（每个人的生命、在做什么、谁是这一步的带路人）；最下面
// 只有一个「离开冒险」。全队进了节点是主机通知的，这里看到自己那一局的
// 阶段变了就换界面。
class AdventureMapScene : public cocos2d::Scene {
 public:
  static AdventureMapScene* Create(const AdventureRunPtr& run);

  void update(float delta) override;

 private:
  AdventureMapScene() = default;

  bool InitWithRun(const AdventureRunPtr& run);
  // 按冒险的最新状态重画长卷上的内容和右边一栏。滚到哪里不变。
  void Refresh();
  // 长卷的纸面和装裱，只在开始时画一次。
  void DrawPaper();
  void DrawRoutes();
  void DrawNodes();
  void DrawSidebar();
  bool SaveMap();
  std::string save_notice_;
  bool save_failed_ = false;
  // 联机冒险时右边一栏里的队伍，从 top 往下画，返回画完后的 top。
  float DrawParty(cocos2d::Node* panel, float top, float inner);
  // 联机冒险时每帧做的事：投票、看队伍状态有没有变、看是不是该换界面了。
  void UpdateCoop();
  bool is_coop() const { return coop_.session != nullptr; }
  // 队伍状态和自己那一局走到哪了，拼成一串，用来判断要不要重画。
  std::string CoopSignature() const;
  // 固定在窗口上下两边的卷轴木杆。
  void DrawRollers();

  // 长卷往上（正数）或往下滚这么多，到头为止。
  void ScrollBy(float amount);
  // 把长卷滚到让高度为 content_y 的地方落在窗口偏下的位置。
  void ScrollTo(float content_y);
  // 鼠标现在指着哪个节点，就弹出它的说明；没指着就收起来。
  void UpdateHover();
  void ShowNodeTip(const MapNode* node);

  // 节点画在长卷上的位置（长卷自己的坐标，原点在卷尾的左下角）。
  cocos2d::Vec2 NodeCenter(const MapNode& node) const;

  AdventureRunPtr run_;
  // 玩家点了哪个节点。留到下一帧的 update 里处理：点击回调执行期间不重建
  // 节点，避免在节点自己的回调里把它删掉。
  std::string pending_node_id_;
  // 玩家点了右下角的哪个按钮，同样留到 update 里处理。
  // 联机冒险里 kAbandon 是「离开冒险」。
  enum class PendingExit { kNone, kSaveAndQuit, kAbandon };
  PendingExit pending_exit_ = PendingExit::kNone;
  // 「放弃冒险」已经点过一次，按钮现在写着「确定放弃？」。
  bool abandon_armed_ = false;
  // 已经开始切换到别的场景，之后不再处理。
  bool leaving_ = false;

  // 联机冒险时是这次联机（会话），否则里面的会话是空的。
  OnlineContext coop_;
  std::string coop_signature_;
  // 上次重画时自己那一局走过几个节点。
  std::size_t drawn_path_size_ = 0;
  // 长卷的总高度。
  float content_height_ = 0.0f;
  // 鼠标的位置（屏幕坐标），和上一帧长卷滚到的位置。
  cocos2d::Vec2 mouse_;
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  bool touch_previewed_ = false;
#endif
  float last_scroll_y_ = 0.0f;
  // 说明框现在显示的是哪个节点。
  const MapNode* tip_node_ = nullptr;

  // 由场景节点树持有。
  cocos2d::ui::ScrollView* scroll_ = nullptr;
  cocos2d::Node* content_ = nullptr;        // 长卷上每次重画的内容
  cocos2d::Node* dynamic_layer_ = nullptr;  // 右边一栏
  cocos2d::Node* tip_layer_ = nullptr;      // 节点的说明框
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ADVENTURE_MAP_SCENE_H_
