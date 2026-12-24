#include "scenes/adventure_map_scene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "adventure/difficulty.h"
#include "core/content/game_content.h"
#include "net/message.h"
#include "scenes/main_menu_scene.h"
#include "scenes/run_top_bar.h"
#include "scenes/save_store.h"
#include "ui/map_icons.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"
#include "ui/touch_preview.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kTipColor(28, 25, 22);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kHintText(200, 220, 200);
const cocos2d::Color3B kBodyText(226, 218, 200);
const cocos2d::Color3B kHpText(230, 120, 120);
// 装裱：纸两边的绫子、卷轴的木杆和两头的轴头。
const cocos2d::Color3B kSilk(54, 62, 72);
const cocos2d::Color3B kRod(104, 68, 42);
const cocos2d::Color3B kRodKnob(58, 36, 24);

// 长卷露出来的窗口：左下角的位置和大小。上面留给状态条。
constexpr float kViewLeft = 24.0f;
constexpr float kViewBottom = 14.0f;
constexpr float kViewWidth = 850.0f;
constexpr float kViewHeight =
    kScreenHeight - RunTopBar::kHeight - kViewBottom - 6.0f;
// 纸的宽度，和纸两边绫子的宽度。纸在窗口里左右居中。
constexpr float kPaperWidth = 640.0f;
constexpr float kSilkWidth = 26.0f;
constexpr float kPaperCenterX = kViewWidth / 2;
// 逻辑坐标（层、行）换算成长卷上的位置：一层往上走这么多，同一层里
// 相邻两行左右隔这么远。
constexpr float kFloorSpacing = 150.0f;
constexpr float kLaneSpacing = 172.0f;
// 第一层离卷尾、首领离卷首各留多少。
constexpr float kBottomMargin = 132.0f;
constexpr float kTopMargin = 176.0f;
// 节点图标的大小：精英大一点，首领最大。
constexpr float kIconSize = 48.0f;
constexpr float kEliteIconSize = 56.0f;
constexpr float kBossIconSize = 72.0f;
// 虚线：一段墨迹的长度和两段之间的空当。
constexpr float kDashLength = 9.0f;
constexpr float kDashGap = 7.0f;
// 路线连到上面一个节点时，离图标的边留这么远，给图标下面的名字让位置。
constexpr float kNameRoom = 36.0f;
// 木杆的高度。
constexpr float kRodHeight = 24.0f;
// 滚轮滚一格，长卷走多远。
constexpr float kWheelStep = 70.0f;
// 右边一栏。
constexpr float kSideLeft = kViewLeft + kViewWidth + 16.0f;
constexpr float kSideWidth = kScreenWidth - kSideLeft - 20.0f;

// 节点在地图上的四种样子。
enum class NodeLook {
  kAvailable,  // 现在可以进入
  kVisited,    // 已经走过
  kUpcoming,   // 以后还走得到
  kLocked,     // 选了别的路，走不到了
};

float IconSizeOf(NodeType type) {
  if (type == NodeType::kBoss) {
    return kBossIconSize;
  }
  return type == NodeType::kElite ? kEliteIconSize : kIconSize;
}

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color, float alpha = 1.0f) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          alpha);
}

// 由一段文字算出一个固定的数：同一个节点每次偏移同样多。
unsigned Hash(const std::string& text) {
  unsigned hash = 2166136261u;
  for (unsigned char c : text) {
    hash = (hash ^ c) * 16777619u;
  }
  return hash;
}

// 画一个圆环（引擎自带的圆只有一像素宽，这里用一小段一小段的粗线拼）。
void DrawRing(cocos2d::DrawNode* draw, const cocos2d::Vec2& center,
              float radius, float width, const cocos2d::Color4F& color) {
  constexpr int kPieces = 40;
  constexpr float kTwoPi = 6.2831853f;
  cocos2d::Vec2 previous = center + cocos2d::Vec2(radius, 0.0f);
  for (int i = 1; i <= kPieces; ++i) {
    const float angle = kTwoPi * static_cast<float>(i) / kPieces;
    const cocos2d::Vec2 point =
        center + cocos2d::Vec2(std::cos(angle), std::sin(angle)) * radius;
    draw->drawSegment(previous, point, width / 2, color);
    previous = point;
  }
}

// 从 from 到 to 的一条虚线。
void DrawDashes(cocos2d::DrawNode* draw, const cocos2d::Vec2& from,
                const cocos2d::Vec2& to, float width,
                const cocos2d::Color4F& color) {
  const float length = from.getDistance(to);
  if (length < 1.0f) {
    return;
  }
  const cocos2d::Vec2 direction = (to - from) / length;
  for (float at = 0.0f; at < length; at += kDashLength + kDashGap) {
    const float end = std::min(length, at + kDashLength);
    draw->drawSegment(from + direction * at, from + direction * end, width / 2,
                      color);
  }
}

// 第几层写成汉字。
std::string FloorNumeral(int floor) {
  static const char* const kNumerals[] = {"一", "二", "三", "四",   "五",
                                          "六", "七", "八", "九",   "十",
                                          "十一", "十二", "十三", "十四"};
  const int count = static_cast<int>(sizeof(kNumerals) / sizeof(kNumerals[0]));
  if (floor >= 1 && floor <= count) {
    return kNumerals[floor - 1];
  }
  return std::to_string(floor);
}

// 从 node 出发往后还能走到的全部节点（包括它自己）。
void CollectReachable(const AdventureMap& map, const MapNode& node,
                      std::set<std::string>& reachable) {
  if (!reachable.insert(node.id()).second) {
    return;
  }
  for (const std::string& next_id : node.next_ids()) {
    CollectReachable(map, map.Get(next_id), reachable);
  }
}

