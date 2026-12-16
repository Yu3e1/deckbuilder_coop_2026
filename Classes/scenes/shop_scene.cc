#include "scenes/shop_scene.h"

#include <cstddef>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "core/item/item_definitions.h"
#include "scenes/run_top_bar.h"
#include "ui/card_view.h"
#include "ui/deck_picker.h"
#include "ui/glossary.h"
#include "ui/pill_view.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kRelicColor(74, 62, 40);
const cocos2d::Color3B kPillPanelColor(52, 50, 58);
const cocos2d::Color3B kSoldColor(34, 32, 30);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kSoldText(168, 162, 152);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kHintText(200, 220, 200);
const cocos2d::Color3B kBodyText(226, 218, 200);

std::string PriceText(const ShopItem& item, int gold) {
  if (item.sold) {
    return "已售出";
  }
  std::string text = std::to_string(item.price) + " 墨锭";
  return gold >= item.price ? text + " · 点击购买" : text + " · 墨锭不够";
}

}  // namespace

ShopScene* ShopScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) ShopScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool ShopScene::InitWithRun(const AdventureRunPtr& run) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  run_ = run;
  addChild(MakeBackdrop());
  dynamic_layer_ = cocos2d::Node::create();
  addChild(dynamic_layer_);
  tips_ = HoverTips::Create();
  addChild(tips_, 5);
  addChild(RunTopBar::Create(run_), 10);
  Refresh();
  scheduleUpdate();
  return true;
}

void ShopScene::Queue(std::function<void()> action) {
  pending_action_ = std::move(action);
}

void ShopScene::update(float /*delta*/) {
  if (leaving_ || !pending_action_) {
    return;
  }
  // 先把动作拿出来再执行：动作里可能又排进新的动作。
  const std::function<void()> action = std::move(pending_action_);
  pending_action_ = nullptr;
  action();
  if (run_->phase() != RunPhase::kInShop) {
    leaving_ = true;
    ShowSceneForRun(run_);
    return;
  }
  Refresh();
}

void ShopScene::Refresh() {
  dynamic_layer_->removeAllChildren();
  tips_->Clear();
  if (choosing_removal_) {
    DrawRemovalPicker();
  } else {
    DrawGoods();
  }
}

