#include "scenes/adventure_setup_scene.h"

#include <cstdint>
#include <memory>
#include <string>

#include "adventure/chapters.h"
#include "adventure/difficulty.h"
#include "adventure/run_seed.h"
#include "core/content/game_content.h"
#include "scenes/adventure_flow.h"
#include "scenes/main_menu_scene.h"
#include "scenes/save_store.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kOptionColor(58, 52, 46);
const cocos2d::Color3B kSelectedColor(160, 112, 36);
const cocos2d::Color3B kDimText(172, 164, 150);

const cocos2d::Color3B kGoldText(232, 196, 110);

const char kChapterIntro[] =
    "一共两章，每章八层，地图每一局都不一样。路上有战斗、精英、休整、宝箱，"
    "还有「奇遇」和用墨锭买东西的「墨坊」。每场战斗后从三张牌里选一张加入"
    "牌组；休整时可以回血，也可以把一张牌精修成加强版。生命不会在战斗之间"
    "回满。回到地图时自动存档，关掉游戏下次可以接着走。";

}  // namespace

bool AdventureSetupScene::init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  const GameContent& content = GameContent::Instance();

  addChild(MakeBackdrop());

  auto* title = MakeLabel("开始冒险", 40.0f);
  title->setPosition(60.0f, 640.0f);
  addChild(title);

  auto* chapter =
      MakeLabel("蚀墨书阁 → 墨渊", 24.0f, cocos2d::Color3B(240, 210, 110));
  chapter->setPosition(260.0f, 648.0f);
  addChild(chapter);

  auto* character_title = MakeLabel("选择角色", 24.0f, kDimText);
  character_title->setPosition(60.0f, 588.0f);
  addChild(character_title);

  const cocos2d::Size character_size(560.0f, 250.0f);
  for (std::size_t i = 0; i < content.character_ids().size(); ++i) {
    // 临时创建一个角色对象，只为读取名字、生命、机制说明和初始牌组。
    const std::unique_ptr<PlayerCharacter> character =
        content.CreateCharacter(content.character_ids()[i]);

    cocos2d::ui::Layout* panel = MakePanel(character_size, kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * 600.0f, 322.0f));
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_character_ = i;
      RefreshSelection();
    });

    auto* name = MakeLabel(character->name(), 32.0f);
    name->setPosition(20.0f, 195.0f);
    panel->addChild(name);

    auto* hp = MakeLabel("生命 " + std::to_string(character->max_hp()), 20.0f,
                         cocos2d::Color3B(220, 120, 120));
    hp->setPosition(20.0f, 160.0f);
    panel->addChild(hp);

    // 右边是角色的人物图，文字只占左边。
    cocos2d::Sprite* art = MakeUnitArt(character->name(), 240.0f);
    if (art != nullptr) {
      art->setPosition(character_size.width - 104.0f, 6.0f);
      panel->addChild(art);
    }
    const float text_width = art != nullptr ? 344.0f : 520.0f;

    auto* mechanic = MakeLabel(character->MechanicDescription(), 20.0f,
                               cocos2d::Color3B::WHITE, text_width);
    mechanic->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    mechanic->setPosition(20.0f, 148.0f);
    panel->addChild(mechanic);

    auto* deck = MakeLabel(
        "初始牌组：" + SummarizeCards(character->StarterDeckIds(), "、"), 17.0f,
        cocos2d::Color3B(200, 190, 140), text_width);
    deck->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    deck->setPosition(20.0f, 76.0f);
    panel->addChild(deck);

    addChild(panel);
    character_panels_.push_back(panel);
  }

  auto* intro = MakeLabel(kChapterIntro, 17.0f, kDimText, 1160.0f);
  intro->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  intro->setPosition(60.0f, 306.0f);
  addChild(intro);

  // ---- 难度 ----
  unlocked_difficulty_ =
      save_store::LoadRecords().highest_unlocked_difficulty();
  auto* difficulty_title = MakeLabel("难度", 22.0f, kDimText);
  difficulty_title->setPosition(60.0f, 180.0f);
  addChild(difficulty_title);
  difficulty_row_ = cocos2d::Node::create();
  addChild(difficulty_row_);

  // ---- 种子（可以不填）----
  auto* seed_title = MakeLabel("种子", 22.0f, kDimText);
  seed_title->setPosition(300.0f, 78.0f);
  addChild(seed_title);

  cocos2d::ui::Layout* seed_box =
      MakePanel(cocos2d::Size(200.0f, 50.0f), cocos2d::Color3B(20, 20, 24));
  seed_box->setPosition(cocos2d::Vec2(360.0f, 67.0f));
  addChild(seed_box);
  seed_label_ = MakeLabel("", 24.0f);
  seed_label_->setPosition(12.0f, 9.0f);
  seed_box->addChild(seed_label_);

  auto* clear_seed = MakeButton("清空", cocos2d::Size(80.0f, 50.0f),
                                cocos2d::Color3B(70, 74, 88), [this] {
                                  seed_text_.clear();
                                  RefreshSeed();
                                });
  clear_seed->setPosition(cocos2d::Vec2(572.0f, 67.0f));
  addChild(clear_seed);

  auto* seed_tip = MakeLabel(
      "用键盘输入数字，不填就随机。种子相同时，地图、奖励和洗牌都一样，"
      "可以把一局重新打一遍。",
      14.0f, kDimText, 640.0f);
  seed_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  seed_tip->setPosition(300.0f, 60.0f);
  addChild(seed_tip);

  // 键盘输入：主键盘的数字、退格、回车。
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                  cocos2d::Event* /*event*/) {
    using KeyCode = cocos2d::EventKeyboard::KeyCode;
    if (code >= KeyCode::KEY_0 && code <= KeyCode::KEY_9) {
      const int digit =
          static_cast<int>(code) - static_cast<int>(KeyCode::KEY_0);
      AppendToSeed(static_cast<char>('0' + digit));
    } else if (code == KeyCode::KEY_BACKSPACE) {
      DeleteLastSeedDigit();
    } else if (code == KeyCode::KEY_ENTER || code == KeyCode::KEY_KP_ENTER) {
      StartRun();
    }
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);

  auto* start =
      MakeButton("进入书阁", cocos2d::Size(280.0f, 64.0f),
                 cocos2d::Color3B(74, 118, 80), [this] { StartRun(); });
  start->setPosition(cocos2d::Vec2(940.0f, 60.0f));
  addChild(start);

  auto* back = MakeButton(
      "返回", cocos2d::Size(180.0f, 64.0f), cocos2d::Color3B(84, 76, 66), [] {
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  back->setPosition(cocos2d::Vec2(60.0f, 60.0f));
  addChild(back);

  // 已经存着一局时提醒一句：新开的一局会把它盖掉。
  if (save_store::HasRun()) {
    auto* warning =
        MakeLabel("已经存着一局冒险：开始新的一局会把它盖掉", 15.0f, kGoldText);
    warning->setPosition(900.0f, 134.0f);
    addChild(warning);
  }

  RefreshSelection();
  RefreshSeed();
  RefreshDifficulty();
  scheduleUpdate();
  return true;
}

void AdventureSetupScene::update(float /*delta*/) {
  if (pending_difficulty_step_ == 0) {
    return;
  }
  const int wanted = difficulty_ + pending_difficulty_step_;
  pending_difficulty_step_ = 0;
  if (wanted < 0 || wanted > unlocked_difficulty_) {
    return;
  }
  difficulty_ = wanted;
  RefreshDifficulty();
}

void AdventureSetupScene::RefreshDifficulty() {
  difficulty_row_->removeAllChildren();
  const cocos2d::Size step_size(44.0f, 44.0f);
  const cocos2d::Color3B live(70, 74, 88);
  const cocos2d::Color3B dead(46, 44, 42);

  auto* lower = MakeButton("−", step_size, difficulty_ > 0 ? live : dead,
                           [this] { pending_difficulty_step_ = -1; });
  lower->setPosition(cocos2d::Vec2(124.0f, 170.0f));
  difficulty_row_->addChild(lower);

  auto* name = MakeLabel(DifficultyName(difficulty_), 24.0f, kGoldText);
  name->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  name->setPosition(222.0f, 192.0f);
  difficulty_row_->addChild(name);

  auto* higher = MakeButton("+", step_size,
                            difficulty_ < unlocked_difficulty_ ? live : dead,
                            [this] { pending_difficulty_step_ = 1; });
  higher->setPosition(cocos2d::Vec2(276.0f, 170.0f));
  difficulty_row_->addChild(higher);

  // 右边：这一级生效的规则，最后一句说怎么解锁下一级。
  std::string rules;
  for (const std::string& rule : DifficultyRuleTexts(difficulty_)) {
    rules += (rules.empty() ? "" : "；") + rule;
  }
  if (rules.empty()) {
    rules = "没有额外的规则";
  }
  if (unlocked_difficulty_ < kMaxDifficulty) {
    rules += "\n通关「" + DifficultyName(unlocked_difficulty_) + "」后解锁「" +
             DifficultyName(unlocked_difficulty_ + 1) + "」（" +
             DifficultyRuleText(unlocked_difficulty_ + 1) + "）";
  } else {
    rules += "\n六级难度已经全部解锁";
  }
  auto* rules_label = MakeLabel(rules, 16.0f, cocos2d::Color3B::WHITE, 860.0f);
  rules_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  rules_label->setPosition(340.0f, 214.0f);
  difficulty_row_->addChild(rules_label);
}

void AdventureSetupScene::RefreshSelection() {
  for (std::size_t i = 0; i < character_panels_.size(); ++i) {
    character_panels_[i]->setBackGroundColor(
        i == selected_character_ ? kSelectedColor : kOptionColor);
  }
}

void AdventureSetupScene::AppendToSeed(char digit) {
  if (seed_text_.size() >= kMaxSeedDigits) {
    return;
  }
  seed_text_ += digit;
  RefreshSeed();
}

void AdventureSetupScene::DeleteLastSeedDigit() {
  if (!seed_text_.empty()) {
    seed_text_.pop_back();
    RefreshSeed();
  }
}

void AdventureSetupScene::RefreshSeed() {
  // 末尾的下划线当作光标；没填时提示会随机。
  seed_label_->setString(seed_text_.empty() ? "随机_" : seed_text_ + "_");
}

void AdventureSetupScene::StartRun() {
  const GameContent& content = GameContent::Instance();
  const std::string& character_id =
      content.character_ids()[selected_character_];
  // 没填，或者填的全是 0：随机挑一个种子。
  std::uint32_t seed = 0;
  if (ParseSeed(seed_text_, &seed)) {
    ShowSceneForRun(StartAdventure(character_id, seed, difficulty_));
  } else {
    ShowSceneForRun(StartRandomAdventure(character_id, difficulty_));
  }
}

}  // namespace deckbuilder