// 现在还有可能走到的节点。已经走过的不算。
std::set<std::string> ReachableNodes(const AdventureRun& run) {
  std::set<std::string> reachable;
  if (run.current_node() == nullptr) {
    CollectReachable(run.map(), run.map().Get(run.map().start_id()), reachable);
  } else {
    for (const std::string& next_id : run.current_node()->next_ids()) {
      CollectReachable(run.map(), run.map().Get(next_id), reachable);
    }
  }
  return reachable;
}

NodeLook LookOf(const AdventureRun& run, const MapNode& node,
                const std::set<std::string>& reachable) {
  if (run.CanEnter(node.id())) {
    return NodeLook::kAvailable;
  }
  if (run.HasVisited(node.id())) {
    return NodeLook::kVisited;
  }
  return reachable.count(node.id()) > 0 ? NodeLook::kUpcoming
                                         : NodeLook::kLocked;
}

// 一根卷轴木杆，左下角在原点：中间是木杆，两头是深色的轴头。
cocos2d::Node* MakeRoller(float width) {
  auto* rod = cocos2d::DrawNode::create();
  constexpr float kKnob = 30.0f;
  const cocos2d::Color4F wood = ToColor4F(kRod);
  // 木杆上亮下暗三层，看起来是圆的。
  rod->drawSolidRect(cocos2d::Vec2(kKnob, 2.0f),
                     cocos2d::Vec2(width - kKnob, kRodHeight - 2.0f), wood);
  rod->drawSolidRect(cocos2d::Vec2(kKnob, kRodHeight * 0.58f),
                     cocos2d::Vec2(width - kKnob, kRodHeight - 5.0f),
                     ToColor4F(Shade(kRod, 34)));
  rod->drawSolidRect(cocos2d::Vec2(kKnob, 2.0f),
                     cocos2d::Vec2(width - kKnob, kRodHeight * 0.3f),
                     ToColor4F(Shade(kRod, -30)));
  // 两头的轴头，各压一道泥金的箍。
  for (int end = 0; end < 2; ++end) {
    const float left = end == 0 ? 0.0f : width - kKnob;
    rod->drawSolidRect(cocos2d::Vec2(left, 0.0f),
                       cocos2d::Vec2(left + kKnob, kRodHeight),
                       ToColor4F(kRodKnob));
    rod->drawSolidRect(cocos2d::Vec2(left, kRodHeight * 0.6f),
                       cocos2d::Vec2(left + kKnob, kRodHeight - 4.0f),
                       ToColor4F(Shade(kRodKnob, 30)));
    const float band = end == 0 ? kKnob - 5.0f : width - kKnob + 2.0f;
    rod->drawSolidRect(cocos2d::Vec2(band, 0.0f),
                       cocos2d::Vec2(band + 3.0f, kRodHeight),
                       ToColor4F(theme::kGold, 0.85f));
  }
  return rod;
}

}  // namespace

AdventureMapScene* AdventureMapScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) AdventureMapScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool AdventureMapScene::InitWithRun(const AdventureRunPtr& run) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  run_ = run;
  if (const OnlineContext* coop = CoopContextFor(run)) {
    coop_ = *coop;
  } else {
    SaveMap();
  }

  addChild(MakeBackdrop());

  // 长卷有多高，看这一章最远的一层在哪。
  float last_column = 0.0f;
  for (const std::unique_ptr<MapNode>& node : run_->map().nodes()) {
    last_column = std::max(last_column, node->position().column);
  }
  content_height_ = std::max(
      kViewHeight, kBottomMargin + last_column * kFloorSpacing + kTopMargin);

  scroll_ = cocos2d::ui::ScrollView::create();
  scroll_->setDirection(cocos2d::ui::ScrollView::Direction::VERTICAL);
  scroll_->setContentSize(cocos2d::Size(kViewWidth, kViewHeight));
  scroll_->setInnerContainerSize(cocos2d::Size(kViewWidth, content_height_));
  scroll_->setPosition(cocos2d::Vec2(kViewLeft, kViewBottom));
  scroll_->setClippingType(cocos2d::ui::Layout::ClippingType::SCISSOR);
  scroll_->setBounceEnabled(false);
  scroll_->setScrollBarEnabled(false);
  addChild(scroll_);
  DrawPaper();
  content_ = cocos2d::Node::create();
  scroll_->addChild(content_, 1);
  DrawRollers();

  dynamic_layer_ = cocos2d::Node::create();
  addChild(dynamic_layer_, 3);
  tip_layer_ = cocos2d::Node::create();
  addChild(tip_layer_, 6);
  // 状态条和它的牌组一览盖在地图上面。
  // 联机时队伍画在右边一栏里，状态条下面那一行就不要了。
  addChild(RunTopBar::Create(run_, !is_coop()), 10);

  auto* mouse = cocos2d::EventListenerMouse::create();
  mouse->onMouseMove = [this](cocos2d::EventMouse* event) {
    // 引擎给的就是设计分辨率下、原点在左下角的坐标。
    mouse_ = cocos2d::Vec2(event->getCursorX(), event->getCursorY());
    UpdateHover();
  };
  mouse->onMouseScroll = [this](cocos2d::EventMouse* event) {
    // 滚轮往上推（引擎给的是负数），看卷首那一头。
    ScrollBy(-event->getScrollY() * kWheelStep);
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  auto* observer = cocos2d::Node::create();
  addChild(observer, 100);
  ObserveHold(observer, [this](cocos2d::Vec2 point) {
    mouse_ = point; UpdateHover();
  }, &touch_previewed_);
#endif

  Refresh();
  coop_signature_ = CoopSignature();

  // 一进来就停在现在能走的那一层。
  float target = kBottomMargin;
  for (const std::string& node_id : run_->AvailableNodeIds()) {
    target = NodeCenter(run_->map().Get(node_id)).y;
  }
  ScrollTo(target);
  last_scroll_y_ = scroll_->getInnerContainerPosition().y;

  scheduleUpdate();
  return true;
}

