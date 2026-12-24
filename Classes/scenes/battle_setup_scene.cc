#include "scenes/battle_setup_scene.h"

#include <memory>
#include <random>
#include <string>

#include "core/content/game_content.h"
#include "scenes/battle_scene.h"
#include "scenes/main_menu_scene.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kOptionColor(58, 52, 46);
const cocos2d::Color3B kSelectedColor(113, 53, 36);
// 敌人小头像外面那圈边的颜色。
const cocos2d::Color3B kEnemyRim(70, 128, 150);

}  // namespace

bool BattleSetupScene::init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  const GameContent& content = GameContent::Instance();

  addChild(MakeBackdrop());

  auto* title = MakeLabel("单人练习战", 40.0f);
  title->setPosition(60.0f, 640.0f);
  addChild(title);

  // ---- 选角色 ----
  auto* character_title =
      MakeLabel("选择角色", 24.0f, cocos2d::Color3B(170, 170, 180));
  character_title->setPosition(60.0f, 580.0f);
  addChild(character_title);

  const cocos2d::Size character_size(kChoiceWidth, 200.0f);
  for (std::size_t i = 0; i < content.character_ids().size(); ++i) {
    // 临时创建一个角色对象，只为读取名字、生命和机制说明。
    const std::unique_ptr<PlayerCharacter> character =
        content.CreateCharacter(content.character_ids()[i]);

    cocos2d::ui::Layout* panel = MakePanel(character_size, kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * kChoiceStep, 360.0f));
    AddPressFeedback(panel);
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_character_ = i;
      RefreshSelection();
    });

    DrawCharacterChoice(panel, *character);

    addChild(panel);
    character_panels_.push_back(panel);
  }

  // ---- 选对手 ----
  auto* encounter_title =
      MakeLabel("选择对手", 24.0f, cocos2d::Color3B(170, 170, 180));
  encounter_title->setPosition(60.0f, 300.0f);
  addChild(encounter_title);

  // 八场练习战分两行，和上面的角色栏对齐。
  const cocos2d::Size encounter_size(kChoiceWidth, 72.0f);
  for (std::size_t i = 0; i < content.encounters().size(); ++i) {
    const Encounter& encounter = content.encounters()[i];
    cocos2d::ui::Layout* panel = MakePanel(encounter_size, kOptionColor);
    panel->setPosition(cocos2d::Vec2(
        60.0f + static_cast<float>(i % 4) * kChoiceStep,
        214.0f - static_cast<float>(i / 4) * 80.0f));
    AddPressFeedback(panel);
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_encounter_ = i;
      RefreshSelection();
    });

    auto* name = MakeLabel(encounter.name, 21.0f);
    name->setPosition(16.0f, 36.0f);
    panel->addChild(name);

    std::string relic_names;
    for (const std::string& relic_id : encounter.relic_ids) {
      if (!relic_names.empty()) {
        relic_names += "、";
      }
      relic_names += content.CreateRelic(relic_id)->name();
    }
    // 右边从右往左排这一场每个敌人的小头像。
    constexpr float kIconSide = 36.0f;
    float icon_left = encounter_size.width - 10.0f;
    for (auto id = encounter.enemy_ids.rbegin();
         id != encounter.enemy_ids.rend(); ++id) {
      icon_left -= kIconSide + 4.0f;
      cocos2d::Node* icon = MakeUnitIcon(content.CreateEnemy(*id)->name(),
                                         kIconSide, kEnemyRim);
      icon->setPosition(icon_left, 30.0f);
      panel->addChild(icon);
    }

    FitLabelWidth(name, icon_left - 20.0f);
    auto* relics = MakeLabel(relic_names, 14.0f,
                             cocos2d::Color3B(232, 213, 163));
    relics->setPosition(16.0f, 10.0f);
    FitLabelWidth(relics, encounter_size.width - 28.0f);
    panel->addChild(relics);
    encounter_relics_.push_back(relics);

    addChild(panel);
    encounter_panels_.push_back(panel);
  }

  // ---- 底部按钮 ----
  auto* trial = MakeButton(
      "专属试牌", cocos2d::Size(180.0f, 64.0f),
      cocos2d::Color3B(53, 95, 95), [this] {
        signature_trial_ = !signature_trial_;
        RefreshSelection();
      });
  trial->setPosition(cocos2d::Vec2(276.0f, 50.0f));
  addChild(trial);
  trial_status_ = MakeLabel("", 19.0f);
  trial_status_->setPosition(480.0f, 68.0f);
  addChild(trial_status_);

  auto* start =
      MakeButton("开始战斗", cocos2d::Size(280.0f, 64.0f),
                 cocos2d::Color3B(74, 118, 80), [this] { StartBattle(); });
  start->setPosition(cocos2d::Vec2(940.0f, 50.0f));
  addChild(start);

  auto* back = MakeButton(
      "返回", cocos2d::Size(180.0f, 64.0f), cocos2d::Color3B(84, 76, 66), [] {
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  back->setPosition(cocos2d::Vec2(60.0f, 50.0f));
  addChild(back);

  RefreshSelection();
  return true;
}

void BattleSetupScene::RefreshSelection() {
  trial_status_->setString(signature_trial_
      ? "已开启 · 六张专属牌、三件专属遗物和旧书签"
      : "已关闭 · 使用初始牌组和对手栏所列遗物");
  FitLabelWidth(trial_status_, 438.0f);
  for (auto* relics : encounter_relics_) relics->setVisible(!signature_trial_);
  for (std::size_t i = 0; i < character_panels_.size(); ++i) {
    character_panels_[i]->setBackGroundColor(
        i == selected_character_ ? kSelectedColor : kOptionColor);
  }
  for (std::size_t i = 0; i < encounter_panels_.size(); ++i) {
    encounter_panels_[i]->setBackGroundColor(
        i == selected_encounter_ ? kSelectedColor : kOptionColor);
  }
}

void BattleSetupScene::StartBattle() {
  const GameContent& content = GameContent::Instance();
  const Encounter& encounter = content.encounters()[selected_encounter_];

  PlayerSetup player;
  player.character_id = content.character_ids()[selected_character_];
  player.relic_ids = encounter.relic_ids;
  player.item_ids = content.PracticeItemIds();
  if (signature_trial_) player = content.SignatureTrial(player.character_id);

  // 每次开战用不同的种子，洗牌结果才会不一样。
  std::random_device device;
  std::unique_ptr<Battle> battle =
      content.CreateBattle({player}, encounter.enemy_ids, device());

  cocos2d::Director::getInstance()->replaceScene(
      BattleScene::CreateLocal(std::move(battle)));
}

}  // namespace deckbuilder
