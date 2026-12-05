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
const cocos2d::Color3B kSelectedColor(160, 112, 36);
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

  const cocos2d::Size character_size(560.0f, 200.0f);
  for (std::size_t i = 0; i < content.character_ids().size(); ++i) {
    // 临时创建一个角色对象，只为读取名字、生命和机制说明。
    const std::unique_ptr<PlayerCharacter> character =
        content.CreateCharacter(content.character_ids()[i]);

    cocos2d::ui::Layout* panel = MakePanel(character_size, kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i) * 600.0f, 360.0f));
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_character_ = i;
      RefreshSelection();
    });

    auto* name = MakeLabel(character->name(), 32.0f);
    name->setPosition(20.0f, 145.0f);
    panel->addChild(name);

    auto* hp = MakeLabel("生命 " + std::to_string(character->max_hp()), 20.0f,
                         cocos2d::Color3B(220, 120, 120));
    hp->setPosition(20.0f, 110.0f);
    panel->addChild(hp);

    // 右边是角色的人物图，说明文字只占左边。
    cocos2d::Sprite* art = MakeUnitArt(character->name(), 192.0f);
    if (art != nullptr) {
      art->setPosition(character_size.width - 86.0f, 4.0f);
      panel->addChild(art);
    }
    auto* mechanic = MakeLabel(character->MechanicDescription(), 20.0f,
                               cocos2d::Color3B::WHITE,
                               art != nullptr ? 380.0f : 520.0f);
    mechanic->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    mechanic->setPosition(20.0f, 95.0f);
    panel->addChild(mechanic);

    addChild(panel);
    character_panels_.push_back(panel);
  }

  // ---- 选对手 ----
  auto* encounter_title =
      MakeLabel("选择对手", 24.0f, cocos2d::Color3B(170, 170, 180));
  encounter_title->setPosition(60.0f, 300.0f);
  addChild(encounter_title);

  // 对手排成两行，每行三个。
  const cocos2d::Size encounter_size(360.0f, 72.0f);
  for (std::size_t i = 0; i < content.encounters().size(); ++i) {
    const Encounter& encounter = content.encounters()[i];
    cocos2d::ui::Layout* panel = MakePanel(encounter_size, kOptionColor);
    panel->setPosition(
        cocos2d::Vec2(60.0f + static_cast<float>(i % 3) * 390.0f,
                      214.0f - static_cast<float>(i / 3) * 80.0f));
    panel->setTouchEnabled(true);
    panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
      selected_encounter_ = i;
      RefreshSelection();
    });

    auto* name = MakeLabel(encounter.name, 24.0f);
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
    constexpr float kIconSide = 46.0f;
    float icon_left = encounter_size.width - 10.0f;
    for (auto id = encounter.enemy_ids.rbegin();
         id != encounter.enemy_ids.rend(); ++id) {
      icon_left -= kIconSide + 4.0f;
      cocos2d::Node* icon = MakeUnitIcon(content.CreateEnemy(*id)->name(),
                                         kIconSide, kEnemyRim);
      icon->setPosition(icon_left, (encounter_size.height - kIconSide) / 2);
      panel->addChild(icon);
    }

    auto* relics = MakeLabel("携带遗物：" + relic_names, 14.0f,
                             cocos2d::Color3B(200, 190, 140));
    relics->setPosition(16.0f, 10.0f);
    FitLabelWidth(relics, icon_left - 24.0f);
    panel->addChild(relics);

    addChild(panel);
    encounter_panels_.push_back(panel);
  }

  // ---- 底部按钮 ----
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

  // 每次开战用不同的种子，洗牌结果才会不一样。
  std::random_device device;
  std::unique_ptr<Battle> battle =
      content.CreateBattle({player}, encounter.enemy_ids, device());

  cocos2d::Director::getInstance()->replaceScene(
      BattleScene::CreateLocal(std::move(battle)));
}

}  // namespace deckbuilder
