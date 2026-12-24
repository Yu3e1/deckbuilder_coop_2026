// 战斗界面：玩家站在左边、敌人站在右边，下面是排成扇形的手牌。
#ifndef CLASSES_SCENES_BATTLE_SCENE_H_
#define CLASSES_SCENES_BATTLE_SCENE_H_

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "core/battle/battle.h"
#include "core/battle/battle_controller.h"
#include "core/battle/local_battle_controller.h"
#include "scenes/online_context.h"
#include "ui/connection_notice.h"
#include "ui/CocosGUI.h"
#include "ui/battle_input.h"
#include "ui/unit_view.h"

namespace deckbuilder {

// 界面不直接访问 Battle：
//   - 画面只根据 BattleSnapshot 绘制（Refresh）；
//   - 玩家的点击只会变成 Command，通过 BattleController::Submit 提交；
//   - 结果通过 BattleObserver 的三个回调返回。
// 所以这个场景对单机和联机是同一份代码，区别只在创建时给哪种控制器。
//
// 操作方式：点手牌出牌；需要指定敌人的牌先点牌、再点敌人（从牌上拉出
// 一条箭头跟着鼠标，右键取消；场上只剩一个敌人时自动选它）；点「结束
// 回合」让敌人行动。多人时多一个「递牌」按钮：先点它，再点要交给队友的
// 那张手牌。队友不止一个时，给队友的牌和递牌都要再点一下给哪一位（脚下
// 亮起光环的就是可以选的队友）；只有一个队友时不用点。
//
// 上方正中是字帖（「成字」玩法）：正在写的字、笔顺和进度、写完的效果。
// 手牌右上角的小方块是这张牌带的笔画，正好是下一笔时变成金色。
//
// 动效：一次操作带来的一串事件排在一条时间线上依次播放（出牌的牌飞向
// 目标、敌人一个个出手、受击后退、飘字、倒下），血条等到伤害落到那个
// 单位身上时才变。时间线只管画面，规则的结果在事件到达时就已经定了。
class BattleScene : public cocos2d::Scene, public BattleObserver {
 public:
  // 单机战斗结束后玩家点「继续」时调用，参数是战斗的最终快照。
  using FinishedCallback = std::function<void(const BattleSnapshot&)>;

  // 单机战斗。场景持有控制器，控制器持有 Battle。battle 还没有 Start。
  // on_finished 留空是练习战：结束后显示「再来一场」和「返回主菜单」。
  // 冒险模式传入回调，结束后只显示「继续」，接下来去哪里由回调决定，
  // 所以战斗界面不需要知道冒险的存在。
  static BattleScene* CreateLocal(std::unique_ptr<Battle> battle,
                                  FinishedCallback on_finished = nullptr);
  // 联机战斗。战斗已经在 context.session 里开始，场景只是接上去看和操作。
  // on_finished 不为空是联机冒险里的一场战斗：结束后只有一个「继续」，
  // 点了调用它；留空是房间里开的练习战，结束后是「返回房间」和「离开」。
  static BattleScene* CreateOnline(const OnlineContext& context,
                                   FinishedCallback on_finished = nullptr);

  ~BattleScene() override;

  // 玩家在设置里点「退出到主菜单」中途退出时，回主菜单之前先调用它。
  // 冒险用它把存档删掉；练习战和联机不用设。
  void set_on_quit(std::function<void()> on_quit) {
    on_quit_ = std::move(on_quit);
  }

  void update(float delta) override;
  // 进入战斗时换成玩家在设置里选的速度，离开时调回正常。
  void onEnter() override;
  void onExit() override;

  // BattleObserver
  void OnBattleEvent(const BattleEvent& event) override;
  void OnSnapshot(const BattleSnapshot& snapshot) override;
  void OnCommandRejected(RejectReason reason) override;

 private:
  BattleScene() = default;

  bool InitLocal(std::unique_ptr<Battle> battle, FinishedCallback on_finished);
  bool InitOnline(const OnlineContext& context, FinishedCallback on_finished);
  // 联机时每帧调用：推进会话，处理断线和返回房间。
  void UpdateOnline();
  // 创建不随战斗变化的部分：背景、日志面板、结束回合按钮等。
  void BuildStaticLayout();

  // 按最新快照重画会变化的部分。
  void Refresh();
  // 场上的玩家和敌人（UnitView），按快照更新内容和位置。
  void RefreshUnits();
  // 能量、抽牌堆、弃牌堆、遗物小印。
  void RefreshHud();
  void RefreshHand();
  void RefreshCopybook();
  void RefreshActions();
  void RefreshLog();
  void RefreshResult();
  // 点开的牌堆（抽牌堆、弃牌堆、已消耗）：盖在战斗上面的一层。
  void RefreshPileView();
  // 设置面板开着就画出来，关了就拿掉。
  void RefreshSettings();

