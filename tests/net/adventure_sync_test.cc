// 联机冒险在网络上的那一半：开局、投票、战斗、各人自己的操作、有人离开、
// 回房间。使用内存通道，不经过真实网络；规则本身的测试在
// tests/adventure/coop_adventure_test.cc。
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "adventure/coop_adventure.h"
#include "adventure/run_describe.h"
#include "net/net_test_support.h"
#include "net/checkpoint.h"
#include <chrono>
#include "net/online_session.h"
#include "net/room_server.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

constexpr std::uint32_t kRoomSeed = 2026;
// 联机冒险的种子固定下来，每次跑出来的地图、奖励和战斗都一样。
constexpr std::uint32_t kAdventureSeed = 20261203;
const char kCode[] = "1234";

const char* CharacterFor(int index) {
  return index % 2 == 0 ? "inkguard" : "blightscribe";
}

bool IsOver(const BattleSnapshot& snapshot) {
  return snapshot.phase == BattlePhase::kVictory ||
         snapshot.phase == BattlePhase::kDefeat;
}

// 一个人走一步。fight 为真时用最笨的打法：手里第一张出得起的牌打第一个
// 活着的敌人；否则（或者没牌可出）结束回合。返回有没有发出命令。
bool BotStep(OnlineSession& session, bool fight) {
  BattleController* controller = session.battle_controller();
  if (controller == nullptr) {
    return false;
  }
  const BattleSnapshot snapshot = controller->snapshot();
  const std::size_t me = static_cast<std::size_t>(controller->local_player());
  if (snapshot.phase != BattlePhase::kPlayerTurn ||
      me >= snapshot.players.size()) {
    return false;
  }
  const PlayerSnapshot& self = snapshot.players[me];
  if (!self.alive || self.ended_turn) {
    return false;
  }
  if (fight) {
    int target = 0;
    for (std::size_t i = 0; i < snapshot.enemies.size(); ++i) {
      if (snapshot.enemies[i].alive) {
        target = static_cast<int>(i);
        break;
      }
    }
    for (std::size_t i = 0; i < self.hand.size(); ++i) {
      const CardSnapshot& card = self.hand[i];
      if (card.playable && card.cost <= self.energy) {
        controller->Submit(Command::PlayCard(
            static_cast<PlayerIndex>(me), static_cast<int>(i),
            card.target_type == TargetType::kSingleEnemy ? target
                                                         : kNoTarget));
        return true;
      }
    }
  }
  controller->Submit(Command::EndTurn(static_cast<PlayerIndex>(me)));
  return true;
}

// 一个人把自己手头的事办完（都选第一个能选的），回到地图上。操作做在
// 自己那一局上，和玩家在界面上点是同一条路。
void FinishPersonal(AdventureRun& run) {
  int guard = 0;
  while (guard++ < 50) {
    switch (run.phase()) {
      case RunPhase::kChoosingRelic:
        run.ChooseRelic(0);
        break;
      case RunPhase::kChoosingReward:
        run.ChooseReward(0);
        break;
      case RunPhase::kResting:
        run.RestHeal();
        break;
      case RunPhase::kInEvent: {
        std::size_t option = 0;
        while (!run.CanChooseEventOption(option)) {
          ++option;
        }
        run.ChooseEventOption(option);
        break;
      }
      case RunPhase::kInShop:
        run.BuyCard(0);
        run.LeaveShop();
        break;
      default:
        return;
    }
  }
}

// 服务器上的一个房间，几个人都是连进来的。先到的坐前面。
struct Expedition {
  explicit Expedition(int players, const std::string& path = "") {
    auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned.get();
    server.reset(new RoomServer(std::move(owned), CoopFactory(),
                                {"boss", kAdventureEncounterId}, kRoomSeed));
    server->set_adventure_seed(kAdventureSeed);
    if (!path.empty()) server->EnableCheckpoints(kCode, CheckpointFile(path));
    server->set_logger(
        [this](const std::string& line) { log_lines.push_back(line); });
    for (int i = 0; i < players; ++i) {
      std::unique_ptr<MessageChannel> end = listener->Connect();
      wires.push_back(end.get());
      guests.push_back(OnlineSession::CreateGuest(std::move(end), kCode));
      Pump();
    }
  }