void AdventureMapScene::update(float /*delta*/) {
  if (leaving_) {
    return;
  }
  // 长卷动了（拖动或者滚轮），鼠标底下的节点可能换了。
  const float scroll_y = scroll_->getInnerContainerPosition().y;
  if (std::fabs(scroll_y - last_scroll_y_) > 0.5f) {
    last_scroll_y_ = scroll_y;
    UpdateHover();
  }
  if (pending_exit_ != PendingExit::kNone) {
    const PendingExit what = pending_exit_;
    pending_exit_ = PendingExit::kNone;
    pending_node_id_.clear();
    if (what == PendingExit::kSaveAndQuit && !is_coop() && !SaveMap()) {
      abandon_armed_ = false;
      Refresh();
      return;
    }
    if (what == PendingExit::kAbandon && !abandon_armed_) {
      abandon_armed_ = true;
      Refresh();
      return;
    }
    if (what == PendingExit::kAbandon) {
      if (is_coop()) {
        LeaveCoopAdventure();
      } else {
        AbandonAdventure(run_);
      }
    }
    leaving_ = true;
    cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
    return;
  }
  if (is_coop()) {
    UpdateCoop();
    return;
  }
  if (pending_node_id_.empty()) {
    return;
  }
  abandon_armed_ = false;
  const std::string node_id = pending_node_id_;
  pending_node_id_.clear();
  if (!run_->EnterNode(node_id)) {
    return;
  }
  if (run_->phase() == RunPhase::kChoosingNode) {
    SaveMap();
    // 进去就结束的节点（只给一个遗物的宝箱）：留在地图上，重画并显示
    // 发生了什么，再把长卷滚到下一层。
    Refresh();
    for (const std::string& next_id : run_->AvailableNodeIds()) {
      ScrollTo(NodeCenter(run_->map().Get(next_id)).y);
    }
    return;
  }
  leaving_ = true;
  ShowSceneForRun(run_);
}

std::string AdventureMapScene::CoopSignature() const {
  if (!is_coop()) {
    return std::string();
  }
  return EncodeMessage(Message::AdventureState(coop_.session->party())) +
         std::to_string(coop_.session->local_slot());
}

void AdventureMapScene::UpdateCoop() {
  // 会话由状态条每帧推进；这一局已经不是连着的那一局（回了房间、断线）
  // 时也由它换界面，这里什么都不做。
  if (CoopContextFor(run_) == nullptr) {
    return;
  }
  OnlineSession& session = *coop_.session;
  if (!pending_node_id_.empty()) {
    // 点节点是投票；可以改票。主机收到后会把新的队伍状态发回来。
    abandon_armed_ = false;
    session.VoteNode(pending_node_id_);
    pending_node_id_.clear();
  }
  if (run_->phase() != RunPhase::kChoosingNode) {
    // 全队进了节点。是战斗的话等战斗开始的消息到了再换。
    if (run_->phase() != RunPhase::kInBattle || session.has_unseen_battle()) {
      leaving_ = true;
      ShowSceneForRun(run_);
    }
    return;
  }
  const std::string now = CoopSignature();
  const bool moved = run_->path().size() != drawn_path_size_;
  if (now == coop_signature_ && !moved) {
    return;
  }
  coop_signature_ = now;
  Refresh();
  if (moved) {
    // 进去就结束的节点（只给一个遗物的宝箱）：留在地图上，滚到下一层。
    for (const std::string& next_id : run_->AvailableNodeIds()) {
      ScrollTo(NodeCenter(run_->map().Get(next_id)).y);
    }
  }
}

void AdventureMapScene::Refresh() {
  content_->removeAllChildren();
  dynamic_layer_->removeAllChildren();
  tip_node_ = nullptr;
  tip_layer_->removeAllChildren();
  drawn_path_size_ = run_->path().size();
  DrawRoutes();
  DrawNodes();
  DrawSidebar();
  UpdateHover();
}

cocos2d::Vec2 AdventureMapScene::NodeCenter(const MapNode& node) const {
  // 每个节点稍微偏一点，路线看起来像手画的，不是横平竖直的格子。
  // 首领不偏，端端正正地在卷首中间。
  float dx = 0.0f;
  float dy = 0.0f;
  if (node.type() != NodeType::kBoss) {
    const unsigned hash = Hash(node.id());
    dx = (static_cast<float>(hash % 29) - 14.0f);
    dy = (static_cast<float>((hash / 29) % 23) - 11.0f);
  }
  // 逻辑坐标里行号为正的在上方；竖过来以后排在左边。
  return cocos2d::Vec2(
      kPaperCenterX - node.position().lane * kLaneSpacing + dx,
      kBottomMargin + node.position().column * kFloorSpacing + dy);
}

