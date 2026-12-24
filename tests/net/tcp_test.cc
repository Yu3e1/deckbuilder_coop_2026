// 真实套接字的测试：全部在本机 127.0.0.1 上进行，不需要第二台电脑。
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

#include "core/content/game_content.h"
#include "net/net_test_support.h"
#include "net/room_server.h"
#include "net/socket.h"
#include "net/tcp_channel.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

// 反复执行 step，直到 done 返回 true 或者超时。
// 网络是异步的：发出去的数据要过一小会儿才能在另一端读到。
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

// 建立一对已连接的 TCP 通道。
struct TcpPair {
  TcpPair() : listener(0) {
    client = TcpChannel::Connect("127.0.0.1", listener.port());
    PumpUntil([this] { server = listener.Accept(); },
              [this] { return server != nullptr; });
  }

  TcpListener listener;
  std::unique_ptr<TcpChannel> client;
  std::unique_ptr<MessageChannel> server;
};

TEST(Tcp_ExplicitLocalBindingOnlyAcceptsAValidIpv4) {
  EXPECT_THROW(TcpListener invalid(0, "127.1"), NetworkError);
  EXPECT_THROW(TcpListener invalid(0, "0.0.0.0"), NetworkError);
  TcpListener listener(0, "127.0.0.1");
  auto client = TcpChannel::Connect("127.0.0.1", listener.port());
  std::unique_ptr<MessageChannel> server;
  EXPECT_TRUE(PumpUntil([&] { server = listener.Accept(); },
                        [&] { return server != nullptr; }));
  EXPECT_TRUE(client->is_open());
}

TEST(Tcp_ListenerPicksAFreePort) {
  TcpListener listener(0);
  EXPECT_TRUE(listener.port() != 0);
  EXPECT_TRUE(listener.Accept() == nullptr);  // 没人连接时立刻返回
}

TEST(Tcp_PartyCanJoinBeforeNextServerFrame) {
  // 一桌人几乎同时进房，服务端在下一帧才调用 Accept。
  TcpListener listener(0, "127.0.0.1");
  std::vector<std::unique_ptr<TcpChannel>> guests;
  for (int i = 0; i < kMaxPlayers; ++i) {
    guests.push_back(TcpChannel::Connect("127.0.0.1", listener.port(), 1500));
  }
  std::vector<std::unique_ptr<MessageChannel>> accepted;
  EXPECT_TRUE(PumpUntil([&] {
    auto guest = listener.Accept();
    if (guest) accepted.push_back(std::move(guest));
  }, [&] { return accepted.size() == guests.size(); }));
  EXPECT_EQ(accepted.size(), static_cast<std::size_t>(kMaxPlayers));
}

TEST(Tcp_MessagesTravelBothWays) {
  TcpPair pair;
  EXPECT_TRUE(pair.server != nullptr);
  if (pair.server == nullptr) {
    return;
  }

  std::vector<Message> at_server;
  pair.client->Send(Message::Hello());
  pair.client->Send(Message::SelectCharacter("poisoner"));
  EXPECT_TRUE(PumpUntil(
      [&] {
        for (const Message& message : pair.server->Receive()) {
          at_server.push_back(message);
        }
      },
      [&] { return at_server.size() == 2; }));
  if (at_server.size() != 2) {
    return;
  }
  EXPECT_EQ(at_server[0].type, MessageType::kHello);
  EXPECT_EQ(at_server[1].character_id, std::string("poisoner"));

  // 反方向发一条大的状态消息。
  std::unique_ptr<Battle> battle = MakeCoopBattle({"striker", "poisoner"});
  battle->Start();
  const Message update =
      Message::StateUpdate(battle->log().events(), battle->Snapshot());
  pair.server->Send(update);
  std::vector<Message> at_client;
  EXPECT_TRUE(PumpUntil(
      [&] {
        for (const Message& message : pair.client->Receive()) {
          at_client.push_back(message);
        }
      },
      [&] { return at_client.size() == 1; }));
  if (at_client.size() != 1) {
    return;
  }
  EXPECT_TRUE(EncodeMessage(at_client[0]) == EncodeMessage(update));
}