  void Pump() {
    for (int i = 0; i < 4; ++i) {
      server->Update();
      for (std::shared_ptr<OnlineSession>& guest : guests) {
        if (guest != nullptr) {
          guest->Update();
        }
      }
    }
  }

  // 选角色、把对手选成冒险、都准备好：冒险开始。
  void Start() {
    for (std::size_t i = 0; i < guests.size(); ++i) {
      guests[i]->SelectCharacter(CharacterFor(static_cast<int>(i)));
    }
    guests[0]->SelectEncounter(kAdventureEncounterId);
    Pump();
    for (std::shared_ptr<OnlineSession>& guest : guests) {
      guest->SetReady(true);
    }
    Pump();
  }

  const Room* room() const { return server->FindRoom(kCode); }
  const CoopAdventure* adventure() const {
    return room() == nullptr ? nullptr : room()->adventure();
  }

  // 第 index 个人掉线。
  void Drop(std::size_t index) {
    wires[index]->Close();
    Pump();
    guests[index].reset();
  }

  // 还连着的每个人：他的副本和服务器上他那一局是不是一模一样。
  bool InSync() const {
    if (adventure() == nullptr) {
      return false;
    }
    for (const std::shared_ptr<OnlineSession>& guest : guests) {
      if (guest == nullptr) {
        continue;
      }
      const std::size_t seat = static_cast<std::size_t>(guest->local_slot());
      if (guest->adventure_run() == nullptr ||
          seat >= adventure()->member_count() ||
          DescribeRun(*guest->adventure_run()) !=
              DescribeRun(*adventure()->run(seat))) {
        return false;
      }
    }
    return true;
  }

  // 还连着的每个人都投自己看到的第一个能走的节点。
  void VoteAll() {
    for (std::shared_ptr<OnlineSession>& guest : guests) {
      if (guest != nullptr) {
        guest->VoteNode(guest->adventure_run()->AvailableNodeIds()[0]);
      }
    }
    Pump();
  }

  // 把正在打的这场战斗打完。
  void PlayBattle(bool fight) {
    int guard = 0;
    while (guard++ < 3000) {
      bool acted = false;
      for (std::shared_ptr<OnlineSession>& guest : guests) {
        if (guest != nullptr && BotStep(*guest, fight)) {
          acted = true;
        }
      }
      Pump();
      if (!acted) {
        break;
      }
    }
  }

  void FinishPersonalAll() {
    for (std::shared_ptr<OnlineSession>& guest : guests) {
      if (guest != nullptr) {
        FinishPersonal(*guest->adventure_run());
      }
    }
    Pump();
  }

  bool Logged(const std::string& text) const {
    for (const std::string& line : log_lines) {
      if (line.find(text) != std::string::npos) {
        return true;
      }
    }
    return false;
  }

  LoopbackListener* listener = nullptr;
  std::unique_ptr<RoomServer> server;
  std::vector<std::shared_ptr<OnlineSession>> guests;
  std::vector<MessageChannel*> wires;
  std::vector<std::string> log_lines;
};

// 房主开的房间：房主是 0 号位，后面是连进来的客机。
struct HostedExpedition {
  explicit HostedExpedition(int guest_count) {
    auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned.get();
    host = OnlineSession::CreateHost(std::move(owned), CoopFactory(), "boss",
                                     kAdventureSeed);
    for (int i = 0; i < guest_count; ++i) {
      std::unique_ptr<MessageChannel> end = listener->Connect();
      wires.push_back(end.get());
      guests.push_back(OnlineSession::CreateGuest(std::move(end)));
      Pump();
    }
  }

  void Pump() {
    for (int i = 0; i < 4; ++i) {
      host->Update();
      for (std::shared_ptr<OnlineSession>& guest : guests) {
        if (guest != nullptr) {
          guest->Update();
        }
      }
    }
  }

