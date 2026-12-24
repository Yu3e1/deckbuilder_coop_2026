#include "scenes/run_top_bar.h"

#include <algorithm>
#include <memory>
#include <new>

#include "core/content/game_content.h"
#include "core/item/item_definitions.h"
#include "net/message.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/save_store.h"
#include "ui/deck_picker.h"
#include "ui/pill_view.h"
#include "ui/settings_panel.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kBarColor(30, 27, 24);
const cocos2d::Color3B kOverlayColor(24, 22, 21);
const cocos2d::Color3B kButtonColor(84, 76, 66);
const cocos2d::Color3B kRelicColor(150, 108, 44);
const cocos2d::Color3B kHpText(230, 120, 120);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kBodyText(226, 218, 200);

constexpr float kBarBottom = kScreenHeight - RunTopBar::kHeight;
constexpr float kRelicSide = 26.0f;
constexpr float kPillSide = 28.0f;

// 一个字符串的第一个字（UTF-8）占几个字节。
std::size_t FirstCharBytes(const std::string& text) {
  if (text.empty()) {
    return 0;
  }
  const unsigned char lead = static_cast<unsigned char>(text[0]);
  const std::size_t bytes = lead >= 0xF0   ? 4
                            : lead >= 0xE0 ? 3
                            : lead >= 0xC0 ? 2
                                           : 1;
  return std::min(bytes, text.size());
}

}  // namespace

constexpr float RunTopBar::kHeight;

RunTopBar* RunTopBar::Create(const AdventureRunPtr& run, bool show_party) {
  auto* bar = new (std::nothrow) RunTopBar();
  if (bar != nullptr && bar->Init(run, show_party)) {
    bar->autorelease();
    return bar;
  }
  delete bar;
  return nullptr;
}

bool RunTopBar::Init(const AdventureRunPtr& run, bool show_party) {
  if (!cocos2d::Node::init() || run == nullptr) {
    return false;
  }
  run_ = run;
  show_party_ = show_party;
  if (const OnlineContext* coop = CoopContextFor(run)) {
    coop_ = *coop;
  }
  party_layer_ = cocos2d::Node::create();
  addChild(party_layer_);
  bar_layer_ = cocos2d::Node::create();
  addChild(bar_layer_);
  notice_layer_ = cocos2d::Node::create();
  addChild(notice_layer_, 3);
  overlay_layer_ = cocos2d::Node::create();
  addChild(overlay_layer_, 1);
  tips_ = HoverTips::Create();
  addChild(tips_, 2);

  signature_ = Signature();
  DrawBar();
  if (coop_.session != nullptr) {
    party_signature_ =
        EncodeMessage(Message::AdventureState(coop_.session->party()));
    DrawParty();
  }
  scheduleUpdate();
  return true;
}

std::string RunTopBar::Signature() const {
  const RunState& state = run_->state();
  const MapNode* node = run_->current_node();
  std::string text = std::to_string(state.hp()) + "/" +
                     std::to_string(state.max_hp()) + "/" +
                     std::to_string(state.gold()) + "/" +
                     std::to_string(state.relic_ids().size()) + "/" +
                     std::to_string(run_->chapter_index()) + "/" +
                     (node != nullptr ? node->id() : std::string());
  // 精修会换掉牌组里的一张牌而张数不变，所以把每张牌都算进去。
  for (const std::string& card_id : state.deck_ids()) {
    text += "/" + card_id;
  }
  for (const std::string& item_id : state.item_ids()) {
    text += "/" + item_id;
  }
  return text;
}

void RunTopBar::UpdateCoop() {
  if (coop_.session == nullptr || leaving_) {
    return;
  }
  OnlineSession& session = *coop_.session;
  session.Update();
  connection_notice_.Update(this, session, 672, 699);
  if (session.state() == SessionState::kDisconnected) {
    if (!lost_) {
      lost_ = true;
      DrawLostNotice();
    }
    return;
  }
  if (session.adventure_run() != run_) {
    // 主机带大家回了房间，这一局到此为止。
    leaving_ = true;
    cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(coop_));
    return;
  }
  const std::string now =
      EncodeMessage(Message::AdventureState(session.party()));
  if (now != party_signature_) {
    party_signature_ = now;
    DrawParty();
  }
}