TEST(Tcp_ManyMessagesArriveInOrder) {
  TcpPair pair;
  if (pair.server == nullptr) {
    EXPECT_TRUE(false);
    return;
  }
  const int total = 500;
  for (int i = 0; i < total; ++i) {
    pair.client->Send(Message::PlayerCommand(Command::PlayCard(1, i, i)));
  }
  std::vector<Message> received;
  EXPECT_TRUE(PumpUntil(
      [&] {
        pair.client->Receive();  // 顺便把还没发完的数据继续发出去
        for (const Message& message : pair.server->Receive()) {
          received.push_back(message);
        }
      },
      [&] { return received.size() == static_cast<std::size_t>(total); }));
  bool in_order = received.size() == static_cast<std::size_t>(total);
  for (std::size_t i = 0; in_order && i < received.size(); ++i) {
    in_order = received[i].command.hand_index == static_cast<int>(i);
  }
  EXPECT_TRUE(in_order);
}

TEST(Tcp_ClosingOneEndIsNoticedByTheOther) {
  TcpPair pair;
  if (pair.server == nullptr) {
    EXPECT_TRUE(false);
    return;
  }
  pair.client->Send(Message::SetReady(true));
  pair.client->Close();
  EXPECT_FALSE(pair.client->is_open());

  // 断开前发出的消息仍然能收到，然后才发现连接已断。
  std::vector<Message> received;
  EXPECT_TRUE(PumpUntil(
      [&] {
        for (const Message& message : pair.server->Receive()) {
          received.push_back(message);
        }
      },
      [&] { return !pair.server->is_open(); }));
  EXPECT_EQ(received.size(), 1u);
  pair.server->Send(Message::Hello());  // 向已断开的连接发送：安全的空操作
  EXPECT_TRUE(pair.server->Receive().empty());
}

TEST(Tcp_GarbageClosesTheConnection) {
  TcpListener listener(0);
  Socket raw = Socket::Connect("127.0.0.1", listener.port(), 3000);
  std::unique_ptr<MessageChannel> server;
  PumpUntil([&] { server = listener.Accept(); },
            [&] { return server != nullptr; });
  EXPECT_TRUE(server != nullptr);
  if (server == nullptr) {
    return;
  }
  // 一个不是我们协议的程序连了进来：长度字段是负数。
  const char junk[] = "\xff\xff\xff\xff hello";
  EXPECT_TRUE(raw.Send(junk, sizeof(junk) - 1) > 0);
  EXPECT_TRUE(PumpUntil([&] { server->Receive(); },
                        [&] { return !server->is_open(); }));
}

TEST(Tcp_ConnectFailuresThrowNetworkError) {
  // 先占一个端口再释放，得到一个大概率没人监听的端口。
  std::uint16_t free_port = 0;
  {
    TcpListener listener(0);
    free_port = listener.port();
  }
  EXPECT_THROW(TcpChannel::Connect("127.0.0.1", free_port, 500), NetworkError);
  EXPECT_THROW(TcpChannel::Connect("not a valid address", 47000, 500),
               NetworkError);
}

TEST(Tcp_PortInUseThrowsNetworkError) {
  TcpListener first(0);
  EXPECT_THROW(TcpListener second(first.port()), NetworkError);
}

TEST(Tcp_SocketMoveTransfersOwnership) {
  Socket listener = Socket::Listen(0);
  const std::uint16_t port = listener.local_port();
  Socket moved = std::move(listener);
  EXPECT_FALSE(listener.valid());  // NOLINT: 故意检查被移走的对象
  EXPECT_TRUE(moved.valid());
  EXPECT_EQ(moved.local_port(), port);
  moved.Close();
  EXPECT_FALSE(moved.valid());
  moved.Close();  // 重复关闭是安全的
}

