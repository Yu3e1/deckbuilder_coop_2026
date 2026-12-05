#include "scenes/relic_choice_scene.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "core/content/game_content.h"
#include "scenes/run_top_bar.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kRelicColor(74, 62, 40);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kGoldText(232, 196, 110);

const float kPanelHeight = 300.0f;
const float kMaxPanelWidth = 420.0f;
const float kGap = 60.0f;
const float kSideMargin = 60.0f;

}  // namespace

RelicChoiceScene* RelicChoiceScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) RelicChoiceScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool RelicChoiceScene::InitWithRun(const AdventureRunPtr& run) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  const GameContent& content = GameContent::Instance();
  const RunState& state = run->state();

  addChild(MakeBackdrop());

  const MapNode* node = run->current_node();
  auto* title =
      MakeLabel(node != nullptr ? node->name() : "遗物", 40.0f, kGoldText);
  title->setPosition(60.0f, 626.0f);
  addChild(title);
  addChild(RunTopBar::Create(run), 10);

  auto* hint = MakeLabel("选一个遗物带走，没选的留在这里", 22.0f);
  hint->setPosition(60.0f, 594.0f);
  addChild(hint);

  // 几个遗物排成一行并居中；个数多时把每块缩窄，保证放得下。
  const std::vector<std::string>& choices = run->relic_choices();
  const float count =
      static_cast<float>(std::max<std::size_t>(1, choices.size()));
  const float panel_width =
      std::min(kMaxPanelWidth,
               (kScreenWidth - 2 * kSideMargin - (count - 1) * kGap) / count);
  const float total_width = count * panel_width + (count - 1) * kGap;
  const float left = (kScreenWidth - total_width) / 2;

  for (std::size_t i = 0; i < choices.size(); ++i) {
    const std::unique_ptr<Relic> relic = content.CreateRelic(choices[i]);
    cocos2d::ui::Layout* panel =
        MakePanel(cocos2d::Size(panel_width, kPanelHeight), kRelicColor);
    panel->setPosition(cocos2d::Vec2(
        left + static_cast<float>(i) * (panel_width + kGap), 230.0f));

    auto* name = MakeLabel(relic->name(), 34.0f, kGoldText);
    name->setPosition(24.0f, 236.0f);
    panel->addChild(name);

    auto* description = MakeLabel(relic->description(), 22.0f,
                                  cocos2d::Color3B::WHITE, panel_width - 48.0f);
    description->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    description->setPosition(24.0f, 214.0f);
    panel->addChild(description);

    auto* pick = MakeLabel("点击带走", 16.0f, kGoldText);
    pick->setPosition(24.0f, 18.0f);
    panel->addChild(pick);

    panel->setTouchEnabled(true);
    panel->addClickEventListener([run, i](cocos2d::Ref* /*sender*/) {
      // 连点两下时第二次会被拒绝（已经不在挑遗物的阶段），不会拿到两个。
      if (run->ChooseRelic(i)) {
        ShowSceneForRun(run);
      }
    });
    addChild(panel);
  }

  // 已经有的遗物，方便玩家想搭配。
  auto* owned_title =
      MakeLabel("已有遗物（" + std::to_string(state.relic_ids().size()) + "）",
                18.0f, kGoldText);
  owned_title->setPosition(60.0f, 168.0f);
  addChild(owned_title);

  std::string owned_text;
  for (const std::string& relic_id : state.relic_ids()) {
    const std::unique_ptr<Relic> relic = content.CreateRelic(relic_id);
    // 遗物多了以后一行一个写不下，所以接着往后写，自动换行。
    if (!owned_text.empty()) {
      owned_text += "    ";
    }
    owned_text += "【" + relic->name() + "】" + relic->description();
  }
  auto* owned = MakeLabel(owned_text.empty() ? "还没有遗物" : owned_text, 15.0f,
                          kDimText, kScreenWidth - 2 * kSideMargin);
  owned->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  owned->setPosition(60.0f, 158.0f);
  addChild(owned);

  auto* status = MakeLabel("生命 " + std::to_string(state.hp()) + " / " +
                               std::to_string(state.max_hp()) + "    牌组 " +
                               std::to_string(state.deck_ids().size()) +
                               " 张    墨锭 " + std::to_string(state.gold()),
                           18.0f, kDimText);
  status->setPosition(60.0f, 30.0f);
  addChild(status);

  return true;
}

}  // namespace deckbuilder
