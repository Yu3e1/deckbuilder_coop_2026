// OnlineSession：房主和客机共用的会话封装，以及「界面接上之前的通知不丢」。
#include "net/online_session.h"

#include <chrono>
#include <thread>

#include "core/character/characters.h"
#include "core/content/game_content.h"
#include "core/enemy/enemies.h"
#include "net/net_test_support.h"
#include "net/tcp_channel.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

// 反复执行 step，直到 done 返回 true 或者超时（真实套接字是异步的）。
template <typename Step, typename Done>
bool PumpUntil(Step step, Done done, int timeout_ms = 3000) {
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline) {
    step();
    if (done()) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}

struct OnlineRoom {
  explicit OnlineRoom(int enemy_hp = 40) : OnlineRoom(CoopFactory(enemy_hp)) {}

  explicit OnlineRoom(HostSession::BattleFactory factory) {
    auto owned_listener =
        std::unique_ptr<LoopbackListener>(new LoopbackListener());
    LoopbackListener* listener = owned_listener.get();
    host = OnlineSession::CreateHost(std::move(owned_listener),
                                     std::move(factory), "boss");
    guest = OnlineSession::CreateGuest(listener->Connect());
    Pump();
  }

  void Pump() {
    for (int i = 0; i < 4; ++i) {
      host->Update();
      guest->Update();
    }
  }

  void EnterBattle() {
    host->SelectCharacter("striker");
    guest->SelectCharacter("poisoner");
    Pump();
    host->SetReady(true);
    guest->SetReady(true);
    Pump();
  }

  std::shared_ptr<OnlineSession> host;
  std::shared_ptr<OnlineSession> guest;
};

TEST(Online_KeepUpdatingUntilLastSessionIsReleased) {
  EXPECT_FALSE(OnlineSession::HasActiveSession());
  OnlineRoom room;
  EXPECT_TRUE(OnlineSession::HasActiveSession());
  room.guest.reset();
  EXPECT_TRUE(OnlineSession::HasActiveSession());
  room.host.reset();
  EXPECT_FALSE(OnlineSession::HasActiveSession());
}

TEST(Online_HostAndGuestShareOneInterface) {
  OnlineRoom room;
  EXPECT_TRUE(room.host->is_host());
  EXPECT_FALSE(room.guest->is_host());
  EXPECT_EQ(room.host->local_slot(), 0);
  EXPECT_EQ(room.guest->local_slot(), 1);
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_EQ(room.guest->state(), SessionState::kLobby);
  EXPECT_TRUE(room.host->battle_controller() == nullptr);
  EXPECT_TRUE(room.guest->battle_controller() == nullptr);

  room.guest->SelectCharacter("poisoner");
  room.Pump();
  EXPECT_EQ(room.host->lobby().slots[1].character_id, std::string("poisoner"));
  EXPECT_EQ(room.guest->lobby().slots[1].character_id, std::string("poisoner"));
}

TEST(Online_GuestLanternBreaksMoonCarpAndBothViewsAgree) {
  OnlineRoom room([](const std::vector<std::string>& ids,
                     const std::string& encounter) {
    return GameContent::Instance().CreateEncounterBattle(
        ids, encounter, 38, {"房主", "客机"});
  });
  room.host->SelectEncounter("moon");
  room.host->SelectCharacter(Inkguard::kId);
  room.guest->SelectCharacter(LanternKeeper::kId);
  room.Pump();
  room.host->SetReady(true);
  room.guest->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.guest->state(), SessionState::kInBattle);
  if (room.guest->state() != SessionState::kInBattle) return;

  RecordingObserver host, guest;
  room.host->AttachBattleView(&host);
  room.guest->AttachBattleView(&guest);
  EXPECT_EQ(guest.last_snapshot.enemies[0].id, std::string(MoonCarp::kId));
  for (int count = 1; count <= 4; ++count) {
    const CardSnapshot& card = guest.last_snapshot.players[1].hand.front();
    const int target = card.target_type == TargetType::kSingleEnemy ? 0 : kNoTarget;
    room.guest->battle_controller()->Submit(Command::PlayCard(1, 0, target));
    room.Pump();
    EXPECT_EQ(host.last_snapshot.players[1].cards_played, count);
    EXPECT_TRUE(SameSnapshot(host.last_snapshot, guest.last_snapshot));
  }
  room.guest->battle_controller()->Submit(Command::EndTurn(1));
  room.Pump();
  room.host->battle_controller()->Submit(Command::EndTurn(0));
  room.Pump();
  EXPECT_EQ(guest.last_snapshot.turn_number, 2);
  EXPECT_EQ(guest.last_snapshot.players[1].cards_played, 0);
  EXPECT_EQ(guest.last_snapshot.enemies[0].block, 0);
  EXPECT_EQ(guest.last_snapshot.enemies[0].strength, 0);
  EXPECT_TRUE(SameSnapshot(host.last_snapshot, guest.last_snapshot));
}