  void OnCardClicked(int hand_index);
  void OnEnemyClicked(int enemy_index);
  // 点了场上的第几名玩家：正在选队友时，把选中的牌给他。
  void OnPlayerClicked(int player_index);
  // 选中的牌是不是在等着点一名队友（给队友的牌，或者正要递出去的牌）。
  bool SelectedCardNeedsAlly() const;
  // 这名玩家是不是还活着的队友（不是自己）。
  bool IsLivingTeammate(int player_index) const;
  bool CanAimAtAlly(int index) const;
  // 点了自己的第几颗墨丸：第一下选中，第二下用掉（要指定敌人的改成点敌人）。
  void OnItemClicked(int item_index, int shown_target);
  // 选中的墨丸是不是要指定一个敌人。没有选中时返回 false。
  bool SelectedItemNeedsTarget() const;
  void OnEndTurnClicked();
  void OnPassClicked();
  // 快捷键：数字键选牌，E 结束回合，Esc 取消或关掉盖着的一层。
  void OnKeyPressed(cocos2d::EventKeyboard::KeyCode key);
  // 手里还有现在打得出的牌（能量够、不是废牌）。
  bool HasPlayableCard() const;
  // 牌堆或者设置面板盖在战斗上面：这时手牌、敌人不响应鼠标。
  bool OverlayOpen() const;
  // 现在能不能递牌：多人、自己还没结束回合、这个回合没递过、有队友还活着。
  bool CanPassCard() const;

  // 把命令留到下一帧的 update 里提交：点击回调执行期间不重建按钮，
  // 避免在按钮自己的回调里把它删掉。
  void QueueCommand(const Command& command);
  // 敌方回合的动作还没播完时返回 true（并在顶部提示一句），这时不接受操作。
  bool InputLocked();

  // 手牌里的一个位置：牌、它底边中点的坐标和倾斜的角度。
  struct HandSlot {
    CardSnapshot card;
    int shown_target = kNoTarget;  // 按下前看到的唯一目标
    bool had_ally = false;
    cocos2d::Vec2 position;
    float rotation = 0.0f;
    float scale = 1.0f;
  };
  // 自己刚打出或递出的一张牌，下次重画手牌时让它飞向目标。
  struct CardFx {
    std::string card_name;
    std::string target;  // 目标单位的名字，可为空
    float delay;         // 再等这么多秒才起飞
  };
  // 点开看的是哪个牌堆。
  enum class PileView { kNone, kDraw, kDiscard, kExhaust };
  // 鼠标停在这块区域上时弹出一段说明。
  struct HoverTip {
    cocos2d::Rect area;
    std::string text;
  };

  // 把一条事件对应的动作排到时间线上。
  void ScheduleEventFx(const BattleEvent& event);
  void ScheduleRoleInk(const BattleEvent& event, float delay);
  // 伤害、回复、护盾这类事件：delay 秒后在目标头顶冒出一行飘字。
  void SpawnEventText(const BattleEvent& event, float delay);
  void ShowBanner(const std::string& text, float delay);
  // 这个单位的血条等内容应该再等多少秒才换（等伤害的动作播到它）。
  float TakeFaceDelay(const std::string& name);
  UnitView* UnitByName(const std::string& name) const;
  std::string LocalPlayerName() const;

  void OnMouseMoved(const cocos2d::Vec2& position);
  // 鼠标指着第几张手牌；没有指着牌时返回 -1。
  int HandIndexAt(const cocos2d::Vec2& point) const;
  // 第 index 张手牌在 count 张牌的扇形里该摆在哪。
  HandSlot LayoutHandSlot(std::size_t index, std::size_t count,
                          bool selected) const;
  // 把一张手牌摆成它现在该有的样子：平时在扇形里，鼠标指着时放大摆正。
  void PoseHandCard(int index, bool animated);
  void SpawnCardGhost(const HandSlot& from, const cocos2d::Vec2& target,
                      float delay);
  // 重画选目标的箭头，并更新敌人脚下的光环。
  void UpdateAim();
  // 按鼠标的位置显示或收起说明文字。
  void UpdateTip();
  void ShowHint(const std::string& text, bool is_error);
  // 没有特别要说的事情时，顶部显示的操作提示。
  std::string DefaultHint() const;
  // 本地选牌、主动取消等操作改变了按钮含义，需要重画。
  void MarkDirty() {
    replace_controls_ = true;
    dirty_ = true;
  }

  bool is_online() const { return online_.session != nullptr; }
  // 当前的控制器。联机时返回房间后会变成 nullptr，所以每次用之前现取，
  // 不保存这个指针。
  BattleController* controller();
  PlayerIndex local_player() const;
  bool BattleIsOver() const;

  // 单机：场景自己持有控制器。联机：控制器在 online_.session 里。
  std::unique_ptr<LocalBattleController> local_controller_;
  // 单机战斗结束后的去向，练习战为空。
  FinishedCallback on_finished_;
  // 中途退出时的收尾，见 set_on_quit。
  std::function<void()> on_quit_;
  OnlineContext online_;
  ConnectionNotice connection_notice_;
  // 联机时连接已断开。
  bool disconnected_ = false;
  bool reconnecting_ = false;
  // 已经开始切换到别的场景，之后不再处理。
  bool leaving_ = false;