void AdventureMapScene::DrawPaper() {
  auto* paper = cocos2d::DrawNode::create();
  const float left = kPaperCenterX - kPaperWidth / 2;
  const float right = kPaperCenterX + kPaperWidth / 2;
  const float top = content_height_;
  // 纸和绫子上下各多画一截：拖得快的时候长卷会冲过头一点再回来，
  // 多出来的这一截卷在木杆后面，不会露出底下的背景。
  constexpr float kSpare = 90.0f;
  const float low = -kSpare;
  const float high = top + kSpare;
  // 两边的绫子，各压一道泥金的细线。
  paper->drawSolidRect(cocos2d::Vec2(left - kSilkWidth, low),
                       cocos2d::Vec2(right + kSilkWidth, high),
                       ToColor4F(kSilk));
  paper->drawSolidRect(cocos2d::Vec2(left - 5.0f, low),
                       cocos2d::Vec2(left - 3.0f, high),
                       ToColor4F(theme::kGold, 0.55f));
  paper->drawSolidRect(cocos2d::Vec2(right + 3.0f, low),
                       cocos2d::Vec2(right + 5.0f, high),
                       ToColor4F(theme::kGold, 0.55f));
  // 纸面：靠边的地方颜色深一点，像旧纸。
  paper->drawSolidRect(cocos2d::Vec2(left, low), cocos2d::Vec2(right, high),
                       ToColor4F(theme::kPaperShade));
  constexpr int kEdgeSteps = 9;
  for (int i = 1; i <= kEdgeSteps; ++i) {
    const float inset = static_cast<float>(i) * 5.0f;
    paper->drawSolidRect(cocos2d::Vec2(left + inset, low),
                         cocos2d::Vec2(right - inset, high),
                         ToColor4F(theme::kPaper, 0.22f));
  }
  // 几团很淡的水渍和墨晕，位置由这一局的种子决定。
  unsigned seed = run_->seed() * 2654435761u + 97u;
  const auto next = [&seed]() {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>((seed >> 8) & 0xFFFF) / 65535.0f;
  };
  const int stains = static_cast<int>(content_height_ / 110.0f);
  for (int i = 0; i < stains; ++i) {
    const cocos2d::Vec2 center(left + 40.0f + next() * (kPaperWidth - 80.0f),
                               next() * top);
    const float radius = 26.0f + next() * 60.0f;
    const bool ink = next() < 0.35f;
    const cocos2d::Color4F color =
        ink ? cocos2d::Color4F(0.13f, 0.12f, 0.10f, 0.006f)
            : cocos2d::Color4F(0.55f, 0.42f, 0.22f, 0.009f);
    // 一圈套一圈，越往里叠得越多，边上就是慢慢淡出去的。
    constexpr int kRings = 12;
    for (int ring = 0; ring < kRings; ++ring) {
      paper->drawSolidCircle(
          center,
          radius * (1.0f - static_cast<float>(ring) / (kRings + 2.0f)), 0.0f,
          32, 1.0f, 0.72f, color);
    }
  }
  // 纸边里面一道细细的墨线。
  const cocos2d::Color4F rule = ToColor4F(theme::kInkSoft, 0.35f);
  paper->drawSolidRect(cocos2d::Vec2(left + 12.0f, low),
                       cocos2d::Vec2(left + 13.0f, high), rule);
  paper->drawSolidRect(cocos2d::Vec2(right - 13.0f, low),
                       cocos2d::Vec2(right - 12.0f, high), rule);
  scroll_->addChild(paper, 0);

  // 卷首写这一章的名字，卷尾写一行小字。这些不随冒险的进度变。
  auto* title = MakeTitle(run_->map().name(), 34.0f, theme::kInk);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  title->setPosition(kPaperCenterX, top - 62.0f);
  FitLabelWidth(title, kPaperWidth - 120.0f);
  scroll_->addChild(title, 0);
  auto* rule_under = cocos2d::DrawNode::create();
  rule_under->drawSegment(cocos2d::Vec2(kPaperCenterX - 120.0f, top - 88.0f),
                          cocos2d::Vec2(kPaperCenterX + 120.0f, top - 88.0f),
                          0.8f, ToColor4F(theme::kInkSoft, 0.6f));
  scroll_->addChild(rule_under, 0);
  auto* foot = MakeLabel("卷尾 · 由此入阁，自下而上", 14.0f, theme::kInkSoft);
  foot->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  foot->setPosition(kPaperCenterX, 46.0f);
  scroll_->addChild(foot, 0);
}

void AdventureMapScene::DrawRollers() {
  const float width = kPaperWidth + kSilkWidth * 2 + 76.0f;
  const float left = kViewLeft + kPaperCenterX - width / 2;
  for (int which = 0; which < 2; ++which) {
    const float bottom = which == 0 ? kViewBottom - 4.0f
                                    : kViewBottom + kViewHeight - kRodHeight + 4.0f;
    // 木杆压在纸上的一点影子。
    auto* shade = cocos2d::DrawNode::create();
    for (int i = 0; i < 5; ++i) {
      const float reach = 4.0f + static_cast<float>(i) * 4.0f;
      const float y0 = which == 0 ? bottom + kRodHeight : bottom - reach;
      shade->drawSolidRect(
          cocos2d::Vec2(left + 34.0f, y0),
          cocos2d::Vec2(left + width - 34.0f, y0 + reach),
          cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.07f));
    }
    addChild(shade, 2);
    cocos2d::Node* roller = MakeRoller(width);
    roller->setPosition(left, bottom);
    addChild(roller, 2);
    // 木杆挡住的地方点不到下面的节点。
    auto* guard = cocos2d::ui::Layout::create();
    guard->setContentSize(cocos2d::Size(width, kRodHeight));
    guard->setPosition(cocos2d::Vec2(left, bottom));
    guard->setTouchEnabled(true);
    addChild(guard, 2);
  }
}

void AdventureMapScene::DrawRoutes() {
  auto* lines = cocos2d::DrawNode::create();
  const std::vector<std::string>& path = run_->path();
  const std::set<std::string> reachable = ReachableNodes(*run_);
  for (const std::unique_ptr<MapNode>& node : run_->map().nodes()) {
    for (const std::string& next_id : node->next_ids()) {
      const MapNode& next = run_->map().Get(next_id);
      // 从这个节点图标的边上连到下一个节点图标的边上。
      const cocos2d::Vec2 a = NodeCenter(*node);
      const cocos2d::Vec2 b = NodeCenter(next);
      const cocos2d::Vec2 direction = (b - a).getNormalized();
      const cocos2d::Vec2 from =
          a + direction * (IconSizeOf(node->type()) * 0.5f + 12.0f);
      // 上面那个节点的名字写在图标下面，线停在名字外面，不压着字。
      const cocos2d::Vec2 to =
          b - direction * (IconSizeOf(next.type()) * 0.5f + kNameRoom);

      bool walked = false;
      for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        if (path[i] == node->id() && path[i + 1] == next_id) {
          walked = true;
        }
      }
      // 走过的路是朱红的实线。
      if (walked) {
        lines->drawSegment(from, to, 1.7f, ToColor4F(theme::kCinnabar, 0.9f));
        continue;
      }
      // 没走的路是虚线：下一步能走的是朱红的粗线，以后还走得到的是墨色，
      // 走不到的很淡。
      const bool is_next_step =
          run_->current_node() == node.get() && run_->CanEnter(next_id);
      const bool open =
          reachable.count(node->id()) > 0 && reachable.count(next_id) > 0;
      if (is_next_step) {
        DrawDashes(lines, from, to, 3.4f, ToColor4F(theme::kCinnabar));
      } else if (open) {
        DrawDashes(lines, from, to, 2.6f, ToColor4F(theme::kInk, 0.72f));
      } else {
        DrawDashes(lines, from, to, 2.2f, ToColor4F(theme::kInkSoft, 0.26f));
      }
    }
  }
  content_->addChild(lines);
}

