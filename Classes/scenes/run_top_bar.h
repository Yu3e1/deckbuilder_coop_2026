// 冒险里各个界面顶上的一条状态条：角色、生命、墨锭、走到第几章第几层、
// 遗物小印（鼠标移上去看效果），右边是「牌组」和「设置」两个按钮。
// 地图、选牌、休整、奇遇、墨坊、挑遗物都放同一条，玩家在哪个界面都能
// 看到自己现在的状况、翻自己的牌组。
//
// 联机冒险里它还多管三件事，所以选牌、休整这些界面不用知道自己是不是在
// 联机：每帧推一下联机会话（收发消息）；状态条下面写一行队友现在的生命
// 和在做什么；主机带大家回了房间、或者连接断了，由它来换界面或者提示。
#ifndef CLASSES_SCENES_RUN_TOP_BAR_H_
#define CLASSES_SCENES_RUN_TOP_BAR_H_

#include <string>

#include "cocos2d.h"
#include "scenes/adventure_flow.h"
#include "scenes/online_context.h"
#include "ui/connection_notice.h"
#include "ui/hover_tips.h"

namespace deckbuilder {

// 节点的原点放在屏幕左下角（不用另外设位置），状态条自己画在屏幕顶上；
// 点「牌组」或「设置」时盖住整个屏幕的那一层也画在这个节点里。
// 场景把它加在比自己的内容高的层级上。
class RunTopBar : public cocos2d::Node {
 public:
  // 状态条的高度：各个界面的内容要排在 kScreenHeight - kHeight 以下。
  static constexpr float kHeight = 40.0f;

  // show_party：联机冒险时要不要在状态条下面写队友那一行。地图界面在
  // 右边一栏里自己画队伍，传 false。单人冒险时没有区别。
  static RunTopBar* Create(const AdventureRunPtr& run, bool show_party = true);

  // 每帧看一眼冒险的状态（生命、墨锭、牌组、遗物）有没有变，变了就重画，
  // 所以买了东西、回了血之后各个界面不用通知它。
  void update(float delta) override;

 private:
  RunTopBar() = default;
  bool Init(const AdventureRunPtr& run, bool show_party);
  // 联机冒险：推会话、看要不要换界面、队友那一行有变化就重画。
  void UpdateCoop();
  void DrawParty();
  // 连接断了：盖一层提示，只留一个回主菜单的按钮。
  void DrawLostNotice();
  // 现在这些数字拼成的一行字，用来判断要不要重画。
  std::string Signature() const;
  void DrawBar();
  // 牌组一览或者设置面板；都没开时清空。
  void DrawOverlay();

  enum class Overlay { kNone, kDeck, kSettings };

  AdventureRunPtr run_;
  std::string signature_;
  Overlay overlay_ = Overlay::kNone;
  // 按钮的点击先记下来，下一帧的 update 里再换，不在回调里重建按钮。
  bool has_pending_overlay_ = false;
  Overlay pending_overlay_ = Overlay::kNone;

  // 联机冒险时是这次联机（会话），否则里面的会话是空的。
  OnlineContext coop_;
  ConnectionNotice connection_notice_;
  bool show_party_ = true;
  std::string party_signature_;
  bool lost_ = false;     // 已经显示了「连接断开」
  bool leaving_ = false;  // 已经开始换到别的场景

  // 由本节点的节点树持有。
  cocos2d::Node* party_layer_ = nullptr;
  cocos2d::Node* notice_layer_ = nullptr;
  cocos2d::Node* bar_layer_ = nullptr;
  cocos2d::Node* overlay_layer_ = nullptr;
  HoverTips* tips_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_RUN_TOP_BAR_H_
