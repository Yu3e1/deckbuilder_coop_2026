#include "scenes/main_menu_scene.h"

#include <string>
#include <vector>

#include "adventure/difficulty.h"
#include "adventure/run_records.h"
#include "core/content/game_content.h"
#include "scenes/adventure_flow.h"
#include "scenes/adventure_setup_scene.h"
#include "scenes/battle_setup_scene.h"
#include "scenes/internet_menu_scene.h"
#include "scenes/online_menu_scene.h"
#include "scenes/save_store.h"
#include "ui/settings_panel.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

// 设置面板在场景里的标记：用它判断面板是不是开着、关的时候找到它。
constexpr int kSettingsTag = 9001;

}  // namespace

bool MainMenuScene::init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }

  // 从联机冒险里回到主菜单（退出、断线、离开）：把那次联机放下，连接关闭。
  LeaveCoopAdventure();

  addChild(MakeBackdrop());

  // 标题：大号毛笔字，右下角盖一枚朱红的印，下面一道淡墨的横线。
  auto* title = MakeLabel("墨渊", 132.0f, cocos2d::Color3B(238, 229, 206));
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  title->setPosition(kScreenWidth / 2, 548.0f);
  addChild(title);

  cocos2d::Node* seal = MakeSeal("渊", 44.0f, theme::kCinnabar);
  seal->setPosition(kScreenWidth / 2 + 150.0f, 478.0f);
  seal->setRotation(-6.0f);
  addChild(seal);

  auto* rule = cocos2d::DrawNode::create();
  rule->drawSegment(cocos2d::Vec2(kScreenWidth / 2 - 190.0f, 458.0f),
                    cocos2d::Vec2(kScreenWidth / 2 + 130.0f, 458.0f), 0.8f,
                    cocos2d::Color4F(0.93f, 0.9f, 0.8f, 0.35f));
  addChild(rule);

  auto* subtitle = MakeLabel("多人合作 · 卡组构筑冒险 · 6.3", 22.0f,
                             cocos2d::Color3B(172, 164, 150));
  subtitle->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  subtitle->setPosition(kScreenWidth / 2, 428.0f);
  addChild(subtitle);

  const std::string warning = save_store::TakeNotice();
  if (!warning.empty()) {
    auto* status = MakeLabel(warning, 18.0f, cocos2d::Color3B(248, 166, 120));
    status->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    status->setPosition(kScreenWidth / 2, 665.0f);
    addChild(status);
  }

  // 从上到下：（继续冒险、）开始冒险、练习战、在线联机、局域网联机、退出。
  // 存着一局冒险时才有「继续冒险」，这时六个按钮排得紧一点。
  bool from_backup = false;
  const AdventureRunPtr saved_run = save_store::LoadRun(&from_backup);
  const bool has_save = saved_run != nullptr;
  const cocos2d::Size button_size(280.0f, has_save ? 48.0f : 54.0f);
  const float button_x = (kScreenWidth - button_size.width) / 2;
  const float step = has_save ? 58.0f : 66.0f;
  float button_y = has_save ? 356.0f : 350.0f;
  const auto place = [this, button_x, step, &button_y](cocos2d::Node* button) {
    button->setPosition(cocos2d::Vec2(button_x, button_y));
    addChild(button);
    button_y -= step;
  };

  if (has_save) {
    place(MakeButton("继续冒险", button_size, cocos2d::Color3B(160, 112, 36),
                     [saved_run] { ShowSceneForRun(saved_run); }));
    // 按钮右边写一行：存着的是哪一局。
    const RunState& state = saved_run->state();
    auto* saved_note = MakeLabel(
        state.character_name() + " · 第 " +
            std::to_string(saved_run->chapter_index() + 1) + " 章 · 生命 " +
            std::to_string(state.hp()) + "/" + std::to_string(state.max_hp()) +
            " · " + DifficultyName(saved_run->difficulty()),
        16.0f, cocos2d::Color3B(232, 196, 110));
    saved_note->setPosition(button_x + button_size.width + 18.0f, 371.0f);
    FitLabelWidth(saved_note, 438.0f);
    addChild(saved_note);
    if (from_backup) {
      auto* restored = MakeLabel("主档异常，继续冒险将恢复备份", 16.0f,
                                 cocos2d::Color3B(232, 196, 110));
      restored->setPosition(button_x + button_size.width + 18.0f, 344.0f);
      addChild(restored);
    }
  } else if (save_store::HasRunFile()) {
    auto* notice = MakeLabel("进度无法读取，请先保留原文件", 16.0f,
                             cocos2d::Color3B(232, 196, 110));
    notice->setPosition(button_x + button_size.width + 18.0f, 378.0f);
    addChild(notice);
  }
  place(MakeButton("开始冒险", button_size, cocos2d::Color3B(150, 60, 44), [] {
    cocos2d::Director::getInstance()->replaceScene(
        AdventureSetupScene::create());
  }));
  place(
      MakeButton("单人练习战", button_size, cocos2d::Color3B(52, 82, 120), [] {
        cocos2d::Director::getInstance()->replaceScene(
            BattleSetupScene::create());
      }));
  place(MakeButton("在线联机", button_size, cocos2d::Color3B(74, 118, 80), [] {
    cocos2d::Director::getInstance()->replaceScene(
        InternetMenuScene::create());
  }));
  place(
      MakeButton("局域网联机", button_size, cocos2d::Color3B(66, 96, 84), [] {
        cocos2d::Director::getInstance()->replaceScene(
            OnlineMenuScene::create());
      }));
  place(MakeButton("退出", button_size, cocos2d::Color3B(84, 76, 66),
                   [] { cocos2d::Director::getInstance()->end(); }));

  // 左下角：战绩。一局都没打完过就不显示。
  const RunRecords records = save_store::LoadRecords();
  if (records.total_runs() > 0) {
    std::string text = "战绩    冒险 " + std::to_string(records.total_runs()) +
                       " 局，通关 " + std::to_string(records.total_wins()) +
                       " 局";
    for (const CharacterRecord& record : records.characters()) {
      // 角色的名字从内容表里查；战绩文件里有不认识的角色就跳过。
      std::string name;
      for (const std::string& id : GameContent::Instance().character_ids()) {
        if (id == record.character_id) {
          name = GameContent::Instance().CreateCharacter(id)->name();
        }
      }
      if (name.empty()) {
        continue;
      }
      text += "\n" + name + "    " + std::to_string(record.runs) +
              " 局，通关 " + std::to_string(record.wins) + " 局，一局最多赢 " +
              std::to_string(record.most_battles_won) + " 场";
      if (record.best_difficulty >= 0) {
        text += "，通关过「" + DifficultyName(record.best_difficulty) + "」";
      }
    }
    text += "\n难度解锁到「" +
            DifficultyName(records.highest_unlocked_difficulty()) + "」";
    auto* records_label =
        MakeLabel(text, 15.0f, cocos2d::Color3B(172, 164, 150));
    records_label->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
    records_label->setPosition(36.0f, 30.0f);
    addChild(records_label);
  }

  // 右下角的小按钮：打开设置面板，盖在主菜单上面。
  auto* settings_button =
      MakeButton("设置", cocos2d::Size(110.0f, 44.0f),
                 cocos2d::Color3B(84, 76, 66), [this] {
                   if (getChildByTag(kSettingsTag) != nullptr) {
                     return;
                   }
                   SettingsPanel* panel = SettingsPanel::Create(
                       nullptr, [this] { removeChildByTag(kSettingsTag); });
                   addChild(panel, 10, kSettingsTag);
                 });
  settings_button->setPosition(cocos2d::Vec2(kScreenWidth - 140.0f, 30.0f));
  addChild(settings_button);

  return true;
}

}  // namespace deckbuilder
