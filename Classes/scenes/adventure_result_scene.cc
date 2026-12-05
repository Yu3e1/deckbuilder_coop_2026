#include "scenes/adventure_result_scene.h"

#include <cstdint>
#include <new>
#include <string>

#include "adventure/difficulty.h"
#include "adventure/run_records.h"
#include "scenes/adventure_setup_scene.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/save_store.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kPanelColor(47, 43, 39);
const cocos2d::Color3B kDimText(172, 164, 150);
const cocos2d::Color3B kGoldText(232, 196, 110);
const cocos2d::Color3B kErrorText(255, 110, 110);

// 走过的节点名字，用箭头连起来。
std::string RouteText(const AdventureRun& run) {
  std::string text;
  for (const std::string& node_id : run.path()) {
    if (!text.empty()) {
      text += " → ";
    }
    text += run.map().Get(node_id).name();
  }
  return text;
}

}  // namespace

AdventureResultScene* AdventureResultScene::Create(const AdventureRunPtr& run,
                                                   int unlocked_difficulty) {
  auto* scene = new (std::nothrow) AdventureResultScene();
  if (scene != nullptr && scene->InitWithRun(run, unlocked_difficulty)) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool AdventureResultScene::InitWithRun(const AdventureRunPtr& run,
                                       int unlocked_difficulty) {
  if (!cocos2d::Scene::init() || run == nullptr) {
    return false;
  }
  run_ = run;
  if (const OnlineContext* coop = CoopContextFor(run)) {
    coop_ = *coop;
  }
  const bool is_coop = coop_.session != nullptr;
  const RunState& state = run->state();
  const bool victory = run->phase() == RunPhase::kVictory;

  addChild(MakeBackdrop());

  auto* title = MakeLabel(victory ? "封印完成" : "冒险失败", 72.0f,
                          victory ? kGoldText : kErrorText);
  title->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  title->setPosition(kScreenWidth / 2, 610.0f);
  addChild(title);

  // 标题左边是这一局用的角色；输了的话压暗一些。
  cocos2d::Sprite* art = MakeUnitArt(state.character_name(), 196.0f);
  if (art != nullptr) {
    art->setPosition(232.0f, 502.0f);
    if (!victory) {
      art->setColor(cocos2d::Color3B(130, 124, 118));
    }
    addChild(art);
  }

  auto* subtitle =
      MakeLabel(victory ? "渊影散去，墨渊重归平静。两章全部通关"
                        : run->last_message(),
                24.0f);
  subtitle->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  subtitle->setPosition(kScreenWidth / 2, 544.0f);
  addChild(subtitle);

  if (unlocked_difficulty >= 0) {
    auto* unlocked = MakeLabel("通关「" + DifficultyName(run->difficulty()) +
                                   "」，解锁了更难的「" +
                                   DifficultyName(unlocked_difficulty) + "」",
                               20.0f, kGoldText);
    unlocked->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    unlocked->setPosition(kScreenWidth / 2, 514.0f);
    addChild(unlocked);
  }

  // 这一局的记录。每一项是「标题 + 内容」，内容可能换行，所以从上往下排，
  // 每排完一项按它的实际高度往下移。
  cocos2d::ui::Layout* panel =
      MakePanel(cocos2d::Size(1000.0f, 378.0f), kPanelColor);
  panel->setPosition(cocos2d::Vec2(140.0f, 120.0f));
  addChild(panel);

  float top = 362.0f;
  const auto add_row = [panel, &top](const std::string& label,
                                     const std::string& value) {
    auto* label_node = MakeLabel(label, 20.0f, kDimText);
    label_node->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    label_node->setPosition(24.0f, top);
    panel->addChild(label_node);

    auto* value_node = MakeLabel(value, 17.0f, cocos2d::Color3B::WHITE, 820.0f);
    value_node->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
    value_node->setPosition(150.0f, top);
    panel->addChild(value_node);

    top -= value_node->getContentSize().height + 9.0f;
  };

  add_row("角色", state.character_name() + "    剩余生命 " +
                      std::to_string(state.hp()) + " / " +
                      std::to_string(state.max_hp()) + "    难度「" +
                      DifficultyName(run->difficulty()) + "」");
  if (is_coop) {
    // 一起走到最后的人。
    std::string team;
    for (const PartyMember& member : coop_.session->party().members) {
      team += (team.empty() ? "" : "    ") + member.name + " " +
              (member.present ? "生命 " + std::to_string(member.hp) + "/" +
                                    std::to_string(member.max_hp)
                              : std::string("已离开"));
    }
    add_row("队伍", team);
  }
  add_row("进度", "第 " + std::to_string(run->chapter_index() + 1) + " 章「" +
                      run->map().name() + "」    赢下 " +
                      std::to_string(run->battles_won()) + " 场战斗    剩余 " +
                      std::to_string(state.gold()) + " 墨锭");
  add_row("路线", RouteText(*run));
  add_row("遗物", SummarizeRelics(state.relic_ids()));
  add_row("牌组", std::to_string(state.deck_ids().size()) + " 张：" +
                      SummarizeCards(state.deck_ids(), "、"));
  if (is_coop) {
    add_row("联机", "联机冒险不存档，也不记进战绩");
    const std::shared_ptr<OnlineSession> session = coop_.session;
    const cocos2d::Size button_size(240.0f, 60.0f);
    // 房主可以带大家回房间；服务器上的房间谁都可以。连着房主的客机等着。
    const bool can_return = session->can_return_to_lobby();
    if (can_return) {
      auto* back = MakeButton("返回房间", button_size,
                              cocos2d::Color3B(74, 118, 80),
                              [session] { session->ReturnToLobby(); });
      back->setPosition(cocos2d::Vec2(kScreenWidth / 2 - 260.0f, 50.0f));
      addChild(back);
    }
    auto* leave =
        MakeButton("离开", button_size, cocos2d::Color3B(84, 76, 66), [this] {
          if (leaving_) {
            return;
          }
          leaving_ = true;
          // 回主菜单时这次联机会被放下，连接随之关闭。
          cocos2d::Director::getInstance()->replaceScene(
              MainMenuScene::create());
        });
    leave->setPosition(cocos2d::Vec2(
        can_return ? kScreenWidth / 2 + 20.0f : kScreenWidth / 2 - 120.0f,
        50.0f));
    addChild(leave);
    coop_note_ = MakeLabel(can_return ? "" : "等房主带大家回房间", 18.0f,
                           kDimText);
    coop_note_->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    coop_note_->setPosition(kScreenWidth / 2, 26.0f);
    addChild(coop_note_);
    scheduleUpdate();
    return true;
  }

  add_row("种子", std::to_string(run->seed()) +
                      "    开局时填这个数，地图、奖励和洗牌都和这一局一样");
  // 这一局已经记进战绩了（见 adventure_flow.cc），这里读出来的是最新的。
  const RunRecords records = save_store::LoadRecords();
  const CharacterRecord mine = records.RecordFor(state.character_id());
  add_row("战绩", state.character_name() + " 一共打了 " +
                      std::to_string(mine.runs) + " 局，通关 " +
                      std::to_string(mine.wins) + " 局" +
                      (mine.best_difficulty >= 0
                           ? "，通关过的最高难度「" +
                                 DifficultyName(mine.best_difficulty) + "」"
                           : std::string()));

  const cocos2d::Size button_size(240.0f, 60.0f);
  auto* again =
      MakeButton("再来一局", button_size, cocos2d::Color3B(74, 118, 80), [] {
        cocos2d::Director::getInstance()->replaceScene(
            AdventureSetupScene::create());
      });
  again->setPosition(cocos2d::Vec2(kScreenWidth / 2 - 390.0f, 50.0f));
  addChild(again);

  // 种子复盘：同一个角色、同一个种子再打一遍。
  const std::string character_id = state.character_id();
  const std::uint32_t seed = run->seed();
  const int difficulty = run->difficulty();
  auto* replay = MakeButton(
      "同种子重来", button_size, cocos2d::Color3B(52, 82, 120),
      [character_id, seed, difficulty] {
        ShowSceneForRun(StartAdventure(character_id, seed, difficulty));
      });
  replay->setPosition(cocos2d::Vec2(kScreenWidth / 2 - 120.0f, 50.0f));
  addChild(replay);

  auto* menu =
      MakeButton("返回主菜单", button_size, cocos2d::Color3B(84, 76, 66), [] {
        cocos2d::Director::getInstance()->replaceScene(MainMenuScene::create());
      });
  menu->setPosition(cocos2d::Vec2(kScreenWidth / 2 + 150.0f, 50.0f));
  addChild(menu);

  return true;
}

void AdventureResultScene::update(float /*delta*/) {
  if (coop_.session == nullptr || leaving_) {
    return;
  }
  OnlineSession& session = *coop_.session;
  session.Update();
  if (session.state() == SessionState::kDisconnected) {
    coop_note_->setString("连接已断开，请点「离开」");
    return;
  }
  if (session.adventure_run() != run_) {
    // 有人带大家回了房间。
    leaving_ = true;
    cocos2d::Director::getInstance()->replaceScene(LobbyScene::Create(coop_));
  }
}

}  // namespace deckbuilder