  void Start() {
    host->SelectCharacter(CharacterFor(0));
    for (std::size_t i = 0; i < guests.size(); ++i) {
      guests[i]->SelectCharacter(CharacterFor(static_cast<int>(i) + 1));
    }
    host->SelectEncounter(kAdventureEncounterId);
    Pump();
    host->SetReady(true);
    for (std::shared_ptr<OnlineSession>& guest : guests) {
      guest->SetReady(true);
    }
    Pump();
  }

  std::vector<OnlineSession*> Everyone() {
    std::vector<OnlineSession*> all;
    all.push_back(host.get());
    for (std::shared_ptr<OnlineSession>& guest : guests) {
      if (guest != nullptr) {
        all.push_back(guest.get());
      }
    }
    return all;
  }

  void VoteAll() {
    for (OnlineSession* session : Everyone()) {
      session->VoteNode(session->adventure_run()->AvailableNodeIds()[0]);
    }
    Pump();
  }

  void PlayBattle(bool fight) {
    int guard = 0;
    while (guard++ < 3000) {
      bool acted = false;
      for (OnlineSession* session : Everyone()) {
        if (BotStep(*session, fight)) {
          acted = true;
        }
      }
      Pump();
      if (!acted) {
        break;
      }
    }
  }

  // 每个人自己那一局的生命、墨锭和阶段，是不是和房主发给大家的队伍状态
  // 对得上。
  bool PartyMatchesRuns() {
    for (OnlineSession* session : Everyone()) {
      const std::size_t seat = static_cast<std::size_t>(session->local_slot());
      const PartyState& party = session->party();
      if (seat >= party.members.size()) {
        return false;
      }
      const AdventureRun& run = *session->adventure_run();
      const PartyMember& me = party.members[seat];
      if (me.hp != run.state().hp() || me.gold != run.state().gold() ||
          me.phase != run.phase() ||
          me.character_id != run.state().character_id()) {
        return false;
      }
    }
    return true;
  }

  LoopbackListener* listener = nullptr;
  std::shared_ptr<OnlineSession> host;
  std::vector<std::shared_ptr<OnlineSession>> guests;
  std::vector<MessageChannel*> wires;
};

}  // namespace

// ---------- 开局 ----------

TEST(Adventure_StartsWhenTheRoomPicksIt) {
  Expedition trip(3);
  EXPECT_FALSE(trip.guests[0]->in_adventure());
  trip.Start();
  EXPECT_TRUE(trip.adventure() != nullptr);
  EXPECT_EQ(trip.adventure()->member_count(), 3u);
  EXPECT_TRUE(trip.Logged("联机冒险开始"));
  for (int i = 0; i < 3; ++i) {
    OnlineSession& guest = *trip.guests[static_cast<std::size_t>(i)];
    EXPECT_TRUE(guest.in_adventure());
    EXPECT_TRUE(guest.state() == SessionState::kInBattle);
    EXPECT_TRUE(guest.adventure_run() != nullptr);
    EXPECT_EQ(guest.adventure_run()->state().character_id(),
              std::string(CharacterFor(i)));
    // 还没有战斗。
    EXPECT_TRUE(guest.battle_controller() == nullptr);
    EXPECT_FALSE(guest.has_unseen_battle());
    // 每个人都拿到了队伍状态。
    EXPECT_EQ(guest.party().members.size(), 3u);
    EXPECT_EQ(guest.party().members[1].name, std::string("蚀师"));
    EXPECT_EQ(guest.party().leader, 0);
  }
  // 每个人的副本和服务器上他那一局一模一样。
  EXPECT_TRUE(trip.InSync());
}