TEST(Tcp_PassAssistSurvivesBothDirections) {
  auto listener = std::make_unique<TcpListener>(std::uint16_t{0});
  const auto port = listener->port();
  HostSession host(std::move(listener),
      [](const std::vector<std::string>& ids, const std::string&) {
        PlayerSetup first, second;
        first.character_id = ids.at(0);
        second.character_id = ids.at(1);
        first.deck_ids = {"paper_press"};
        second.deck_ids = {"needle"};
        return GameContent::Instance().CreateBattle(
            {first, second}, {"paper_wraith"}, 5);
      });
  ClientSession guest(TcpChannel::Connect("127.0.0.1", port));
  const auto step = [&] { host.Update(); guest.Update(); };
  EXPECT_TRUE(PumpUntil(step, [&] {
    return guest.state() == SessionState::kLobby;
  }));
  host.SelectCharacter("inkguard");
  guest.SelectCharacter("blightscribe");
  EXPECT_TRUE(PumpUntil(step, [&] {
    return !host.lobby().slots[1].character_id.empty() &&
           !guest.lobby().slots[0].character_id.empty();
  }));
  host.SetReady(true);
  guest.SetReady(true);
  EXPECT_TRUE(PumpUntil(step, [&] {
    return host.state() == SessionState::kInBattle &&
           guest.state() == SessionState::kInBattle;
  }));
  auto* a = host.battle_controller();
  auto* b = guest.battle_controller();
  if (!a || !b) return;
  b->Submit(Command::PassCard(1, 0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return b->snapshot().players[0].hand.size() == 2u;
  }));
  EXPECT_EQ(a->snapshot().players[0].hand.back().passed_by, 1);
  EXPECT_TRUE(SameSnapshot(a->snapshot(), b->snapshot()));
  a->Submit(Command::PlayCard(0, 1, 0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return b->snapshot().players[0].assist_used;
  }));
  EXPECT_EQ(b->snapshot().enemies[0].poison, 1);
  EXPECT_TRUE(SameSnapshot(a->snapshot(), b->snapshot()));
}

TEST(Tcp_CoopGlyphBreaksSealOnBothScreens) {
  auto listener = std::make_unique<TcpListener>(std::uint16_t{0});
  const auto port = listener->port();
  HostSession host(std::move(listener),
      [](const std::vector<std::string>& ids, const std::string&) {
        PlayerSetup first, second;
        first.character_id = ids.at(0);
        second.character_id = ids.at(1);
        first.deck_ids = {"trace_copy+", "guard_strike"};
        second.deck_ids = {"trace_copy+", "brushstroke"};
        return GameContent::Instance().CreateBattle(
            {first, second}, {"slip_master"}, 5);
      });
  ClientSession guest(TcpChannel::Connect("127.0.0.1", port));
  const auto step = [&] { host.Update(); guest.Update(); };
  EXPECT_TRUE(PumpUntil(step, [&] {
    return guest.state() == SessionState::kLobby;
  }));
  host.SelectCharacter("inkguard");
  guest.SelectCharacter("blightscribe");
  EXPECT_TRUE(PumpUntil(step, [&] {
    return !host.lobby().slots[1].character_id.empty() &&
           !guest.lobby().slots[0].character_id.empty();
  }));
  host.SetReady(true);
  guest.SetReady(true);
  EXPECT_TRUE(PumpUntil(step, [&] {
    return host.state() == SessionState::kInBattle &&
           guest.state() == SessionState::kInBattle;
  }));
  auto* a = host.battle_controller();
  auto* b = guest.battle_controller();
  if (!a || !b) return;
  a->Submit(Command::PlayCard(0, HandIndexIn(a->snapshot(), 0, "trace_copy+")));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return b->snapshot().copybook.progress == 1;
  }));
  EXPECT_EQ(b->snapshot().enemies[0].boss_state, BossState::kNormal);
  b->Submit(Command::PlayCard(1, HandIndexIn(b->snapshot(), 1, "trace_copy+")));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return b->snapshot().enemies[0].boss_state == BossState::kSealBroken;
  }));
  EXPECT_TRUE(SameSnapshot(a->snapshot(), b->snapshot()));
  a->Submit(Command::EndTurn(0));
  b->Submit(Command::EndTurn(1));
  EXPECT_TRUE(PumpUntil(step, [&] { return b->snapshot().turn_number == 2; }));
  EXPECT_TRUE(SameSnapshot(a->snapshot(), b->snapshot()));
  const auto& boss = b->snapshot().enemies[0];
  EXPECT_EQ(boss.boss_state, BossState::kNormal);
  EXPECT_EQ(boss.block, 0);
  EXPECT_EQ(boss.strength, 0);
}