TEST(Online_HostWaitsAloneBeforeGuestJoins) {
  auto host = OnlineSession::CreateHost(
      std::unique_ptr<ChannelListener>(new LoopbackListener()), CoopFactory(),
      "boss");
  host->Update();
  EXPECT_EQ(host->state(), SessionState::kWaitingForGuest);
  host->SelectCharacter("striker");  // 等人的时候就可以先选角色
  EXPECT_EQ(host->lobby().slots[0].character_id, std::string("striker"));
}

TEST(Online_EventsBeforeViewAttachedAreReplayedInOrder) {
  OnlineRoom room;
  room.EnterBattle();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.guest->state(), SessionState::kInBattle);

  // 战斗已经开始，界面这时才创建并接上来。
  RecordingObserver host_view;
  RecordingObserver guest_view;
  room.host->AttachBattleView(&host_view);
  room.guest->AttachBattleView(&guest_view);

  EXPECT_FALSE(host_view.sequences.empty());
  EXPECT_TRUE(host_view.SequencesAreContiguous());
  EXPECT_TRUE(guest_view.SequencesAreContiguous());
  EXPECT_EQ(host_view.sequences.size(), guest_view.sequences.size());
  EXPECT_EQ(host_view.snapshot_count, 1);
  EXPECT_EQ(guest_view.snapshot_count, 1);
  EXPECT_TRUE(SameSnapshot(host_view.last_snapshot, guest_view.last_snapshot));
  EXPECT_TRUE(host_view.last_snapshot.phase == BattlePhase::kPlayerTurn);

  // 补发只有一次：再接一次不会重复收到。
  RecordingObserver second_view;
  room.host->AttachBattleView(&second_view);
  EXPECT_TRUE(second_view.sequences.empty());
  EXPECT_EQ(second_view.snapshot_count, 0);
}

TEST(Online_AttachedViewGetsLiveUpdatesAndRejections) {
  OnlineRoom room;
  room.EnterBattle();
  RecordingObserver host_view;
  RecordingObserver guest_view;
  room.host->AttachBattleView(&host_view);
  room.guest->AttachBattleView(&guest_view);
  const std::size_t opening_events = host_view.sequences.size();

  // 客机通过统一接口拿到控制器并出牌。
  BattleController* guest_controller = room.guest->battle_controller();
  EXPECT_TRUE(guest_controller != nullptr);
  if (guest_controller == nullptr) {
    return;
  }
  EXPECT_EQ(guest_controller->local_player(), 1);
  const int strike = HandIndexIn(guest_view.last_snapshot, 1, "strike6");
  guest_controller->Submit(Command::PlayCard(1, strike, 0));
  room.Pump();
  EXPECT_TRUE(host_view.sequences.size() > opening_events);
  EXPECT_TRUE(host_view.SequencesAreContiguous());
  EXPECT_TRUE(guest_view.SequencesAreContiguous());
  EXPECT_EQ(host_view.last_snapshot.enemies[0].hp, 34);
  EXPECT_TRUE(SameSnapshot(host_view.last_snapshot, guest_view.last_snapshot));

  // 非法命令：拒绝原因送到发出命令的那一方的界面。
  guest_controller->Submit(Command::PlayCard(1, 99, 0));
  room.Pump();
  EXPECT_EQ(guest_view.rejections.size(), 1u);
  EXPECT_TRUE(host_view.rejections.empty());
}

TEST(Online_DetachedViewStopsReceiving) {
  OnlineRoom room;
  room.EnterBattle();
  RecordingObserver view;
  room.host->AttachBattleView(&view);
  const std::size_t before = view.sequences.size();
  room.host->DetachBattleView();

  BattleController* controller = room.host->battle_controller();
  EXPECT_TRUE(controller != nullptr);
  if (controller == nullptr) {
    return;
  }
  const int strike = HandIndexIn(controller->snapshot(), 0, "strike6");
  controller->Submit(Command::PlayCard(0, strike, 0));
  room.Pump();
  EXPECT_EQ(view.sequences.size(), before);

  // 重新接上后，离开期间的事件补发回来，序号仍然连续。
  room.host->AttachBattleView(&view);
  EXPECT_TRUE(view.sequences.size() > before);
  EXPECT_TRUE(view.SequencesAreContiguous());
  EXPECT_EQ(view.last_snapshot.enemies[0].hp, 34);
}