TEST(Adventure_PracticeBattlesStillWork) {
  // 对手没选成冒险：还是原来的一场练习战。
  Expedition trip(2);
  trip.guests[0]->SelectCharacter("striker");
  trip.guests[1]->SelectCharacter("poisoner");
  trip.Pump();
  trip.guests[0]->SetReady(true);
  trip.guests[1]->SetReady(true);
  trip.Pump();
  EXPECT_TRUE(trip.room()->in_battle());
  EXPECT_FALSE(trip.room()->in_adventure());
  EXPECT_FALSE(trip.guests[0]->in_adventure());
  EXPECT_TRUE(trip.guests[0]->adventure_run() == nullptr);
}

TEST(Adventure_UnknownCharacterDoesNotStartIt) {
  Expedition trip(2);
  trip.guests[0]->SelectCharacter("inkguard");
  trip.guests[1]->SelectCharacter("nobody");
  trip.guests[0]->SelectEncounter(kAdventureEncounterId);
  trip.Pump();
  trip.guests[0]->SetReady(true);
  trip.guests[1]->SetReady(true);
  trip.Pump();
  EXPECT_FALSE(trip.room()->in_adventure());
  EXPECT_FALSE(trip.guests[0]->in_adventure());
  EXPECT_FALSE(trip.guests[0]->lobby().notice.empty());
  EXPECT_FALSE(trip.guests[0]->lobby().slots[0].ready);
}

TEST(Adventure_NobodyJoinsMidway) {
  Expedition trip(2);
  trip.Start();
  auto late = OnlineSession::CreateGuest(trip.listener->Connect(), kCode);
  for (int i = 0; i < 4; ++i) {
    trip.server->Update();
    late->Update();
  }
  EXPECT_TRUE(late->state() == SessionState::kDisconnected);
  EXPECT_FALSE(late->refusal().empty());
  EXPECT_EQ(trip.adventure()->member_count(), 2u);
}

// ---------- 投票选路 ----------

TEST(Adventure_VotesAreSharedAndDecideTheNode) {
  Expedition trip(3);
  trip.Start();
  const std::string start =
      trip.guests[0]->adventure_run()->AvailableNodeIds()[0];
  trip.guests[0]->VoteNode(start);
  trip.guests[2]->VoteNode(start);
  trip.Pump();
  // 还差一个人：大家都看得到谁投了。
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    EXPECT_EQ(guest->party().members[0].vote, start);
    EXPECT_EQ(guest->party().members[1].vote, std::string(""));
    EXPECT_EQ(guest->party().members[2].vote, start);
    EXPECT_TRUE(guest->adventure_run()->phase() == RunPhase::kChoosingNode);
  }
  // 走不到的节点不算数。
  trip.guests[1]->VoteNode("no_such_node");
  trip.Pump();
  EXPECT_TRUE(trip.guests[1]->adventure_run()->phase() ==
              RunPhase::kChoosingNode);

  trip.guests[1]->VoteNode(start);
  trip.Pump();
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    // 每个人的副本都进了这个节点，票清空，带路人换了下一个。
    EXPECT_EQ(guest->adventure_run()->current_node()->id(), start);
    EXPECT_EQ(guest->party().members[0].vote, std::string(""));
    EXPECT_EQ(guest->party().leader, 1);
  }
  EXPECT_TRUE(trip.InSync());
}

// ---------- 战斗 ----------

TEST(Adventure_FirstNodeIsABattleEveryoneJoins) {
  Expedition trip(3);
  trip.Start();
  trip.VoteAll();
  EXPECT_TRUE(trip.room()->in_battle());
  for (int i = 0; i < 3; ++i) {
    OnlineSession& guest = *trip.guests[static_cast<std::size_t>(i)];
    EXPECT_TRUE(guest.adventure_run()->phase() == RunPhase::kInBattle);
    // 新的战斗开始了，战斗界面还没接上。
    EXPECT_TRUE(guest.has_unseen_battle());
    EXPECT_TRUE(guest.battle_controller() != nullptr);
    EXPECT_EQ(guest.battle_controller()->local_player(), i);
    EXPECT_EQ(guest.battle_controller()->snapshot().players.size(), 3u);
  }
  // 战斗界面接上来：开场的事件一条不少，标记清掉。
  RecordingObserver view;
  trip.guests[1]->AttachBattleView(&view);
  EXPECT_FALSE(trip.guests[1]->has_unseen_battle());
  EXPECT_TRUE(!view.sequences.empty());
  EXPECT_TRUE(view.SequencesAreContiguous());
  trip.guests[1]->DetachBattleView();
}