  BattleSnapshot snapshot_;
  std::deque<std::string> log_lines_;
  // 已选中、等待指定目标的手牌下标；-1 表示没有选中。
  int selected_card_ = -1;
  // 已选中、等着再点一次（或者点一个敌人）才用掉的墨丸下标；-1 表示没有。
  int selected_item_ = -1;
  // 每颗墨丸图标的中心，选目标的箭头从这里出发。RefreshHud 每次重建。
  std::vector<cocos2d::Vec2> item_centers_;
  // 已经点了「递牌」，下一次点手牌是把它交给队友，而不是打出。队友不止
  // 一个时，点了手牌之后 selected_card_ 记着那张牌，等着再点一名队友。
  bool pass_mode_ = false;
  // 写完一个字或者搁笔换字时要在顶部提示一次的话，下一个快照到达时显示。
  std::string pending_notice_;
  // 鼠标正指着的手牌下标、敌人下标；-1 表示没有。
  int hovered_card_ = -1;
  int hovered_enemy_ = -1;
  int hovered_player_ = -1;
  cocos2d::Vec2 mouse_;
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  bool touch_previewed_ = false;
#endif
  // 每张手牌的面板和它在扇形里的位置，RefreshHand 每次重建。
  std::vector<cocos2d::Node*> hand_panels_;
  std::vector<HandSlot> hand_slots_;
  // 上次重画手牌之后回合交替过（见 RefreshHand）。
  bool hand_reset_ = false;
  // 刚提交的出牌或递牌命令用的是第几张手牌；-1 表示没有。
  int last_used_index_ = -1;
  std::vector<CardFx> card_fx_;
  std::vector<HoverTip> tips_;
  std::string tip_text_;
  // 每个角色的特性说明，按角色 id 查；第一次用到时从内容库里取。
  std::map<std::string, std::string> mechanic_notes_;

  // 现在点开的牌堆，和画出来的那一份内容（内容没变就不重画，翻到第几页
  // 不会被打断）。点击先记在 pending_pile_view_ 里，下一帧再换。
  PileView pile_view_ = PileView::kNone;
  PileView pile_shown_ = PileView::kNone;
  std::vector<std::string> pile_shown_ids_;
  bool has_pending_pile_view_ = false;
  PileView pending_pile_view_ = PileView::kNone;
  // 设置面板。
  bool settings_open_ = false;
  bool settings_dirty_ = false;
  // 已经点过一次「结束回合」并被提醒还有牌能打，再点一次才真的结束。
  bool end_turn_armed_ = false;

  // 场上的单位。玩家按编号排；敌人按它在快照里的下标查（召唤会让下标
  // 越来越大，倒下的敌人下标不变）。节点由 stage_layer_ 持有。
  std::vector<UnitView*> player_views_;
  std::map<int, UnitView*> enemy_views_;
  std::map<int, cocos2d::Vec2> enemy_targets_;
  std::map<std::string, UnitView*> views_by_name_;

  // 动效时间线。clock_ 是进入场景以来的秒数；fx_time_ 是已经排好的动作
  // 播到哪一刻；input_lock_until_ 之前不接受操作。
  float clock_ = 0.0f;
  float fx_time_ = 0.0f;
  float input_lock_until_ = 0.0f;
  // 正在处理敌方阶段的事件：动作之间的间隔留得长一些。
  bool enemy_acting_ = false;
  // 刚打出牌、还没造成伤害的那个单位的名字（见 ScheduleEventFx）。
  std::string lunge_source_;
  // 每个单位最后一个动作开始的时刻，它的血条到那时再变。
  std::map<std::string, float> unit_fx_until_;
  std::map<std::string, RoleInk> role_ink_;
  // 被召唤出来的敌人该在什么时刻登场。
  std::map<std::string, float> appear_at_;
  // 战斗已经结束，结算画面在等动作播完。
  bool result_waiting_ = false;
  // 同一批事件中，各单位的飘字分别排到第几行。
  std::map<std::string, int> float_rows_;
  bool dirty_ = false;
  bool replace_controls_ = true;
  bool refresh_after_press_ = false;
  BattleInput input_;
  float submitted_at_ = 0.0f;
  bool wait_notice_ = false;
  bool pulse_energy_ = false;

  // 以下节点由场景节点树持有。
  cocos2d::Node* stage_layer_ = nullptr;
  cocos2d::Node* hud_layer_ = nullptr;
  cocos2d::Node* hand_layer_ = nullptr;
  cocos2d::Node* card_fx_layer_ = nullptr;
  cocos2d::DrawNode* aim_node_ = nullptr;
  cocos2d::Node* copybook_layer_ = nullptr;
  cocos2d::Node* log_layer_ = nullptr;
  cocos2d::Node* action_layer_ = nullptr;
  cocos2d::Node* float_layer_ = nullptr;
  cocos2d::Node* banner_layer_ = nullptr;
  cocos2d::Node* tip_layer_ = nullptr;
  cocos2d::Node* result_layer_ = nullptr;
  cocos2d::Node* pile_layer_ = nullptr;
  cocos2d::Node* settings_layer_ = nullptr;
  cocos2d::Label* turn_label_ = nullptr;
  cocos2d::Label* hint_label_ = nullptr;
  cocos2d::Label* log_label_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_BATTLE_SCENE_H_
