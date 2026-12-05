#include "scenes/event_scene.h"

#include <cstddef>
#include <new>
#include <string>
#include <vector>

#include "core/content/game_content.h"
#include "scenes/run_top_bar.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kOptionColor(58, 52, 46);
const cocos2d::Color3B kDisabledColor(40, 38, 36);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kDisabledText(110, 110, 118);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kBodyText(226, 218, 200);

}  // namespace

EventScene* EventScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) EventScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool EventScene::InitWithRun(const AdventureRunPtr& run) {
  const AdventureEvent* event = run != nullptr ? run->current_event() : nullptr;
  if (!cocos2d::Scene::init() || event == nullptr) {
    return false;
  }
  const GameContent& content = GameContent::Instance();
  const RunState& state = run->state();

  addChild(MakeBackdrop());

  const MapNode* node = run->current_node();
  auto* place = MakeLabel(
      "奇遇 · " + (node != nullptr ? node->name() : std::string()), 20.0f,
      kDimText);
  place->setPosition(80.0f, 646.0f);
  addChild(place);
  addChild(RunTopBar::Create(run), 10);

  auto* title = MakeLabel(event->title(), 46.0f, kGoldText);
  title->setPosition(80.0f, 590.0f);
  addChild(title);

  auto* text = MakeLabel(event->text(), 26.0f, cocos2d::Color3B::WHITE, 1120.0f);
  text->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  text->setPosition(80.0f, 568.0f);
  addChild(text);

  // 选项从上往下排。选不了的（墨锭不够）画成灰色，点了没有反应。
  const std::vector<EventOption>& options = event->options();
  const cocos2d::Size option_size(1120.0f, 88.0f);
  for (std::size_t i = 0; i < options.size(); ++i) {
    const bool can_choose = run->CanChooseEventOption(i);
    cocos2d::ui::Layout* panel =
        MakePanel(option_size, can_choose ? kOptionColor : kDisabledColor);
    panel->setPosition(
        cocos2d::Vec2(80.0f, 370.0f - static_cast<float>(i) * 104.0f));

    auto* label =
        MakeLabel(options[i].label(), 26.0f,
                  can_choose ? cocos2d::Color3B::WHITE : kDisabledText);
    label->setPosition(24.0f, 46.0f);
    panel->addChild(label);

    std::string outcome = options[i].Describe(content);
    if (!can_choose) {
      outcome += "（墨锭不够）";
    }
    auto* outcome_label =
        MakeLabel(outcome, 18.0f, can_choose ? kGoldText : kDisabledText);
    outcome_label->setPosition(24.0f, 14.0f);
    panel->addChild(outcome_label);

    if (can_choose) {
      panel->setTouchEnabled(true);
      panel->addClickEventListener([run, i](cocos2d::Ref* /*sender*/) {
        // 连点两下时第二次会被拒绝（已经不在奇遇里），不会结算两次。
        if (run->ChooseEventOption(i)) {
          ShowSceneForRun(run);
        }
      });
    }
    addChild(panel);
  }

  auto* status = MakeLabel(
      "生命 " + std::to_string(state.hp()) + " / " +
          std::to_string(state.max_hp()) + "    墨锭 " +
          std::to_string(state.gold()) + "    牌组 " +
          std::to_string(state.deck_ids().size()) + " 张    遗物 " +
          std::to_string(state.relic_ids().size()) + " 个",
      20.0f, kBodyText);
  status->setPosition(80.0f, 30.0f);
  addChild(status);

  return true;
}

}  // namespace deckbuilder