void ShopScene::DrawGoods() {
  const GameContent& content = GameContent::Instance();
  const RunState& state = run_->state();
  const ShopStock& shop = run_->shop();
  const MapNode* node = run_->current_node();

  auto* title =
      MakeLabel("墨坊 · " + (node != nullptr ? node->name() : std::string()),
                30.0f, kGoldText);
  title->setPosition(30.0f, 638.0f);
  dynamic_layer_->addChild(title);
  // 现在有多少墨锭、多少生命，看顶上的状态条。

  // 三张牌。
  const cocos2d::Size card_size(240.0f, 290.0f);
  for (std::size_t i = 0; i < shop.cards.size(); ++i) {
    const ShopItem& item = shop.cards[i];
    cocos2d::ui::Layout* panel =
        MakeCardPanel(content.cards().Get(item.id), card_size, item.sold);
    panel->setPosition(
        cocos2d::Vec2(30.0f + static_cast<float>(i) * 256.0f, 336.0f));
    tips_->Add(cocos2d::Rect(panel->getPosition(), card_size),
               KeywordNotes(content.cards().Get(item.id).Description()));
    std::string text = PriceText(item, state.gold());
    if (!item.sold && run_->build_path().Matches(item.id)) {
      text = run_->build_path().name() + " · " + text;
    }
    auto* price = MakeLabel(text, 16.0f,
                            item.sold ? kSoldText : kGoldText);
    FitLabelWidth(price, card_size.width - 28.0f);
    price->setPosition(14.0f, 10.0f);
    panel->addChild(price);
    if (!item.sold) {
      panel->setTouchEnabled(true);
      panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
        Queue([this, i] { run_->BuyCard(i); });
      });
    }
    dynamic_layer_->addChild(panel);
  }

  // 两个遗物。
  const cocos2d::Size relic_size(450.0f, 137.0f);
  for (std::size_t i = 0; i < shop.relics.size(); ++i) {
    const ShopItem& item = shop.relics[i];
    const std::unique_ptr<Relic> relic = content.CreateRelic(item.id);
    cocos2d::ui::Layout* panel =
        MakePanel(relic_size, item.sold ? kSoldColor : kRelicColor);
    panel->setPosition(
        cocos2d::Vec2(810.0f, 489.0f - static_cast<float>(i) * 153.0f));

    auto* name =
        MakeLabel(relic->name(), 26.0f, item.sold ? kSoldText : kGoldText);
    name->setPosition(16.0f, 96.0f);
    panel->addChild(name);

    auto* description = MakeLabel(relic->description(), 17.0f,
                                  cocos2d::Color3B::WHITE, 418.0f);
    description->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    description->setPosition(16.0f, 88.0f);
    panel->addChild(description);

    auto* price = MakeLabel(PriceText(item, state.gold()), 16.0f,
                            item.sold ? kSoldText : kGoldText);
    price->setPosition(16.0f, 10.0f);
    panel->addChild(price);

    if (!item.sold) {
      panel->setTouchEnabled(true);
      panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
        Queue([this, i] { run_->BuyRelic(i); });
      });
    }
    dynamic_layer_->addChild(panel);
  }

  // 刚才买了什么。
  auto* message = MakeLabel(
      run_->last_message().empty() ? "点一件东西买下它，买完点右下角离开"
                                   : run_->last_message(),
      20.0f, run_->last_message().empty() ? kHintText : kGoldText, 1220.0f);
  message->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  message->setPosition(30.0f, 316.0f);
  dynamic_layer_->addChild(message);

  // 墨丸：一次性的道具，身上最多带三颗。牌组和遗物看顶上的状态条。
  const cocos2d::Size pill_size(380.0f, 104.0f);
  for (std::size_t i = 0; i < shop.items.size(); ++i) {
    const ShopItem& item = shop.items[i];
    const Card& pill = content.items().Get(item.id);
    cocos2d::ui::Layout* panel =
        MakePanel(pill_size, item.sold ? kSoldColor : kPillPanelColor);
    panel->setPosition(
        cocos2d::Vec2(30.0f + static_cast<float>(i) * 396.0f, 168.0f));

    cocos2d::Node* icon = MakePill(item.id, pill.name(), 54.0f);
    icon->setPosition(16.0f, 25.0f);
    panel->addChild(icon);

    auto* name =
        MakeLabel(pill.name(), 24.0f, item.sold ? kSoldText : kGoldText);
    name->setPosition(86.0f, 62.0f);
    panel->addChild(name);
    auto* description =
        MakeLabel(pill.Description(), 16.0f, cocos2d::Color3B::WHITE, 280.0f);
    description->setPosition(86.0f, 36.0f);
    panel->addChild(description);

    std::string price_text = PriceText(item, state.gold());
    const bool can_buy = !item.sold && !state.ItemsFull();
    if (!item.sold && state.ItemsFull()) {
      price_text = std::to_string(item.price) + " 墨锭 · 墨丸已经带满";
    }
    auto* price =
        MakeLabel(price_text, 15.0f, item.sold ? kSoldText : kGoldText);
    price->setPosition(86.0f, 10.0f);
    panel->addChild(price);

    tips_->Add(cocos2d::Rect(panel->getPosition(), pill_size),
               PillTip(pill.name(), pill.Description(), "在战斗里使用"));
    if (can_buy) {
      panel->setTouchEnabled(true);
      panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
        Queue([this, i] { run_->BuyItem(i); });
      });
    }
    dynamic_layer_->addChild(panel);
  }
  auto* pill_note = MakeLabel(
      "墨丸是一次性的道具：战斗里点一下选中，再点一下用掉，不花能量。\n"
      "身上最多带 " +
          std::to_string(kMaxItems) + " 颗，现在有 " +
          std::to_string(state.item_ids().size()) +
          " 颗。精英和首领一定会掉，普通战斗有时会掉。",
      15.0f, kDimText, 430.0f);
  pill_note->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  pill_note->setPosition(826.0f, 266.0f);
  dynamic_layer_->addChild(pill_note);

  // 删牌：每间墨坊一次。
  std::string removal_text =
      "删一张牌（" + std::to_string(shop.removal_price) + " 墨锭）";
  bool can_remove = !shop.removal_used && state.gold() >= shop.removal_price &&
                    state.deck_ids().size() > 1;
  if (shop.removal_used) {
    removal_text = "这间墨坊已经删过牌了";
  } else if (state.gold() < shop.removal_price) {
    removal_text += " · 墨锭不够";
  }
  auto* removal = MakeButton(
      removal_text, cocos2d::Size(400.0f, 60.0f),
      can_remove ? cocos2d::Color3B(130, 70, 70) : cocos2d::Color3B(50, 50, 56),
      [this, can_remove] {
        if (can_remove) {
          Queue([this] { choosing_removal_ = true; });
        }
      });
  removal->setPosition(cocos2d::Vec2(30.0f, 30.0f));
  dynamic_layer_->addChild(removal);

  auto* removal_note = MakeLabel(
      "把不想要的牌（比如初始牌）拿出牌组，好牌就来得更快", 15.0f, kDimText);
  removal_note->setPosition(450.0f, 50.0f);
  dynamic_layer_->addChild(removal_note);

  auto* leave = MakeButton("离开墨坊", cocos2d::Size(240.0f, 60.0f),
                           cocos2d::Color3B(74, 118, 80),
                           [this] { Queue([this] { run_->LeaveShop(); }); });
  leave->setPosition(cocos2d::Vec2(1010.0f, 30.0f));
  dynamic_layer_->addChild(leave);
}

void ShopScene::DrawRemovalPicker() {
  const RunState& state = run_->state();

  auto* title = MakeLabel("点一张牌，把它从牌组里删掉", 30.0f, kGoldText);
  title->setPosition(30.0f, 640.0f);
  dynamic_layer_->addChild(title);

  auto* note = MakeLabel(
      "花费 " + std::to_string(run_->shop().removal_price) +
          " 墨锭，删掉的牌这一局不会再出现",
      18.0f, kBodyText);
  note->setPosition(30.0f, 608.0f);
  dynamic_layer_->addChild(note);

  DeckPicker* picker = DeckPicker::Create(
      state.deck_ids(), {}, [this](std::size_t deck_index) {
        Queue([this, deck_index] {
          run_->BuyRemoval(deck_index);
          choosing_removal_ = false;
        });
      });
  picker->setPosition(19.0f, 170.0f);
  dynamic_layer_->addChild(picker);

  auto* cancel = MakeButton(
      "不删了", cocos2d::Size(240.0f, 60.0f), cocos2d::Color3B(84, 76, 66),
      [this] { Queue([this] { choosing_removal_ = false; }); });
  cancel->setPosition(cocos2d::Vec2(1010.0f, 30.0f));
  dynamic_layer_->addChild(cancel);
}

}  // namespace deckbuilder