TEST(Adventure_BattleResultReachesEveryReplica) {
  Expedition trip(2);
  trip.Start();
  trip.VoteAll();
  trip.PlayBattle(true);
  const BattleSnapshot& end = trip.room()->snapshot();
  EXPECT_TRUE(end.phase == BattlePhase::kVictory);
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    // 打赢了：每个人都在选自己的奖励牌，生命是战斗结束时自己的生命。
    EXPECT_TRUE(guest->adventure_run()->phase() == RunPhase::kChoosingReward);
    EXPECT_EQ(guest->adventure_run()->battles_won(), 1);
    const std::size_t seat = static_cast<std::size_t>(guest->local_slot());
    EXPECT_EQ(guest->adventure_run()->state().hp(),
              end.players[seat].hp > 0 ? end.players[seat].hp : 1);
    EXPECT_TRUE(guest->party().members[seat].phase ==
                RunPhase::kChoosingReward);
  }
  EXPECT_TRUE(trip.InSync());
}

TEST(Adventure_BuildPreviewAndChoiceSyncPerSeat) {
  Expedition trip(2);
  trip.Start();
  trip.VoteAll();
  trip.PlayBattle(true);
  auto& mine = *trip.guests[1]->adventure_run();
  const auto original = mine.reward_choices();
  for (std::size_t choice : {1u, 2u, 0u, 2u}) {
    EXPECT_TRUE(mine.SelectBuildPath(choice));
    trip.Pump();
    const auto& server = trip.adventure()->run(1);
    EXPECT_EQ(server->build_index(), choice);
    EXPECT_TRUE(server->reward_choices() == mine.reward_choices());
    if (choice == 0) EXPECT_TRUE(mine.reward_choices() == original);
    EXPECT_EQ(trip.adventure()->run(0)->build_index(), 0u);
    EXPECT_TRUE(trip.InSync());
  }
  const auto picked = mine.reward_choices().back();
  EXPECT_TRUE(mine.ChooseReward(2));
  trip.Pump();
  EXPECT_EQ(trip.adventure()->run(1)->state().deck_ids().back(), picked);
  EXPECT_TRUE(trip.InSync());
}

TEST(Adventure_PersonalChoicesAreMirroredOnTheServer) {
  Expedition trip(2);
  trip.Start();
  trip.VoteAll();
  trip.PlayBattle(true);
  AdventureRun& mine = *trip.guests[1]->adventure_run();
  EXPECT_TRUE(mine.phase() == RunPhase::kChoosingReward);
  const std::string picked = mine.reward_choices()[1];
  const std::size_t deck_before =
      trip.adventure()->run(1)->state().deck_ids().size();
  // 我在自己的副本上选了第二张牌。
  EXPECT_TRUE(mine.ChooseReward(1));
  trip.Pump();
  const std::vector<std::string>& server_deck =
      trip.adventure()->run(1)->state().deck_ids();
  EXPECT_EQ(server_deck.size(), deck_before + 1);
  EXPECT_EQ(server_deck.back(), picked);
  EXPECT_TRUE(trip.InSync());
  // 队友看得到我选完了、他自己还没选。
  EXPECT_TRUE(trip.guests[0]->party().members[1].phase ==
              RunPhase::kChoosingNode);
  EXPECT_TRUE(trip.guests[0]->party().members[0].phase ==
              RunPhase::kChoosingReward);
  // 还有人没选完：我投了票也定不下来。
  trip.guests[1]->VoteNode(mine.AvailableNodeIds()[0]);
  trip.Pump();
  EXPECT_TRUE(mine.phase() == RunPhase::kChoosingNode);
  EXPECT_FALSE(trip.guests[0]->party().members[1].vote.empty());
}

