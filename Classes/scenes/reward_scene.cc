#include "scenes/reward_scene.h"

#include <algorithm>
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
  run_ = run;
  addChild(MakeBackdrop());
  addChild(RunTopBar::Create(run), 10);
  choices_ = cocos2d::Node::create();
  addChild(choices_);
  tips_ = HoverTips::Create();
  addChild(tips_, 5);

  auto* title = MakeTitle("战斗胜利", 42.0f, kGoldText);
  title->setPosition(64.0f, 598.0f);
  addChild(title);
  auto* status = MakeLabel("选一张加入牌组  ·  当前 " +
      std::to_string(run->state().deck_ids().size()) + " 张", 20.0f);
  status->setPosition(68.0f, 561.0f);
  addChild(status);

  if (!run->last_message().empty()) {
    auto* extra = MakeLabel(run->last_message(), 17.0f, kGoldText, 830.0f);
    extra->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_LEFT);
    extra->setPosition(68.0f, 68.0f);
    if (extra->getContentSize().height > 108.0f) {
      extra->setScale(108.0f / extra->getContentSize().height);
    }
    addChild(extra);
  }

  auto* skip = MakeButton("不拿牌，继续前进", cocos2d::Size(268.0f, 56.0f),
                          cocos2d::Color3B(84, 76, 66), [this] {
    if (pending_path_ < 0 && run_->SkipReward()) ShowSceneForRun(run_);
  });
  skip->setPosition(cocos2d::Vec2(944.0f, 40.0f));
  addChild(skip);
  Refresh();
  scheduleUpdate();
  return true;
}

void RewardScene::update(float /*delta*/) {
  // 等本次点击处理完再重画，不在按钮回调里销毁它自身。
  if (pending_path_ < 0) return;
  const auto index = static_cast<std::size_t>(pending_path_);
  pending_path_ = -1;
  if (run_->SelectBuildPath(index)) Refresh();
}

void RewardScene::Refresh() {
  choices_->removeAllChildren();
  tips_->Clear();
  const auto& paths = run_->build_paths();
  const auto& selected = run_->build_path();
  const auto& deck = run_->state().deck_ids();
  const auto& cards = GameContent::Instance().cards();

  const cocos2d::Color3B jade(58, 102, 91);
  const cocos2d::Color3B pale(173, 219, 197);
  const cocos2d::Color3B muted(200, 193, 175);
  const cocos2d::Size tab_size(174.0f, 48.0f);
  for (std::size_t i = 0; i < paths.size(); ++i) {
    const auto& path = paths[i];
    const bool active = i == run_->build_index();
    auto* tab = MakeButton(path.name(), tab_size,
        active ? jade : cocos2d::Color3B(65, 58, 50), [this, i] {
          if (i != run_->build_index()) pending_path_ = static_cast<int>(i);
        });
    tab->setPosition(cocos2d::Vec2(666.0f + 187.0f * static_cast<float>(i), 594.0f));
    choices_->addChild(tab);
    std::string note = path.hint();
    if (i != 0) {
      note += "\n\n关联牌  ·  " + SummarizeCards(path.card_ids(), "、", 4);
      note += "\n\n三张都不匹配时，第三张换成同稀有度的流派牌。"
              "切回自由选牌可还原。";
    }
    tips_->Add(cocos2d::Rect(tab->getPosition(), tab_size), note);
  }

  std::string line = selected.hint();
  if (run_->build_index() != 0) {
    line = "已收集 " + std::to_string(selected.Count(deck)) + " 张  ·  " + line;
  }
  auto* hint = MakeLabel(line, 18.0f, pale);
  hint->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_RIGHT);
  hint->setPosition(1214.0f, 559.0f);
  FitLabelWidth(hint, 748.0f);
  choices_->addChild(hint);

  auto* rule = cocos2d::DrawNode::create();
  rule->drawLine({68.0f, 537.0f}, {1212.0f, 537.0f},
                 cocos2d::Color4F(0.84f, 0.70f, 0.38f, 0.5f));
  choices_->addChild(rule);

  const auto& ids = run_->reward_choices();
  const cocos2d::Size card_size(300.0f, 360.0f);
  for (std::size_t i = 0; i < ids.size(); ++i) {
    const auto& card = cards.Get(ids[i]);
    const bool match = selected.Matches(ids[i]);
    const bool replaced = run_->replaced_reward() && i + 1 == ids.size();
    const float x = 110.0f + static_cast<float>(i) * 380.0f;
    auto* panel = MakeCardPanel(card, card_size);
    panel->setPosition(cocos2d::Vec2(x, 157.0f));
    tips_->Add(cocos2d::Rect(panel->getPosition(), card_size),
               KeywordNotes(card.Description()));

    std::string tag = "点击选取";
    if (match) {
      tag = selected.name() + (replaced ? "  ·  同稀有度替换" : "  ·  契合");
    } else if (run_->build_index() == 0) {
      for (const auto& path : paths) {
        if (path.Matches(ids[i])) tag = path.name();
      }
    }
    auto* footer = MakeLabel(tag, 17.0f, match ? kGoldText : muted);
    footer->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    footer->setPosition(card_size.width / 2, 25.0f);
    panel->addChild(footer);
    if (match) {
      auto* rim = MakeRoundedBox({card_size.width + 10, card_size.height + 10},
                                 19.0f, {0, 0, 0, 0}, 1.5f,
                                 {0.95f, 0.80f, 0.46f, 0.9f});
      rim->setPosition(x - 5.0f, 152.0f);
      choices_->addChild(rim);
    }

    const std::string count = "已有 " + std::to_string(
        std::count(deck.begin(), deck.end(), ids[i]) +
        std::count(deck.begin(), deck.end(), card.upgrade_id())) + " 张";
    auto* copies = MakeLabel(count, 16.0f, match ? pale : muted);
    copies->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    copies->setPosition(x + card_size.width / 2, 133.0f);
    choices_->addChild(copies);

    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref*) {
      if (pending_path_ < 0 && run_->ChooseReward(i)) ShowSceneForRun(run_);
    });
    choices_->addChild(panel);
  }
}

}  // namespace deckbuilder