TEST(Online_OnlyHostCanReturnToLobby) {
  OnlineRoom room;
  room.EnterBattle();

  room.guest->ReturnToLobby();  // 客机调用无效
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.guest->state(), SessionState::kInBattle);

  room.host->ReturnToLobby();
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_EQ(room.guest->state(), SessionState::kLobby);
  EXPECT_TRUE(room.host->battle_controller() == nullptr);
  EXPECT_TRUE(room.guest->battle_controller() == nullptr);
  EXPECT_FALSE(room.host->lobby().slots[0].ready);
  EXPECT_FALSE(room.guest->lobby().slots[1].ready);
}

TEST(Online_SecondBattleDoesNotReplayTheFirst) {
  OnlineRoom room;
  room.EnterBattle();
  // 第一场没有界面接上来，通知一直积压着；然后直接返回房间再开一场。
  room.host->ReturnToLobby();
  room.Pump();
  room.host->SetReady(true);
  room.guest->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);

  RecordingObserver host_view;
  RecordingObserver guest_view;
  room.host->AttachBattleView(&host_view);
  room.guest->AttachBattleView(&guest_view);
  // 只收到第二场的开场事件：序号从 1 开始连续。
  EXPECT_FALSE(host_view.sequences.empty());
  EXPECT_TRUE(host_view.SequencesAreContiguous());
  EXPECT_TRUE(guest_view.SequencesAreContiguous());
  EXPECT_EQ(host_view.last_snapshot.turn_number, 1);
}

TEST(Online_UnknownCharacterReportsErrorToHost) {
  OnlineRoom room;
  room.host->SelectCharacter("striker");
  room.guest->SelectCharacter("nobody");
  room.Pump();
  room.host->SetReady(true);
  room.guest->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_FALSE(room.host->last_error().empty());
  EXPECT_TRUE(room.guest->last_error().empty());  // 客机不知道原因
}

// 真实套接字：客机的会话销毁后套接字自动关闭（RAII），房主回到等待状态，
// 之后另一个客机可以再加入。
TEST(Online_GuestLeavingOverTcpReopensTheRoom) {
  std::unique_ptr<TcpListener> listener(new TcpListener(0));
  const std::uint16_t port = listener->port();
  auto host =
      OnlineSession::CreateHost(std::move(listener), CoopFactory(), "boss");
  auto guest =
      OnlineSession::CreateGuest(TcpChannel::Connect("127.0.0.1", port));
  const auto step = [&] {
    host->Update();
    if (guest != nullptr) {
      guest->Update();
    }
  };
  EXPECT_TRUE(
      PumpUntil(step, [&] { return guest->state() == SessionState::kLobby; }));
  EXPECT_EQ(host->state(), SessionState::kLobby);

  guest.reset();  // 客机点了「离开房间」
  EXPECT_TRUE(PumpUntil(
      step, [&] { return host->state() == SessionState::kWaitingForGuest; }));
  EXPECT_FALSE(host->lobby().slots[1].connected);

  guest = OnlineSession::CreateGuest(TcpChannel::Connect("127.0.0.1", port));
  EXPECT_TRUE(
      PumpUntil(step, [&] { return guest->state() == SessionState::kLobby; }));
  EXPECT_TRUE(host->lobby().slots[1].connected);
}

// 房主关掉房间：客机发现连接断开。
TEST(Online_HostLeavingOverTcpDisconnectsGuest) {
  std::unique_ptr<TcpListener> listener(new TcpListener(0));
  const std::uint16_t port = listener->port();
  auto host =
      OnlineSession::CreateHost(std::move(listener), CoopFactory(), "boss");
  auto guest =
      OnlineSession::CreateGuest(TcpChannel::Connect("127.0.0.1", port));
  EXPECT_TRUE(PumpUntil(
      [&] {
        host->Update();
        guest->Update();
      },
      [&] { return guest->state() == SessionState::kLobby; }));
  host.reset();
  EXPECT_TRUE(
      PumpUntil([&] { guest->Update(); },
                [&] { return guest->state() == SessionState::kDisconnected; }));
}

}  // namespace