TEST(Adventure_ReplicasMatchTheServerAllTheWay) {
  // 一路走下去，直到这一局结束（通关或者全队倒下）：每一步之后，每个人
  // 的副本都和服务器上他那一局一模一样。
  Expedition trip(3);
  trip.Start();
  int nodes = 0;
  int guard = 0;
  while (!trip.adventure()->IsOver() && guard++ < 200) {
    trip.VoteAll();
    ++nodes;
    EXPECT_TRUE(trip.InSync());
    if (trip.adventure()->battle_running()) {
      trip.PlayBattle(true);
      EXPECT_FALSE(trip.adventure()->battle_running());
      EXPECT_TRUE(trip.InSync());
    }
    trip.FinishPersonalAll();
    EXPECT_TRUE(trip.InSync());
  }
  EXPECT_TRUE(trip.adventure()->IsOver());
  // 至少走过了几个节点、打过了几场。
  EXPECT_TRUE(nodes >= 3);
  EXPECT_FALSE(trip.Logged("对不上"));
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    EXPECT_TRUE(guest->adventure_run()->IsOver());
    EXPECT_EQ(guest->adventure_run()->phase() == RunPhase::kVictory,
              trip.adventure()->won());
  }
}

TEST(Adventure_DefeatEndsItForEveryoneAndTheyGoBackToTheRoom) {
  Expedition trip(2);
  trip.Start();
  // 没打完之前，谁也不能把大家带回房间。
  trip.guests[0]->ReturnToLobby();
  trip.Pump();
  EXPECT_TRUE(trip.room()->in_adventure());

  trip.VoteAll();
  trip.guests[1]->ReturnToLobby();
  trip.Pump();
  EXPECT_TRUE(trip.room()->in_adventure());

  // 两个人都只结束回合，不出牌：全队倒下。
  trip.PlayBattle(false);
  EXPECT_TRUE(trip.room()->snapshot().phase == BattlePhase::kDefeat);
  EXPECT_TRUE(trip.adventure()->IsOver());
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    EXPECT_TRUE(guest->adventure_run()->phase() == RunPhase::kDefeat);
    EXPECT_TRUE(guest->in_adventure());
  }
  EXPECT_TRUE(trip.InSync());

  // 结束了：谁点返回都行，大家一起回房间，可以再开一局。
  trip.guests[1]->ReturnToLobby();
  trip.Pump();
  EXPECT_FALSE(trip.room()->in_adventure());
  EXPECT_FALSE(trip.room()->in_battle());
  for (std::shared_ptr<OnlineSession>& guest : trip.guests) {
    EXPECT_FALSE(guest->in_adventure());
    EXPECT_TRUE(guest->adventure_run() == nullptr);
    EXPECT_TRUE(guest->state() == SessionState::kLobby);
    EXPECT_FALSE(guest->lobby().slots[0].ready);
  }
  trip.guests[0]->SetReady(true);
  trip.guests[1]->SetReady(true);
  trip.Pump();
  EXPECT_TRUE(trip.guests[0]->in_adventure());
  EXPECT_TRUE(trip.InSync());
}

// ---------- 有人离开 ----------

TEST(Adventure_TheRestGoOnWhenSomeoneLeavesOnTheMap) {
  Expedition trip(3);
  trip.Start();
  const std::string start =
      trip.guests[0]->adventure_run()->AvailableNodeIds()[0];
  trip.guests[0]->VoteNode(start);
  trip.guests[2]->VoteNode(start);
  trip.Pump();
  EXPECT_FALSE(trip.room()->in_battle());
  // 一直没投票的 2 号位掉线了：剩下两个人的票就够了。
  trip.Drop(1);
  EXPECT_EQ(trip.adventure()->member_count(), 2u);
  EXPECT_TRUE(trip.room()->in_battle());
  // 后面的人往前补了一个位置，战斗里是两个人。
  EXPECT_EQ(trip.guests[2]->local_slot(), 1);
  EXPECT_EQ(trip.guests[2]->battle_controller()->local_player(), 1);
  EXPECT_EQ(trip.guests[2]->battle_controller()->snapshot().players.size(),
            2u);
  EXPECT_EQ(trip.guests[0]->party().members.size(), 2u);
  EXPECT_TRUE(trip.InSync());

  // 换了位置的人打完之后，结果也写对了地方。
  trip.PlayBattle(true);
  EXPECT_TRUE(trip.InSync());
  EXPECT_TRUE(trip.guests[2]->adventure_run()->phase() !=
              RunPhase::kInBattle);
}

