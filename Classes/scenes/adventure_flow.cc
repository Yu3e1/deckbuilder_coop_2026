#include "scenes/adventure_flow.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>

#include "adventure/chapters.h"
#include "adventure/run_records.h"
#include "adventure/run_seed.h"
#include "cocos2d.h"
#include "core/content/game_content.h"
#include "scenes/adventure_map_scene.h"
#include "scenes/adventure_result_scene.h"
#include "scenes/battle_scene.h"
#include "scenes/event_scene.h"
#include "scenes/lobby_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/relic_choice_scene.h"
#include "scenes/rest_scene.h"
#include "scenes/reward_scene.h"
#include "scenes/save_store.h"
#include "scenes/shop_scene.h"

namespace deckbuilder {

namespace {

// 把打完的一局记进战绩。返回这一局新解锁的难度；没有新解锁时返回 -1。
int RecordFinishedRun(const AdventureRun& run, bool won) {
  RunOutcome outcome;
  outcome.character_id = run.state().character_id();
  outcome.difficulty = run.difficulty();
  outcome.won = won;
  outcome.battles_won = run.battles_won();
  RunRecords records = save_store::LoadRecords();
  const bool unlocked = records.Record(outcome);
  save_store::SaveRecords(records);
  save_store::DeleteRun();
  return unlocked ? records.highest_unlocked_difficulty() : -1;
}

// 现在连着的联机冒险。会话放在这里，冒险的各个场景才不用一个个往下传。
struct CoopLink {
  OnlineContext context;
  // 最近一次联机冒险里本机玩家的那一局。会话放下之后还留着它（弱引用），
  // 这样晚到的回调拿着这一局来问「下一个场景」时，不会被当成单人冒险
  // 存进单人的存档里。
  std::weak_ptr<AdventureRun> run;
};

CoopLink& Link() {
  static CoopLink* link = new CoopLink();
  return *link;
}

bool IsCoopRun(const AdventureRunPtr& run) {
  return run != nullptr && Link().run.lock() == run;
}

// 联机冒险里，这一局现在该在的场景。
cocos2d::Scene* CoopSceneFor(const AdventureRunPtr& run,
                             const OnlineContext& context) {
  switch (run->phase()) {
    case RunPhase::kInBattle:
      if (context.session->has_unseen_battle()) {
        BattleScene* battle_scene = BattleScene::CreateOnline(
            context,
            [run](const BattleSnapshot& /*result*/) { ShowSceneForRun(run); });
        battle_scene->set_on_quit([] { LeaveCoopAdventure(); });
        return battle_scene;
      }
      // 全队已经进了战斗节点，战斗开始的消息还在路上：先停在地图上，
      // 地图看到战斗开始了会再切过来。
      return AdventureMapScene::Create(run);
    case RunPhase::kChoosingNode:
      return AdventureMapScene::Create(run);
    case RunPhase::kChoosingRelic:
      return RelicChoiceScene::Create(run);
    case RunPhase::kChoosingReward:
      return RewardScene::Create(run);
    case RunPhase::kResting:
      return RestScene::Create(run);
    case RunPhase::kInEvent:
      return EventScene::Create(run);
    case RunPhase::kInShop:
      return ShopScene::Create(run);
    case RunPhase::kVictory:
    case RunPhase::kDefeat:
      return AdventureResultScene::Create(run, -1);
  }
  return nullptr;
}

}  // namespace

void EnterCoopAdventure(const OnlineContext& context) {
  if (context.session == nullptr ||
      context.session->adventure_run() == nullptr) {
    return;
  }
  Link().context = context;
  Link().run = context.session->adventure_run();
  ShowSceneForRun(context.session->adventure_run());
}

const OnlineContext* CoopContextFor(const AdventureRunPtr& run) {
  const OnlineContext& context = Link().context;
  if (run == nullptr || context.session == nullptr ||
      context.session->adventure_run() != run) {
    return nullptr;
  }
  return &context;
}

void LeaveCoopAdventure() { Link().context = OnlineContext(); }

std::string PartyStatusText(const PartyMember& member) {
  if (!member.present) {
    return "已离开";
  }
  switch (member.phase) {
    case RunPhase::kChoosingNode:
      return member.vote.empty() ? "还没投票" : "已投票";
    case RunPhase::kInBattle:
      return "战斗中";
    case RunPhase::kChoosingRelic:
      return "挑遗物";
    case RunPhase::kChoosingReward:
      return "选奖励牌";
    case RunPhase::kResting:
      return "休整中";
    case RunPhase::kInEvent:
      return "奇遇中";
    case RunPhase::kInShop:
      return "逛墨坊";
    case RunPhase::kVictory:
      return "通关";
    case RunPhase::kDefeat:
      return "倒下了";
  }
  return "";
}

AdventureRunPtr StartAdventure(const std::string& character_id,
                               std::uint32_t seed, int difficulty) {
  return std::make_shared<AdventureRun>(GameContent::Instance(),
                                        GenerateCampaign(seed), character_id,
                                        seed, difficulty);
}

AdventureRunPtr StartRandomAdventure(const std::string& character_id,
                                     int difficulty) {
  // 每一局用不同的种子：地图、奖励牌、遗物、奇遇和洗牌结果都不一样。
  std::random_device device;
  return StartAdventure(character_id, NormalizeSeed(device()), difficulty);
}

void AbandonAdventure(const AdventureRunPtr& run) {
  RecordFinishedRun(*run, false);
}

void ShowSceneForRun(const AdventureRunPtr& run) {
  if (IsCoopRun(run)) {
    // 联机冒险：不存档、不记战绩。
    cocos2d::Scene* next = nullptr;
    if (const OnlineContext* context = CoopContextFor(run)) {
      next = CoopSceneFor(run, *context);
    } else if (Link().context.session != nullptr &&
               Link().context.session->state() != SessionState::kDisconnected) {
      // 这一局已经结束，大家回了房间。
      next = LobbyScene::Create(Link().context);
    }
    if (next == nullptr) {
      // 已经离开或者断线了。
      next = MainMenuScene::create();
    }
    cocos2d::Director::getInstance()->replaceScene(next);
    return;
  }
  cocos2d::Scene* scene = nullptr;
  switch (run->phase()) {
    case RunPhase::kChoosingNode:
      // 回到地图就存一次档：关掉游戏再打开，从这里接着走。
      save_store::SaveRun(*run);
      scene = AdventureMapScene::Create(run);
      break;
    case RunPhase::kInBattle: {
      // 战斗界面不认识冒险：打完后把最终快照交给回调，
      // 由这里写回冒险并决定下一个场景。
      BattleScene* battle_scene = BattleScene::CreateLocal(
          run->CreateBattle(), [run](const BattleSnapshot& result) {
            run->CompleteBattle(result);
            ShowSceneForRun(run);
          });
      // 战斗打到一半从设置里退出：这一局作废，把上次在地图上存的档删掉。
      battle_scene->set_on_quit([] { save_store::DeleteRun(); });
      scene = battle_scene;
      break;
    }
    case RunPhase::kChoosingRelic:
      scene = RelicChoiceScene::Create(run);
      break;
    case RunPhase::kChoosingReward:
      scene = RewardScene::Create(run);
      break;
    case RunPhase::kResting:
      scene = RestScene::Create(run);
      break;
    case RunPhase::kInEvent:
      scene = EventScene::Create(run);
      break;
    case RunPhase::kInShop:
      scene = ShopScene::Create(run);
      break;
    case RunPhase::kVictory:
    case RunPhase::kDefeat:
      scene = AdventureResultScene::Create(
          run, RecordFinishedRun(*run, run->phase() == RunPhase::kVictory));
      break;
  }
  cocos2d::Director::getInstance()->replaceScene(scene);
}

std::string SummarizeCards(const std::vector<std::string>& card_ids,
                           const std::string& separator,
                           std::size_t break_after) {
  // 牌组很小，直接用两个平行的 vector 计数，同时保留出现顺序。
  std::vector<std::string> unique_ids;
  std::vector<int> counts;
  for (const std::string& card_id : card_ids) {
    std::size_t index = 0;
    while (index < unique_ids.size() && unique_ids[index] != card_id) {
      ++index;
    }
    if (index == unique_ids.size()) {
      unique_ids.push_back(card_id);
      counts.push_back(0);
    }
    ++counts[index];
  }

  const CardLibrary& cards = GameContent::Instance().cards();
  std::string text;
  for (std::size_t i = 0; i < unique_ids.size(); ++i) {
    if (i > 0) {
      text += i == break_after ? "\n" : separator;
    }
    text += cards.Get(unique_ids[i]).name();
    if (counts[i] > 1) {
      text += " ×" + std::to_string(counts[i]);
    }
  }
  return text;
}

std::string SummarizeRelics(const std::vector<std::string>& relic_ids) {
  if (relic_ids.empty()) {
    return "无";
  }
  std::string text;
  for (const std::string& relic_id : relic_ids) {
    if (!text.empty()) {
      text += "、";
    }
    text += GameContent::Instance().CreateRelic(relic_id)->name();
  }
  return text;
}

}  // namespace deckbuilder