void AdventureMapScene::DrawNodes() {
  const std::set<std::string> reachable = ReachableNodes(*run_);

  // 纸的左边写每一层是第几层。
  std::set<int> floors_done;
  for (const std::unique_ptr<MapNode>& node : run_->map().nodes()) {
    if (!floors_done.insert(node->floor()).second) {
      continue;
    }
    auto* floor_label =
        MakeTitle(FloorNumeral(node->floor()), 17.0f, theme::kInkSoft);
    floor_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    floor_label->setOpacity(150);
    floor_label->setPosition(
        kPaperCenterX - kPaperWidth / 2 + 34.0f,
        kBottomMargin + node->position().column * kFloorSpacing);
    content_->addChild(floor_label);
  }

  for (const std::unique_ptr<MapNode>& node : run_->map().nodes()) {
    const NodeLook look = LookOf(*run_, *node, reachable);
    const cocos2d::Vec2 center = NodeCenter(*node);
    const float size = IconSizeOf(node->type());
    const bool boss = node->type() == NodeType::kBoss;

    // 图标后面垫一小块纸色，把穿过来的路线盖住。
    auto* under = cocos2d::DrawNode::create();
    under->drawSolidCircle(center, size * 0.5f + 9.0f, 0.0f, 36,
                           ToColor4F(theme::kPaper, 0.9f));
    content_->addChild(under);

    cocos2d::Node* icon = MakeMapIcon(
        node->type(), size, look == NodeLook::kLocked ? 0.28f : 1.0f);
    icon->setPosition(center);
    content_->addChild(icon);

    if (look == NodeLook::kAvailable) {
      // 可以进入：图标一大一小地动，外面一圈朱红慢慢放大又淡掉。
      icon->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
          cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(0.6f, 1.14f)),
          cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(0.6f, 1.0f)),
          nullptr)));
      auto* pulse = cocos2d::DrawNode::create();
      DrawRing(pulse, cocos2d::Vec2::ZERO, size * 0.5f + 8.0f, 2.6f,
               ToColor4F(theme::kCinnabar, 0.9f));
      pulse->setPosition(center);
      content_->addChild(pulse);
      pulse->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
          cocos2d::ScaleTo::create(0.0f, 1.0f),
          cocos2d::EaseOut::create(cocos2d::ScaleTo::create(1.0f, 1.2f), 2.0f),
          cocos2d::DelayTime::create(0.2f), nullptr)));
      auto* steady = cocos2d::DrawNode::create();
      DrawRing(steady, center, size * 0.5f + 8.0f, 1.6f,
               ToColor4F(theme::kGold, 0.95f));
      content_->addChild(steady);
    } else if (look == NodeLook::kVisited && !boss) {
      // 走过的：盖一个朱圈，像用朱笔圈过。两圈稍微错开一点。
      auto* mark = cocos2d::DrawNode::create();
      DrawRing(mark, center, size * 0.5f + 7.0f, 2.8f,
               ToColor4F(theme::kCinnabar, 0.85f));
      DrawRing(mark, center + cocos2d::Vec2(1.5f, -1.0f), size * 0.5f + 5.0f,
               1.2f, ToColor4F(theme::kCinnabar, 0.5f));
      content_->addChild(mark);
    }

    // 图标下面一行小字：地方的名字。
    auto* name = MakeLabel(node->name(), boss ? 16.0f : 13.0f, theme::kInk);
    name->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_TOP);
    // 可以进入的节点外面有一圈在放大，名字往下让一点。
    name->setPosition(center.x, center.y - size * 0.5f -
                                    (look == NodeLook::kAvailable ? 17.0f
                                                                  : 11.0f));
    name->setOpacity(look == NodeLook::kLocked ? 80 : 235);
    FitLabelWidth(name, kLaneSpacing - 20.0f);
    content_->addChild(name);

    // 现在站在哪：图标右边是角色的小头像（路线从上面走，不会被挡住）。
    if (run_->current_node() == node.get()) {
      cocos2d::Node* here = MakeUnitIcon(run_->state().character_name(), 38.0f,
                                         theme::kCinnabar);
      here->setPosition(center.x + size * 0.5f + 8.0f, center.y - 19.0f);
      content_->addChild(here);
    }

    // 联机：投了这个节点的人，头像排在图标左边。自己的那一票边是朱红的。
    if (is_coop() && look == NodeLook::kAvailable) {
      const PartyState& party = coop_.session->party();
      const std::size_t me =
          static_cast<std::size_t>(coop_.session->local_slot());
      constexpr float kVoter = 30.0f;
      float x = center.x - size * 0.5f - 12.0f;
      for (std::size_t i = 0; i < party.members.size(); ++i) {
        const PartyMember& member = party.members[i];
        if (!member.present || member.vote != node->id()) {
          continue;
        }
        x -= kVoter;
        cocos2d::Node* voter = MakeUnitIcon(
            member.name, kVoter, i == me ? theme::kCinnabar : theme::kInkSoft);
        voter->setPosition(x, center.y - kVoter / 2);
        content_->addChild(voter);
        x -= 3.0f;
      }
    }

    if (look == NodeLook::kAvailable) {
      const std::string node_id = node->id();
      const float reach = size * 0.5f + 12.0f;
      auto* hit = cocos2d::ui::Layout::create();
      hit->setContentSize(cocos2d::Size(reach * 2, reach * 2 + 18.0f));
      hit->setPosition(cocos2d::Vec2(center.x - reach, center.y - reach - 18.0f));
      hit->setTouchEnabled(true);
      hit->addClickEventListener([this, node_id](cocos2d::Ref* /*sender*/) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
        if (touch_previewed_) return;
#endif
        pending_node_id_ = node_id;
      });
      content_->addChild(hit);
    }
  }
}