TEST(Tcp_FullBattleOverRealSockets) {
  std::unique_ptr<TcpListener> listener(new TcpListener(0));
  const std::uint16_t port = listener->port();
  HostSession host(std::move(listener), CoopFactory(12));
  ClientSession client(TcpChannel::Connect("127.0.0.1", port));
  RecordingObserver host_view;
  RecordingObserver client_view;
  host.set_battle_observer(&host_view);
  client.set_battle_observer(&client_view);
  const auto step = [&] {
    host.Update();
    client.Update();
  };

  EXPECT_TRUE(
      PumpUntil(step, [&] { return client.state() == SessionState::kLobby; }));
  host.SelectCharacter("striker");
  client.SelectCharacter("poisoner");
  EXPECT_TRUE(PumpUntil(step, [&] {
    return !host.lobby().slots[1].character_id.empty() &&
           !client.lobby().slots[0].character_id.empty();
  }));
  host.SetReady(true);
  client.SetReady(true);
  EXPECT_TRUE(PumpUntil(step, [&] {
    return host.state() == SessionState::kInBattle &&
           client.state() == SessionState::kInBattle;
  }));
  if (client.battle_controller() == nullptr) {
    return;
  }

  // 两人各打一张 6 点伤害的牌，打倒 12 点生命的敌人。
  host.battle_controller()->Submit(Command::PlayCard(
      0, HandIndexIn(host.battle_controller()->snapshot(), 0, "strike6"), 0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return client.battle_controller()->snapshot().enemies[0].hp == 6;
  }));
  client.battle_controller()->Submit(Command::PlayCard(
      1, HandIndexIn(client.battle_controller()->snapshot(), 1, "strike6"), 0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return client.battle_controller()->snapshot().phase ==
           BattlePhase::kVictory;
  }));
  EXPECT_EQ(host.battle_controller()->snapshot().phase, BattlePhase::kVictory);
  EXPECT_TRUE(SameSnapshot(host.battle_controller()->snapshot(),
                           client.battle_controller()->snapshot()));
  EXPECT_TRUE(client_view.SequencesAreContiguous());
  EXPECT_TRUE(client_view.sequences == host_view.sequences);
}

