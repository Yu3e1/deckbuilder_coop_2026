#include "scenes/reward_scene.h"

#include <cstddef>
#include <new>
#include <string>
#include <vector>

#include "core/content/game_content.h"
#include "scenes/run_top_bar.h"
#include "ui/card_view.h"
#include "ui/glossary.h"
#include "ui/hover_tips.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kGoldText(232, 196, 110);

}  // namespace

RewardScene* RewardScene::Create(const AdventureRunPtr& run) {
  auto* scene = new (std::nothrow) RewardScene();
  if (scene != nullptr && scene->InitWithRun(run)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool RewardScene::InitWithRun(const AdventureRunPtr& run) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  const RunState& state = run->state();

  addChild(MakeBackdrop());

  auto* title = MakeLabel("战斗胜利", 40.0f, kGoldText);
  title->setPosition(60.0f, 626.0f);
  addChild(title);
  addChild(RunTopBar::Create(run), 10);

  auto* status = MakeLabel("选一张牌加入牌组    当前牌组 " +
                               std::to_string(state.deck_ids().size()) + " 张",
                           22.0f);
  status->setPosition(60.0f, 586.0f);
  addChild(status);

  // 这场战斗的其它收获（墨锭、精英战的遗物）。
  if (!run->last_message().empty()) {
    auto* extra = MakeLabel(run->last_message(), 20.0f, kGoldText, 1160.0f);
    extra->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    extra->setPosition(60.0f, 576.0f);
    addChild(extra);
  }

  // 鼠标移到牌上，解释牌面里出现的词（纸裂、晕墨、消耗……）。
  HoverTips* tips = HoverTips::Create();
  addChild(tips, 5);

  const CardLibrary& cards = GameContent::Instance().cards();
  const std::vector<std::string>& choices = run->reward_choices();
  const cocos2d::Size card_size(300.0f, 340.0f);
  for (std::size_t i = 0; i < choices.size(); ++i) {
    const Card& card = cards.Get(choices[i]);
    cocos2d::ui::Layout* panel = MakeCardPanel(card, card_size);
    panel->setPosition(
        cocos2d::Vec2(110.0f + static_cast<float>(i) * 380.0f, 170.0f));
    tips->Add(cocos2d::Rect(panel->getPosition(), card_size),
              KeywordNotes(card.Description()));

    auto* pick = MakeLabel("点击选这张", 16.0f, kGoldText);
    pick->setPosition(18.0f, 14.0f);
    panel->addChild(pick);

    panel->setTouchEnabled(true);
    panel->addClickEventListener([run, i](cocos2d::Ref* /*sender*/) {
      // 连点两下时第二次会被拒绝（已经不在选牌阶段），不会多拿一张。
      if (run->ChooseReward(i)) {
        ShowSceneForRun(run);
      }
    });
    addChild(panel);
  }

  auto* skip = MakeButton("不拿牌，继续前进", cocos2d::Size(280.0f, 56.0f),
                          cocos2d::Color3B(84, 76, 66), [run] {
                            if (run->SkipReward()) {
                              ShowSceneForRun(run);
                            }
                          });
  skip->setPosition(cocos2d::Vec2((kScreenWidth - 280.0f) / 2, 60.0f));
  addChild(skip);

  return true;
}

}  // namespace deckbuilder
