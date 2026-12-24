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
const cocos2d::Color3B kSelectedColor(113, 53, 36);
const cocos2d::Color3B kDimText(172, 164, 150);

const cocos2d::Color3B kGoldText(232, 196, 110);

const char kChapterIntro[] =
    "一共三章，每章八层，地图每一局都不一样。路上有战斗、精英、休整、宝箱，"
    "还有「奇遇」和用墨锭买东西的「墨坊」。战后可切换流派，从三张牌里选一张加入"
    "牌组。休整时可以回血，也可以把一张牌精修成加强版。生命不会在战斗之间"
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
      MakeLabel("蚀墨书阁 → 墨渊 → 错简天阁", 24.0f, cocos2d::Color3B(240, 210, 110));
  chapter->setPosition(260.0f, 648.0f);
  addChild(chapter);

  auto* character_title = MakeLabel("选择角色", 24.0f, kDimText);
  character_title->setPosition(60.0f, 588.0f);
  addChild(character_title);

  const cocos2d::Size character_size(kChoiceWidth, 250.0f);
  for (std::size_t i = 0; i < content.character_ids().size(); ++i) {
    // 临时创建一个角色对象，只为读取名字、生命、机制说明和初始牌组。
    const std::unique_ptr<PlayerCharacter> character =
        content.CreateCharacter(content.character_ids()[i]);

    cocos2d::ui::Layout* panel = MakePanel(character_size, kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * kChoiceStep, 322.0f));
    AddPressFeedback(panel);
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_character_ = i;
      RefreshSelection();
    });

    DrawCharacterChoice(panel, *character);

    auto* deck = MakeLabel(
        "初始牌组：" + SummarizeCards(character->StarterDeckIds(), "、", 2),
        15.0f,
        cocos2d::Color3B(232, 213, 163), kChoiceWidth - 32);
    deck->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    deck->setPosition(16.0f, 54.0f);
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

#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
  // 数字面板盖住上方角色区，输入框始终可见。沿用同一套长度和溢出检查。
  auto* pad = MakePanel({620, 260}, kOptionColor);
  pad->setPosition(cocos2d::Vec2(330, 235));
  pad->setTouchEnabled(true);
  pad->setVisible(false);
  addChild(pad, 20);
  seed_box->setTouchEnabled(true);
  seed_box->addClickEventListener([pad](cocos2d::Ref*) {
    pad->setVisible(!pad->isVisible());
  });
  for (int i = 0; i < 10; ++i) {
    const char digit = static_cast<char>('0' + (i + 1) % 10);
    auto* key = MakeButton(std::string(1, digit), {104, 64}, kSelectedColor,
                           [this, digit] { AppendToSeed(digit); });
    key->setPosition(cocos2d::Vec2(22 + i % 5 * 118, 177 - i / 5 * 80));
    pad->addChild(key);
  }
  auto* erase = MakeButton("退格", {220, 58}, {84, 76, 66},
                           [this] { DeleteLastSeedDigit(); });
  erase->setPosition(cocos2d::Vec2(22, 18));
  pad->addChild(erase);
  auto* done = MakeButton("完成", {220, 58}, {74, 118, 80},
                          [pad] { pad->setVisible(false); });
  done->setPosition(cocos2d::Vec2(378, 18));
  pad->addChild(done);
  const char* input_tip = "点输入框填写数字，留空则随机。第二章首领由种子决定，奇数为衔月鲤，偶数为渊影。";
#else
  const char* input_tip = "用键盘输入数字，留空则随机。第二章首领由种子决定，奇数为衔月鲤，偶数为渊影。";
#endif
  auto* seed_tip = MakeLabel(input_tip,
      14.0f, kDimText, 640.0f);
  seed_tip->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  seed_tip->setPosition(300.0f, 60.0f);
  addChild(seed_tip);

  // 键盘输入：主键盘的数字、退格、回车。
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode code,
                                  cocos2d::Event* /*event*/) {
    if (entering_ || overwrite_) return;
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

  save_notice_ = MakeLabel(save_store::HasRunFile() ? "已有冒险进度，开始前将再次确认" : "",
                           15.0f, kGoldText);
  save_notice_->setPosition(920.0f, 134.0f);
  addChild(save_notice_);

  RefreshSelection();
  RefreshSeed();
  RefreshDifficulty();
  scheduleUpdate();
  return true;
}

void AdventureSetupScene::update(float /*delta*/) {
  // 等按钮事件返回后再移除弹窗，避免在自己的回调里销毁按钮。
  if (overwrite_ && !overwrite_->isVisible()) {
    overwrite_->removeFromParent();
    overwrite_ = nullptr;
    if (confirm_new_) EnterMap();
    confirm_new_ = false;
    return;
  }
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
  if (entering_ || overwrite_) return;
  if (save_store::HasRunFile()) {
    ShowOverwriteDialog();
    return;
  }
  EnterMap();
}

void AdventureSetupScene::ShowOverwriteDialog() {
  overwrite_ = MakePanel(cocos2d::Size(1280, 720), cocos2d::Color3B(28, 24, 21));
  overwrite_->setBackGroundColorOpacity(158);
  overwrite_->setTouchEnabled(true);
  addChild(overwrite_, 100);
  auto* box = MakePanel(cocos2d::Size(520, 224), kOptionColor);
  box->setPosition(cocos2d::Vec2(380, 248));
  overwrite_->addChild(box);
  auto* title = MakeTitle("替换现有进度？", 30.0f, kGoldText);
  title->setPosition(36, 178);
  box->addChild(title);
  auto* hint = MakeLabel("新冒险会覆盖原来的进度和备份，战绩保留。", 19.0f);
  hint->setPosition(36, 124);
  box->addChild(hint);
  auto* cancel = MakeButton("保留原进度", {206, 52}, {74, 104, 86}, [this] {
    overwrite_->setVisible(false);
  });
  cancel->setPosition(cocos2d::Vec2(36, 30));
  box->addChild(cancel);
  auto* accept = MakeButton("确认新开", {206, 52}, kSelectedColor, [this] {
    confirm_new_ = true;
    overwrite_->setVisible(false);
  });
  accept->setPosition(cocos2d::Vec2(278, 30));
  box->addChild(accept);
}

void AdventureSetupScene::EnterMap() {
  if (entering_) return;
  entering_ = true;
  const GameContent& content = GameContent::Instance();
  const std::string& character = content.character_ids()[selected_character_];
  std::uint32_t seed = 0;
  const auto run = ParseSeed(seed_text_, &seed)
      ? StartAdventure(character, seed, difficulty_)
      : StartRandomAdventure(character, difficulty_);
  if (save_store::SaveRun(*run) == save_store::SaveResult::kFailed) {
    entering_ = false;
    save_notice_->setString("存档失败，请检查空间和写入权限后重试");
    return;
  }
  ShowSceneForRun(run);
}

}  // namespace deckbuilder