void RunTopBar::DrawParty() {
  party_layer_->removeAllChildren();
  if (!show_party_ || coop_.session == nullptr) {
    return;
  }
  // 状态条下面靠右的一行：每个队友的生命和现在在做什么。
  const PartyState& party = coop_.session->party();
  const std::size_t me = static_cast<std::size_t>(coop_.session->local_slot());
  std::string text;
  for (std::size_t i = 0; i < party.members.size(); ++i) {
    const PartyMember& member = party.members[i];
    if (i == me) {
      continue;
    }
    text += (text.empty() ? "队友    " : "        ") + member.name;
    if (member.present) {
      text += " " + std::to_string(member.hp) + "/" +
              std::to_string(member.max_hp);
    }
    text += " · " + PartyStatusText(member);
  }
  if (text.empty()) {
    text = "队友都离开了，你一个人接着走";
  }
  auto* label = MakeLabel(text, 15.0f, kBodyText);
  const cocos2d::Size size(label->getContentSize().width + 24.0f, 24.0f);
  cocos2d::ui::Layout* back = MakePanel(size, kBarColor);
  back->setBackGroundColorOpacity(215);
  back->setPosition(
      cocos2d::Vec2(kScreenWidth - size.width - 12.0f, kBarBottom - 30.0f));
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_LEFT);
  label->setPosition(12.0f, size.height / 2);
  back->addChild(label);
  party_layer_->addChild(back);
}