TEST(Adventure_TheRestFightOnWhenSomeoneLeavesMidBattle) {
  Expedition trip(3);
  trip.Start();
  trip.VoteAll();
  EXPECT_TRUE(trip.room()->in_battle());
  trip.Drop(0);
  // 战斗里的位置不能变：先留着，他的角色倒下。
  EXPECT_EQ(trip.adventure()->member_count(), 3u);
  EXPECT_FALSE(trip.adventure()->present(0));
  EXPECT_FALSE(trip.room()->snapshot().players[0].alive);
  EXPECT_EQ(trip.guests[1]->local_slot(), 1);
  EXPECT_FALSE(trip.guests[1]->party().members[0].present);

  trip.PlayBattle(true);
  // 打完了：位置往前补，各人的结果还是各人的。
  EXPECT_EQ(trip.adventure()->member_count(), 2u);
  EXPECT_EQ(trip.guests[1]->local_slot(), 0);
  EXPECT_EQ(trip.guests[2]->local_slot(), 1);
  EXPECT_TRUE(trip.InSync());
  // 剩下的人接着走。
  if (!trip.adventure()->IsOver()) {
    trip.FinishPersonalAll();
    trip.VoteAll();
    EXPECT_EQ(trip.guests[1]->adventure_run()->path().size(), 2u);
    EXPECT_TRUE(trip.InSync());
  }
}

TEST(Adventure_LastPlayerCanFinishAlone) {
  Expedition trip(2);
  trip.Start();
  trip.Drop(1);
  EXPECT_TRUE(trip.room() != nullptr);
  EXPECT_EQ(trip.adventure()->member_count(), 1u);
  trip.VoteAll();
  EXPECT_TRUE(trip.room()->in_battle());
  EXPECT_EQ(trip.guests[0]->battle_controller()->snapshot().players.size(),
            1u);
  EXPECT_TRUE(trip.InSync());
}

TEST(Adventure_RoomClosesWhenEveryoneLeaves) {
  Expedition trip(2);
  trip.Start();
  trip.VoteAll();
  trip.Drop(0);
  trip.Drop(1);
  EXPECT_TRUE(trip.room() == nullptr);
  EXPECT_EQ(trip.server->room_count(), 0u);
}

// ---------- 房主开的房间 ----------

TEST(Adventure_HostPlaysOnItsOwnCopy) {
  HostedExpedition trip(2);
  trip.Start();
  for (OnlineSession* session : trip.Everyone()) {
    EXPECT_TRUE(session->in_adventure());
    EXPECT_TRUE(session->adventure_run() != nullptr);
    EXPECT_EQ(session->party().members.size(), 3u);
  }
  EXPECT_EQ(trip.host->adventure_run()->state().character_id(),
            std::string("inkguard"));
  EXPECT_TRUE(trip.PartyMatchesRuns());

  // 房主投票不经过网络，其余两个人发消息：结果一样。
  trip.VoteAll();
  for (OnlineSession* session : trip.Everyone()) {
    EXPECT_TRUE(session->adventure_run()->phase() == RunPhase::kInBattle);
    EXPECT_TRUE(session->has_unseen_battle());
    EXPECT_EQ(session->battle_controller()->snapshot().players.size(), 3u);
  }
  // 有人选了同一个角色：名字后面带位置。
  EXPECT_EQ(trip.host->battle_controller()->snapshot().players[0].name,
            std::string("砚卫（房主）"));

  trip.PlayBattle(true);
  for (OnlineSession* session : trip.Everyone()) {
    EXPECT_TRUE(session->adventure_run()->phase() != RunPhase::kInBattle);
  }
  EXPECT_TRUE(trip.PartyMatchesRuns());
}

