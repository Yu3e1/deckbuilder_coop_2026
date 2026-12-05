#include "scenes/rest_scene.h"

#include <new>
#include <string>
#include <vector>

#include "core/content/game_content.h"
#include "scenes/run_top_bar.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kHintText(200, 220, 200);

}  // namespace

RestScene* RestScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) RestScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool RestScene::InitWithRun(const AdventureRunPtr& run) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  run_ = run;
  const GameContent& content = GameContent::Instance();
  const RunState& state = run_->state();
  const MapNode* node = run_->current_node();

  addChild(MakeBackdrop());

  auto* title = MakeLabel(
      "休整 · " + (node != nullptr ? node->name() : std::string()), 34.0f,
      kGoldText);
  title->setPosition(30.0f, 636.0f);
  addChild(title);
  // 生命和墨锭在顶上的状态条里。
  addChild(RunTopBar::Create(run_), 10);

  auto* hint = MakeLabel(
      "二选一：回复生命，或者点一张牌把它精修成带「+」的加强版（灰色的牌不能精修）",
      18.0f, kHintText);
  hint->setPosition(30.0f, 606.0f);
  addChild(hint);

  // 整个牌组，只有还能精修的牌可以点。
  std::vector<bool> selectable(state.deck_ids().size(), false);
  for (const std::size_t index : run_->UpgradableCardIndices()) {
    selectable[index] = true;
  }
  picker_ = DeckPicker::Create(
      state.deck_ids(), selectable,
      [this](std::size_t deck_index) { ShowPreview(deck_index); });
  picker_->setPosition(19.0f, 170.0f);
  addChild(picker_);

  cocos2d::ui::Layout* bottom =
      MakePanel(cocos2d::Size(1240.0f, 140.0f), kPanelColor);
  bottom->setPosition(cocos2d::Vec2(20.0f, 20.0f));
  addChild(bottom);

  auto* heal = MakeButton("回复生命", cocos2d::Size(240.0f, 64.0f),
                          cocos2d::Color3B(74, 118, 80), [this] {
                            if (leaving_ || !run_->RestHeal()) {
                              return;
                            }
                            leaving_ = true;
                            ShowSceneForRun(run_);
                          });
  heal->setPosition(cocos2d::Vec2(40.0f, 64.0f));
  addChild(heal);

  auto* heal_note = MakeLabel(
      node != nullptr ? node->Describe(content) : std::string(), 15.0f,
      kDimText);
  heal_note->setPosition(40.0f, 34.0f);
  addChild(heal_note);

  preview_layer_ = cocos2d::Node::create();
  addChild(preview_layer_);
  ShowPreview(DeckPicker::kNoSelection);
  return true;
}

void RestScene::ShowPreview(std::size_t deck_index) {
  const GameContent& content = GameContent::Instance();
  const std::vector<std::string>& deck = run_->state().deck_ids();
  selected_ = deck_index < deck.size() ? deck_index : DeckPicker::kNoSelection;
  picker_->SetSelected(selected_);
  preview_layer_->removeAllChildren();

  if (selected_ == DeckPicker::kNoSelection) {
    auto* empty = MakeLabel("还没有选牌。点上面的一张牌，这里会显示精修前后的对比。",
                            18.0f, kDimText);
    empty->setPosition(330.0f, 80.0f);
    preview_layer_->addChild(empty);
    return;
  }

  const Card& before = content.cards().Get(deck[selected_]);
  const Card& after = content.cards().Get(before.upgrade_id());
  const auto describe = [](const Card& card) {
    return "【" + card.name() + "】费用 " + std::to_string(card.cost()) + "：" +
           card.Description();
  };
  auto* before_label =
      MakeLabel("现在  " + describe(before), 18.0f, kDimText, 640.0f);
  before_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  before_label->setPosition(330.0f, 148.0f);
  preview_layer_->addChild(before_label);

  auto* after_label =
      MakeLabel("精修后  " + describe(after), 18.0f, kGoldText, 640.0f);
  after_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  after_label->setPosition(330.0f, 92.0f);
  preview_layer_->addChild(after_label);

  auto* confirm = MakeButton("精修这张牌", cocos2d::Size(240.0f, 64.0f),
                             cocos2d::Color3B(150, 60, 44), [this] {
                               if (leaving_ || !run_->RestUpgrade(selected_)) {
                                 return;
                               }
                               leaving_ = true;
                               ShowSceneForRun(run_);
                             });
  confirm->setPosition(cocos2d::Vec2(1000.0f, 58.0f));
  preview_layer_->addChild(confirm);
}

}  // namespace deckbuilder