void RunTopBar::DrawLostNotice() {
  notice_layer_->removeAllChildren();
  cocos2d::ui::Layout* mask =
      MakePanel(cocos2d::Size(kScreenWidth, kScreenHeight), kOverlayColor);
  mask->setBackGroundColorOpacity(225);
  mask->setTouchEnabled(true);  // 挡住下面界面上的点击
  notice_layer_->addChild(mask);
  auto* title = MakeLabel("连接已断开", 64.0f, kHpText);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  title->setPosition(kScreenWidth / 2, 440.0f);
  notice_layer_->addChild(title);
  auto* detail =
      MakeLabel(coop_.session->is_dedicated()
                    ? "和服务器的连接断开了，这一局联机冒险无法继续"
                    : "和房主的连接断开了，这一局联机冒险无法继续",
                22.0f, kBodyText);
  detail->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  detail->setPosition(kScreenWidth / 2, 368.0f);
  notice_layer_->addChild(detail);
  cocos2d::ui::Layout* back = MakeButton(
      "返回主菜单", cocos2d::Size(240.0f, 60.0f), kButtonColor, [this] {
        if (leaving_) {
          return;
        }
        leaving_ = true;
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  back->setPosition(cocos2d::Vec2(kScreenWidth / 2 - 120.0f, 250.0f));
  notice_layer_->addChild(back);
}

void RunTopBar::update(float /*delta*/) {
  UpdateCoop();
  if (leaving_) {
    return;
  }
  if (has_pending_overlay_) {
    has_pending_overlay_ = false;
    overlay_ = pending_overlay_;
    // 牌组一览或者设置盖着的时候，遗物不弹说明。
    tips_->SetEnabled(overlay_ == Overlay::kNone);
    DrawOverlay();
  }
  const std::string now = Signature();
  if (now != signature_) {
    signature_ = now;
    DrawBar();
    if (overlay_ == Overlay::kDeck) {
      DrawOverlay();
    }
  }
}

void RunTopBar::DrawBar() {
  bar_layer_->removeAllChildren();
  tips_->Clear();
  const GameContent& content = GameContent::Instance();
  const RunState& state = run_->state();

  cocos2d::ui::Layout* strip =
      MakePanel(cocos2d::Size(kScreenWidth, kHeight), kBarColor);
  strip->setPosition(cocos2d::Vec2(0.0f, kBarBottom));
  bar_layer_->addChild(strip);
  // 下沿一条细线，把状态条和下面的内容分开。
  auto* rule = cocos2d::DrawNode::create();
  rule->drawSegment(cocos2d::Vec2(0.0f, kBarBottom),
                    cocos2d::Vec2(kScreenWidth, kBarBottom), 0.6f,
                    cocos2d::Color4F(0.93f, 0.9f, 0.8f, 0.3f));
  bar_layer_->addChild(rule);

  const float middle = kBarBottom + kHeight / 2;
  float x = 16.0f;
  // 从左往右一项一项排，每项之间留一点空。
  const auto place = [this, middle, &x](cocos2d::Label* label, float gap) {
    label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_LEFT);
    label->setPosition(x, middle);
    bar_layer_->addChild(label);
    x += label->getContentSize().width + gap;
  };
  place(MakeTitle(state.character_name(), 22.0f), 22.0f);
  place(MakeLabel("生命 " + std::to_string(state.hp()) + " / " +
                      std::to_string(state.max_hp()),
                  18.0f, kHpText),
        22.0f);
  place(MakeLabel("墨锭 " + std::to_string(state.gold()), 18.0f, kGoldText),
        22.0f);
  const MapNode* node = run_->current_node();
  std::string where = "第 " + std::to_string(run_->chapter_index() + 1) + " 章";
  if (node != nullptr) {
    where += " · 第 " + std::to_string(node->floor()) + " 层";
  }
  place(MakeLabel(where, 16.0f, kDimText), 26.0f);

  // 右边两个按钮先定位置，遗物排在中间剩下的地方。
  const cocos2d::Size deck_size(112.0f, 30.0f);
  const cocos2d::Size settings_size(72.0f, 30.0f);
  const float settings_x = kScreenWidth - settings_size.width - 12.0f;
  const float deck_x = settings_x - deck_size.width - 10.0f;
  cocos2d::ui::Layout* deck =
      MakeButton("牌组 " + std::to_string(state.deck_ids().size()), deck_size,
                 kButtonColor, [this] {
                   has_pending_overlay_ = true;
                   pending_overlay_ = Overlay::kDeck;
                 });
  deck->setPosition(cocos2d::Vec2(deck_x, middle - deck_size.height / 2));
  bar_layer_->addChild(deck);
  cocos2d::ui::Layout* settings_button =
      MakeButton("设置", settings_size, kButtonColor, [this] {
        has_pending_overlay_ = true;
        pending_overlay_ = Overlay::kSettings;
      });
  settings_button->setPosition(
      cocos2d::Vec2(settings_x, middle - settings_size.height / 2));
  bar_layer_->addChild(settings_button);

  // 墨丸：最多三颗，排在遗物前面。
  for (const std::string& item_id : state.item_ids()) {
    const Card& item = content.items().Get(item_id);
    cocos2d::Node* pill = MakePill(item_id, item.name(), kPillSide);
    pill->setPosition(x, middle - kPillSide / 2);
    bar_layer_->addChild(pill);
    tips_->Add(cocos2d::Rect(x, middle - kPillSide / 2, kPillSide, kPillSide),
               PillTip(item.name(), item.Description(), "在战斗里使用"));
    x += kPillSide + 5.0f;
  }
  if (!state.item_ids().empty()) {
    x += 10.0f;
  }

  // 遗物：每个一枚小印，写它名字的第一个字。放不下的不画，牌组一览里
  // 有全部遗物的说明。
  for (const std::string& relic_id : state.relic_ids()) {
    if (x + kRelicSide > deck_x - 16.0f) {
      break;
    }
    const std::unique_ptr<Relic> relic = content.CreateRelic(relic_id);
    const std::string name = relic->name();
    cocos2d::Node* seal =
        MakeSeal(name.substr(0, FirstCharBytes(name)), kRelicSide, kRelicColor);
    seal->setPosition(x, middle - kRelicSide / 2);
    bar_layer_->addChild(seal);
    tips_->Add(
        cocos2d::Rect(x, middle - kRelicSide / 2, kRelicSide, kRelicSide),
        "【" + name + "】" + relic->description());
    x += kRelicSide + 5.0f;
  }
}

void RunTopBar::DrawOverlay() {
  overlay_layer_->removeAllChildren();
  if (overlay_ == Overlay::kNone) {
    return;
  }
  if (overlay_ == Overlay::kSettings) {
    // 中途退出：这一局直接作废。不记进战绩，存档也删掉，主菜单上不会
    // 再有「继续冒险」。
    SettingsPanel::QuitOption quit;
    if (coop_.session != nullptr) {
      // 联机冒险：离开就是断开连接，单人冒险的存档不动。
      quit.note = coop_.session->is_host()
                      ? "你是房主：退出后房间关闭，大家的这一局都结束"
                      : "队友接着走；你回不到这一局了";
      quit.on_quit = [] {
        LeaveCoopAdventure();
        cocos2d::Director::getInstance()->replaceScene(
            MainMenuScene::create());
      };
    } else {
      quit.note = "这一局冒险的进度和存档都不保留";
      quit.on_quit = [] {
        save_store::DeleteRun();
        cocos2d::Director::getInstance()->replaceScene(
            MainMenuScene::create());
      };
    }
    overlay_layer_->addChild(SettingsPanel::Create(
        nullptr,
        [this] {
          has_pending_overlay_ = true;
          pending_overlay_ = Overlay::kNone;
        },
        quit));
    return;
  }

  const GameContent& content = GameContent::Instance();
  const RunState& state = run_->state();
  // 不透明的底，同时挡住下面界面上的点击。
  cocos2d::ui::Layout* mask =
      MakePanel(cocos2d::Size(kScreenWidth, kScreenHeight), kOverlayColor);
  mask->setTouchEnabled(true);
  overlay_layer_->addChild(mask);

  auto* title =
      MakeLabel("牌组（" + std::to_string(state.deck_ids().size()) + " 张）",
                30.0f, kGoldText);
  title->setPosition(30.0f, 668.0f);
  overlay_layer_->addChild(title);

  std::string summary = run_->build_index() == 0 ? "自由选牌" : "金框标出当前流派";
  const auto& paths = run_->build_paths();
  for (std::size_t i = 1; i < paths.size(); ++i) {
    summary += "      " + paths[i].name() + " " +
               std::to_string(paths[i].Count(state.deck_ids())) + " 张";
    if (i == run_->build_index()) summary += "（当前）";
  }
  auto* build = MakeLabel(summary, 19.0f, kBodyText);
  build->setPosition(310.0f, 673.0f);
  FitLabelWidth(build, 730.0f);
  overlay_layer_->addChild(build);

  cocos2d::ui::Layout* close =
      MakeButton("返回", cocos2d::Size(180.0f, 44.0f), kButtonColor, [this] {
        has_pending_overlay_ = true;
        pending_overlay_ = Overlay::kNone;
      });
  close->setPosition(cocos2d::Vec2(1070.0f, 664.0f));
  overlay_layer_->addChild(close);

  std::vector<bool> matches;
  for (const auto& id : state.deck_ids()) {
    matches.push_back(run_->build_path().Matches(id));
  }
  DeckPicker* grid = DeckPicker::Create(state.deck_ids(), {}, nullptr, matches);
  grid->setPosition(19.0f, 200.0f);
  overlay_layer_->addChild(grid);

  std::string relic_text;
  for (const std::string& relic_id : state.relic_ids()) {
    const std::unique_ptr<Relic> relic = content.CreateRelic(relic_id);
    if (!relic_text.empty()) {
      relic_text += "    ";
    }
    relic_text += "【" + relic->name() + "】" + relic->description();
  }
  auto* relic_title =
      MakeLabel("遗物（" + std::to_string(state.relic_ids().size()) + "）",
                20.0f, kGoldText);
  relic_title->setPosition(30.0f, 164.0f);
  overlay_layer_->addChild(relic_title);

  if (relic_text.empty()) {
    relic_text = "还没有遗物";
  }
  // 墨丸接在遗物后面另起一行。
  std::string item_text;
  for (const std::string& item_id : state.item_ids()) {
    const Card& item = content.items().Get(item_id);
    item_text += "    【" + item.name() + "】" + item.Description();
  }
  relic_text += "\n墨丸（" + std::to_string(state.item_ids().size()) + " / " +
                std::to_string(kMaxItems) + "）" +
                (item_text.empty() ? "    身上没有墨丸" : item_text);
  auto* relics = MakeLabel(relic_text, 15.0f, kBodyText, 1220.0f);
  relics->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  relics->setPosition(30.0f, 156.0f);
  overlay_layer_->addChild(relics);
}

}  // namespace deckbuilder