void AdventureMapScene::ScrollBy(float amount) {
  scroll_->stopAutoScroll();
  cocos2d::Vec2 position = scroll_->getInnerContainerPosition();
  const float lowest = std::min(0.0f, kViewHeight - content_height_);
  // 内容往下挪（y 变小），露出来的就是更靠上的部分。
  position.y = std::max(lowest, std::min(0.0f, position.y - amount));
  scroll_->setInnerContainerPosition(position);
}

void AdventureMapScene::ScrollTo(float content_y) {
  cocos2d::Vec2 position = scroll_->getInnerContainerPosition();
  const float lowest = std::min(0.0f, kViewHeight - content_height_);
  position.y =
      std::max(lowest, std::min(0.0f, kViewHeight * 0.42f - content_y));
  scroll_->setInnerContainerPosition(position);
}

void AdventureMapScene::UpdateHover() {
  const MapNode* found = nullptr;
  const cocos2d::Rect view(kViewLeft, kViewBottom + kRodHeight, kViewWidth,
                           kViewHeight - kRodHeight * 2);
  if (!leaving_ && view.containsPoint(mouse_)) {
    const cocos2d::Vec2 on_scroll =
        mouse_ - cocos2d::Vec2(kViewLeft, kViewBottom) -
        scroll_->getInnerContainerPosition();
    for (const std::unique_ptr<MapNode>& node : run_->map().nodes()) {
      const float reach = IconSizeOf(node->type()) * 0.5f + 12.0f;
      if (NodeCenter(*node).getDistance(on_scroll) <= reach) {
        found = node.get();
      }
    }
  }
  if (found != tip_node_) {
    ShowNodeTip(found);
  }
  if (tip_node_ == nullptr) {
    return;
  }
  // 说明框放在鼠标右下方；靠近屏幕边缘时挪回来，下面放不下就放到上面。
  const cocos2d::Size box = tip_layer_->getContentSize();
  const float x =
      std::max(4.0f, std::min(mouse_.x + 18.0f, kScreenWidth - box.width - 4.0f));
  float y = mouse_.y - box.height - 16.0f;
  if (y < 4.0f) {
    y = mouse_.y + 16.0f;
  }
  tip_layer_->setPosition(x, y);
}

void AdventureMapScene::ShowNodeTip(const MapNode* node) {
  tip_node_ = node;
  tip_layer_->removeAllChildren();
  if (node == nullptr) {
    return;
  }
  const GameContent& content = GameContent::Instance();
  const std::set<std::string> reachable = ReachableNodes(*run_);
  const NodeLook look = LookOf(*run_, *node, reachable);
  const char* status = "还没走到";
  if (look == NodeLook::kAvailable) {
    status = is_coop() ? "点击投票" : "点击进入";
  } else if (look == NodeLook::kVisited) {
    status = "已通过";
  } else if (look == NodeLook::kLocked) {
    status = "选了别的路，走不到了";
  }

  constexpr float kWidth = 290.0f;
  constexpr float kPadding = 12.0f;
  constexpr float kPortrait = 44.0f;
  // 从上往下排：先把每一行做出来，量好高度，再装进框里。
  std::vector<cocos2d::Node*> rows;
  std::vector<float> heights;
  auto* title = MakeTitle(node->name(), 21.0f, kGoldText);
  rows.push_back(title);
  heights.push_back(title->getContentSize().height + 2.0f);
  auto* kind = MakeLabel("第 " + std::to_string(node->floor()) + " 层 · " +
                             ToName(node->type()) + "（" + status + "）",
                         13.0f, kDimText);
  rows.push_back(kind);
  heights.push_back(kind->getContentSize().height + 8.0f);
  // 战斗节点：这一战每个敌人的头像排一行。
  const std::vector<std::string>& enemy_ids = node->EnemyIds();
  if (!enemy_ids.empty()) {
    auto* portraits = cocos2d::Node::create();
    const float step =
        std::min(kPortrait + 5.0f,
                 (kWidth - kPortrait) /
                     std::max(1.0f, static_cast<float>(enemy_ids.size()) - 1.0f));
    for (std::size_t i = 0; i < enemy_ids.size(); ++i) {
      cocos2d::Node* portrait = MakeUnitIcon(
          content.CreateEnemy(enemy_ids[i])->name(), kPortrait,
          node->type() == NodeType::kBattle ? theme::kInkSoft
                                            : theme::kCinnabar);
      portrait->setPosition(static_cast<float>(i) * step, 0.0f);
      portraits->addChild(portrait);
    }
    portraits->setContentSize(cocos2d::Size(kWidth, kPortrait));
    rows.push_back(portraits);
    heights.push_back(kPortrait + 8.0f);
  }
  auto* description =
      MakeLabel(node->Describe(content), 14.0f, kBodyText, kWidth);
  rows.push_back(description);
  heights.push_back(description->getContentSize().height);

  float total = kPadding * 2;
  for (const float height : heights) {
    total += height;
  }
  const cocos2d::Size box_size(kWidth + kPadding * 2, total);
  cocos2d::ui::Layout* box = MakePanel(box_size, kTipColor);
  float top = total - kPadding;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    rows[i]->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    rows[i]->setPosition(kPadding, top);
    box->addChild(rows[i]);
    top -= heights[i];
  }
  tip_layer_->setContentSize(box_size);
  tip_layer_->addChild(box);
}