// 独立服务器：服务器和两个客户端都用真实的 TCP 连接，打完一场再回房间。
TEST(Tcp_DedicatedServerFullBattleOverRealSockets) {
  std::unique_ptr<TcpListener> listener(new TcpListener(0));
  const std::uint16_t port = listener->port();
  RoomServer server(std::move(listener), CoopFactory(12), {"boss"}, 7);
  ClientSession first(TcpChannel::Connect("127.0.0.1", port), "0420");
  RecordingObserver first_view;
  RecordingObserver second_view;
  first.set_battle_observer(&first_view);
  std::unique_ptr<ClientSession> second;
  const auto step = [&] {
    server.Update();
    first.Update();
    if (second != nullptr) {
      second->Update();
    }
  };

  // 先到的人坐稳之后第二个人再连，位置才是确定的。
  EXPECT_TRUE(
      PumpUntil(step, [&] { return first.state() == SessionState::kLobby; }));
  second.reset(
      new ClientSession(TcpChannel::Connect("127.0.0.1", port), "0420"));
  second->set_battle_observer(&second_view);
  EXPECT_TRUE(
      PumpUntil(step, [&] { return second->state() == SessionState::kLobby; }));
  EXPECT_EQ(first.seat(), 0);
  EXPECT_EQ(second->seat(), 1);
  EXPECT_TRUE(second->dedicated());

  first.SelectCharacter("striker");
  second->SelectCharacter("poisoner");
  EXPECT_TRUE(PumpUntil(step, [&] {
    return !first.lobby().slots[1].character_id.empty() &&
           !second->lobby().slots[0].character_id.empty();
  }));
  first.SetReady(true);
  second->SetReady(true);
  EXPECT_TRUE(PumpUntil(step, [&] {
    return first.state() == SessionState::kInBattle &&
           second->state() == SessionState::kInBattle;
  }));
  if (first.battle_controller() == nullptr ||
      second->battle_controller() == nullptr) {
    return;
  }

  // 两人各打一张 6 点伤害的牌，打倒 12 点生命的敌人。
  first.battle_controller()->Submit(Command::PlayCard(
      0, HandIndexIn(first.battle_controller()->snapshot(), 0, "strike6"), 0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return second->battle_controller()->snapshot().enemies[0].hp == 6;
  }));
  second->battle_controller()->Submit(Command::PlayCard(
      1, HandIndexIn(second->battle_controller()->snapshot(), 1, "strike6"),
      0));
  EXPECT_TRUE(PumpUntil(step, [&] {
    return first.battle_controller()->snapshot().phase ==
               BattlePhase::kVictory &&
           second->battle_controller()->snapshot().phase ==
               BattlePhase::kVictory;
  }));
  EXPECT_TRUE(SameSnapshot(first.battle_controller()->snapshot(),
                           second->battle_controller()->snapshot()));
  EXPECT_TRUE(first_view.SequencesAreContiguous());
  EXPECT_TRUE(first_view.sequences == second_view.sequences);

  second->RequestReturnToLobby();
  EXPECT_TRUE(PumpUntil(step, [&] {
    return first.state() == SessionState::kLobby &&
           second->state() == SessionState::kLobby;
  }));

  // 一个人关掉游戏：服务器空出位置，留下的人看到只剩自己。
  second.reset();
  EXPECT_TRUE(PumpUntil(step, [&] { return server.player_count() == 1; }));
  EXPECT_TRUE(
      PumpUntil(step, [&] { return !first.lobby().slots[1].connected; }));
  EXPECT_EQ(first.room_code(), std::string("0420"));
}

TEST(Tcp_LocalAddressesNeverIncludeLoopback) {
  for (const std::string& ip : LocalIpv4Addresses()) {
    EXPECT_TRUE(ip.compare(0, 4, "127.") != 0);
  }
}

}  // namespace

namespace {
TEST(Tcp_ResumeAfterPhysicalSocketLoss) {
  auto listener = new TcpListener(0);
  const auto port = listener->port();
  Greeter gate(std::unique_ptr<ChannelListener>(listener), 8);
  auto first = TcpChannel::Connect("127.0.0.1", port);
  auto* wire = first.get();
  ResumeChannel client(std::move(first), [port]() {
    return TcpChannel::Connect("127.0.0.1", port);
  });
  client.Send(Message::Hello("0234"));
  std::unique_ptr<MessageChannel> server;
  bool joined = false;
  EXPECT_TRUE(PumpUntil([&] {
    auto incoming = gate.Poll();
    if (!incoming.empty()) {
      server = std::move(incoming.front().channel);
      server->Send(Message::Welcome(1, true, "0234"));
    }
    for (auto& m : client.Receive()) joined = m.type == MessageType::kWelcome;
  }, [&] { return joined; }));
  if (!joined) return;
  wire->Close();
  client.Send(Message::SelectCharacter("seal_carver"));
  bool received = false, replied = false;
  EXPECT_TRUE(PumpUntil([&] {
    EXPECT_TRUE(gate.Poll().empty());
    for (auto& m : server->Receive()) {
      EXPECT_FALSE(received);
      received = m.character_id == "seal_carver";
      server->Send(Message::AdventureEnter("c3"));
    }
    for (auto& m : client.Receive()) replied = m.node_id == "c3";
  }, [&] { return received && replied; }));
}
}  // namespace