TEST(Adventure_HostChoicesReachTheGuests) {
  HostedExpedition trip(1);
  trip.Start();
  trip.VoteAll();
  trip.PlayBattle(true);
  AdventureRun& host_run = *trip.host->adventure_run();
  if (host_run.phase() == RunPhase::kChoosingReward) {
    // 房主直接在自己那一局上选牌；客机从队伍状态里看到他选完了。
    EXPECT_TRUE(trip.guests[0]->party().members[0].phase ==
                RunPhase::kChoosingReward);
    EXPECT_TRUE(host_run.SkipReward());
    trip.Pump();
    EXPECT_TRUE(trip.guests[0]->party().members[0].phase ==
                RunPhase::kChoosingNode);
    EXPECT_TRUE(trip.PartyMatchesRuns());
  }
}

TEST(Adventure_HostCanTakeEveryoneBackToTheRoom) {
  HostedExpedition trip(2);
  trip.Start();
  trip.VoteAll();
  // 房主拿着自己那一局（界面上会这样），然后带大家回房间。
  std::shared_ptr<AdventureRun> kept = trip.host->adventure_run();
  trip.host->ReturnToLobby();
  trip.Pump();
  for (OnlineSession* session : trip.Everyone()) {
    EXPECT_FALSE(session->in_adventure());
    EXPECT_TRUE(session->state() == SessionState::kLobby);
    EXPECT_TRUE(session->battle_controller() == nullptr);
  }
  // 留在手里的那一局已经和房间脱开，再操作也不会出事。
  kept->SkipReward();
  trip.Pump();
  EXPECT_TRUE(trip.host->state() == SessionState::kLobby);
}

TEST(Adventure_GuestKeepsItsReplicaSafeAfterLeaving) {
  HostedExpedition trip(1);
  trip.Start();
  trip.VoteAll();
  trip.PlayBattle(true);
  std::shared_ptr<AdventureRun> kept = trip.guests[0]->adventure_run();
  // 客机退出（会话销毁），界面手里还拿着副本：再操作不会去碰已经没了的
  // 连接。
  trip.guests[0].reset();
  trip.Pump();
  kept->SkipReward();
  kept->ChooseReward(0);
  // 房主一个人接着走。
  EXPECT_TRUE(trip.host->in_adventure());
  EXPECT_EQ(trip.host->party().members.size(), 1u);
}

namespace {
TEST(Expedition_RestartRestoresBothDecksAndLeader) {
  const std::string path = "moyuan-party-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()) + ".sav";
  std::vector<std::string> expected;
  {
    Expedition trip(2, path);
    trip.Start();
    EXPECT_TRUE(trip.InSync());
    if (!trip.adventure()) return;
    trip.VoteAll();
    trip.PlayBattle(true);
    trip.FinishPersonalAll();
    EXPECT_TRUE(trip.InSync());
    EXPECT_EQ(trip.adventure()->leader(), 1u);
    for (auto& guest : trip.guests)
      expected.push_back(EncodeRunSave(guest->adventure_run()->Save()));
  }
  {
    Expedition wrong(3, path);
    wrong.Start();
    EXPECT_TRUE(wrong.adventure() == nullptr);
  }
  {
    Expedition resumed(2, path);
    resumed.Start();
    EXPECT_TRUE(resumed.InSync());
    if (!resumed.adventure()) return;
    EXPECT_EQ(resumed.adventure()->leader(), 1u);
    for (std::size_t i = 0; i < 2; ++i)
      EXPECT_EQ(EncodeRunSave(resumed.guests[i]->adventure_run()->Save()), expected[i]);
    resumed.VoteAll();
    EXPECT_TRUE(resumed.InSync());
  }
  EXPECT_TRUE(CheckpointFile(path).save({}));
}
}  // namespace