float AdventureMapScene::DrawParty(cocos2d::Node* panel, float top,
                                   float inner) {
  const PartyState& party = coop_.session->party();
  const std::size_t me = static_cast<std::size_t>(coop_.session->local_slot());
  auto* title = MakeLabel("队伍（票数一样时听带路人的）", 14.0f, kDimText);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  title->setPosition(16.0f, top);
  panel->addChild(title);
  top -= 24.0f;

  constexpr float kHead = 36.0f;
  constexpr float kRow = 46.0f;
  for (std::size_t i = 0; i < party.members.size(); ++i) {
    const PartyMember& member = party.members[i];
    const bool leader = static_cast<int>(i) == party.leader && member.present;
    cocos2d::Node* head = MakeUnitIcon(
        member.name, kHead, i == me ? theme::kCinnabar : theme::kInkSoft);
    head->setPosition(16.0f, top - kHead);
    panel->addChild(head);

    // 第一行：名字（自己的后面带「你」），右边是生命。
    std::string name = member.name;
    if (i == me) {
      name += "（你）";
    }
    if (leader) {
      name += " · 带路";
    }
    auto* name_label = MakeLabel(
        name, 16.0f,
        !member.present ? kDimText : (leader ? kGoldText : kBodyText));
    name_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    name_label->setPosition(16.0f + kHead + 10.0f, top + 1.0f);
    panel->addChild(name_label);
    if (member.present) {
      auto* hp = MakeLabel("生命 " + std::to_string(member.hp) + "/" +
                               std::to_string(member.max_hp),
                           14.0f, kHpText);
      hp->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_RIGHT);
      hp->setPosition(16.0f + inner, top - 1.0f);
      panel->addChild(hp);
    }

    // 第二行：现在在做什么；投了票的写投了哪里。
    std::string status = PartyStatusText(member);
    const std::vector<std::string> open_nodes = run_->AvailableNodeIds();
    if (member.present && std::find(open_nodes.begin(), open_nodes.end(),
                                    member.vote) != open_nodes.end()) {
      status += "：" + run_->map().Get(member.vote).name();
    }
    const bool waiting = member.present &&
                         member.phase == RunPhase::kChoosingNode &&
                         member.vote.empty();
    auto* status_label =
        MakeLabel(status, 14.0f, waiting ? kHintText : kDimText);
    status_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    status_label->setPosition(16.0f + kHead + 10.0f, top - 21.0f);
    FitLabelWidth(status_label, inner - kHead - 10.0f);
    panel->addChild(status_label);
    top -= kRow;
  }
  return top - 4.0f;
}

bool AdventureMapScene::SaveMap() {
  const auto status = save_store::SaveRun(*run_);
  save_failed_ = status == save_store::SaveResult::kFailed;
  if (save_failed_) {
    save_notice_ = "保存失败，请检查空间和权限后重试";
  } else if (status == save_store::SaveResult::kSaved) {
    save_notice_ = "进度已保存，备份未更新";
  } else {
    save_notice_ = "已保存并备份";
  }
  return !save_failed_;
}

void AdventureMapScene::DrawSidebar() {
  const GameContent& content = GameContent::Instance();
  const cocos2d::Size size(kSideWidth, kViewHeight);
  cocos2d::ui::Layout* panel = MakePanel(size, kPanelColor);
  panel->setPosition(cocos2d::Vec2(kSideLeft, kViewBottom));
  const float inner = size.width - 32.0f;
  float top = size.height - 14.0f;

  // ---- 章节名 ----
  auto* title = MakeLabel(run_->map().name(), 26.0f);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  title->setPosition(16.0f, top);
  FitLabelWidth(title, inner);
  panel->addChild(title);
  top -= 40.0f;
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  auto* how = MakeLabel("上下拖动长卷，长按节点看说明", 13.0f, kDimText);
#else
  auto* how = MakeLabel("滚轮或按住拖动，上下看整张长卷", 13.0f, kDimText);
#endif
  how->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  how->setPosition(16.0f, top);
  panel->addChild(how);
  top -= 28.0f;

  if (is_coop()) {
    top = DrawParty(panel, top, inner);
  } else {
  // ---- 图例：每种节点的图标画在一小块纸上，右边是名字，排成两列 ----
  const NodeType kinds[] = {
      NodeType::kBattle, NodeType::kElite, NodeType::kEvent, NodeType::kShop,
      NodeType::kRest,   NodeType::kTreasure, NodeType::kBoss};
  const int kind_count = static_cast<int>(sizeof(kinds) / sizeof(kinds[0]));
  constexpr float kChip = 34.0f;
  constexpr float kLegendRow = 42.0f;
  for (int i = 0; i < kind_count; ++i) {
    const float x = 16.0f + static_cast<float>(i % 2) * (inner / 2);
    const float y = top - static_cast<float>(i / 2) * kLegendRow - kChip;
    cocos2d::DrawNode* chip = MakeRoundedBox(
        cocos2d::Size(kChip, kChip), 6.0f, ToColor4F(theme::kPaper), 1.0f,
        ToColor4F(theme::kPaperShade));
    chip->setPosition(x, y);
    panel->addChild(chip);
    cocos2d::Node* icon = MakeMapIcon(
        kinds[i], kinds[i] == NodeType::kBoss ? kChip * 0.74f : kChip * 0.8f);
    icon->setPosition(x + kChip / 2, y + kChip / 2);
    panel->addChild(icon);
    auto* name = MakeLabel(ToName(kinds[i]), 16.0f, kBodyText);
    name->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_LEFT);
    name->setPosition(x + kChip + 9.0f, y + kChip / 2);
    panel->addChild(name);
  }
  top -= static_cast<float>((kind_count + 1) / 2) * kLegendRow + 6.0f;
  }

  auto* divider = cocos2d::DrawNode::create();
  divider->drawSegment(cocos2d::Vec2(16.0f, top),
                       cocos2d::Vec2(size.width - 16.0f, top), 0.6f,
                       ToColor4F(kDimText, 0.4f));
  panel->addChild(divider);
  top -= 12.0f;

  // ---- 下一步能去哪 ----
  const std::vector<std::string> available = run_->AvailableNodeIds();
  std::string hint_text = available.size() > 1
                              ? "前面有岔路，点一个闪动的节点"
                              : "点闪动的节点继续前进";
  if (is_coop()) {
    hint_text = run_->phase() == RunPhase::kChoosingNode
                    ? "点闪动的节点投票，都投了就出发"
                    : "全队出发了，马上开打……";
  }
  auto* hint = MakeLabel(hint_text, 17.0f, kHintText);
  hint->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  hint->setPosition(16.0f, top);
  panel->addChild(hint);
  top -= 30.0f;

  // 每个节点一段：名字和种类一行，下面是说明；战斗节点右边排敌人的头像。
  constexpr float kHead = 30.0f;
  for (const std::string& node_id : available) {
    const MapNode& node = run_->map().Get(node_id);
    std::string description = node.Describe(content);
    // 说明里的换行在这里改成分号，少占几行。
    std::size_t newline = description.find('\n');
    while (newline != std::string::npos) {
      description.replace(newline, 1, "；");
      newline = description.find('\n');
    }
    const std::vector<std::string>& enemy_ids = node.EnemyIds();
    float heads_left = size.width - 16.0f;
    for (auto id = enemy_ids.rbegin(); id != enemy_ids.rend(); ++id) {
      heads_left -= kHead + 2.0f;
      if (heads_left < size.width * 0.5f) {
        break;  // 敌人太多时只排得下这么多个头像
      }
      cocos2d::Node* head = MakeUnitIcon(content.CreateEnemy(*id)->name(),
                                         kHead, theme::kInkSoft);
      head->setPosition(heads_left, top - kHead + 2.0f);
      panel->addChild(head);
    }
    auto* name = MakeLabel(
        std::string(ToName(node.type())) + " · " + node.name(), 16.0f,
        kGoldText);
    name->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    name->setPosition(16.0f, top);
    FitLabelWidth(name, heads_left - 24.0f);
    panel->addChild(name);
    top -= std::max(22.0f, enemy_ids.empty() ? 0.0f : kHead + 2.0f);
    auto* text = MakeLabel(description, 14.0f, kBodyText, inner);
    text->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    text->setPosition(16.0f, top);
    panel->addChild(text);
    top -= text->getContentSize().height + 10.0f;
  }

  // 最近发生的事（例如休整回了多少血、奇遇的结果）。
  if (!run_->last_message().empty()) {
    auto* message = MakeLabel(run_->last_message(), 14.0f, kGoldText, inner);
    message->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    message->setPosition(16.0f, std::max(top - 4.0f, 196.0f));
    panel->addChild(message);
  }

  // ---- 最下面：这一局走了多远、难度和种子，「存档退出」和「放弃冒险」 ----
  auto* progress =
      MakeLabel("共 " + std::to_string(run_->chapter_count()) + " 章    已赢 " +
                    std::to_string(run_->battles_won()) + " 场",
                15.0f, kDimText);
  progress->setPosition(16.0f, 96.0f);
  panel->addChild(progress);
  // 记下种子，开局时填进去就能把这一局重新打一遍。
  auto* seed = MakeLabel(is_coop() ? std::string("联机冒险    不存档、不记战绩")
                                   : DifficultyName(run_->difficulty()) +
                                         "    种子 " +
                                         std::to_string(run_->seed()),
                         15.0f, kDimText);
  seed->setPosition(16.0f, 72.0f);
  panel->addChild(seed);

  if (is_coop()) {
    // 联机冒险没有存档：只有「离开」，点两次。离开后队友接着走。
    auto* leave = MakeButton(
        abandon_armed_ ? "确定离开？队友会接着走" : "离开冒险",
        cocos2d::Size(inner, 46.0f),
        abandon_armed_ ? cocos2d::Color3B(150, 60, 44)
                       : cocos2d::Color3B(84, 76, 66),
        [this] { pending_exit_ = PendingExit::kAbandon; });
    leave->setPosition(cocos2d::Vec2(16.0f, 14.0f));
    panel->addChild(leave);
    dynamic_layer_->addChild(panel);
    return;
  }

  auto* saved = MakeLabel(save_notice_, 15.0f,
                          save_failed_ ? cocos2d::Color3B(248, 152, 113) : kGoldText);
  FitLabelWidth(saved, inner);
  saved->setPosition(16.0f, 122.0f);
  panel->addChild(saved);

  // 只有确认进度已经写入后，才切回主菜单。
  const cocos2d::Size button((inner - 12.0f) / 2, 46.0f);
  auto* save_quit =
      MakeButton(save_failed_ ? "重试并退出" : "存档退出", button, cocos2d::Color3B(52, 82, 120),
                 [this] { pending_exit_ = PendingExit::kSaveAndQuit; });
  save_quit->setPosition(cocos2d::Vec2(16.0f, 14.0f));
  panel->addChild(save_quit);

  // 放弃要点两次：第一次只是把按钮换成「确定放弃？」。
  auto* abandon = MakeButton(abandon_armed_ ? "确定放弃？" : "放弃冒险", button,
                             abandon_armed_ ? cocos2d::Color3B(150, 60, 44)
                                            : cocos2d::Color3B(84, 76, 66),
                             [this] { pending_exit_ = PendingExit::kAbandon; });
  abandon->setPosition(cocos2d::Vec2(16.0f + button.width + 12.0f, 14.0f));
  panel->addChild(abandon);

  dynamic_layer_->addChild(panel);
}

}  // namespace deckbuilder
