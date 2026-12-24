// 独立服务器的测试：一个 RoomServer 加几个 ClientSession，用内存通道连在
// 一起，不经过真实网络（真实套接字的那一条在 tcp_test.cc）。
#include "net/room_server.h"

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "net/net_test_support.h"
#include "net/online_session.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

// 服务器随机挑房间号用的种子。测试里固定，结果才能复现。
constexpr std::uint32_t kSeed = 2026;
// 测试里几个朋友约好的房间号。
const char kCode[] = "1234";

// 一张两人桌：服务器在中间，两个人进的是同一个房间（约好的房间号）。
// first 先连上（坐 1 号位），second 后连上。
struct Table {
  explicit Table(int enemy_hp = 40) {
    auto owned_listener =
        std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned_listener.get();
    server.reset(new RoomServer(std::move(owned_listener),
                                CoopFactory(enemy_hp, &seen_encounter),
                                {"boss", "pair", "abyss"}, kSeed));
    server->set_logger(
        [this](const std::string& line) { log_lines.push_back(line); });
    first.reset(new ClientSession(listener->Connect(), kCode));
    Pump();
    second.reset(new ClientSession(listener->Connect(), kCode));
    first->set_battle_observer(&first_view);
    second->set_battle_observer(&second_view);
    Pump();
  }

  // 让三方把手头的消息都处理完。内存通道没有延迟，来回几次就稳定了。
  void Pump() {
    for (int i = 0; i < 4; ++i) {
      server->Update();
      if (first != nullptr) {
        first->Update();
      }
      if (second != nullptr) {
        second->Update();
      }
    }
  }

  // 两人选角色并准备，进入战斗。
  void EnterBattle() {
    first->SelectCharacter("striker");
    second->SelectCharacter("poisoner");
    Pump();
    first->SetReady(true);
    second->SetReady(true);
    Pump();
  }

  // 这张桌子所在的房间；房间关掉之后是 nullptr。
  const Room* room() const { return server->FindRoom(kCode); }
  bool in_battle() const { return room() != nullptr && room()->in_battle(); }

  // 运行记录里有没有包含这段文字的一行。
  bool Logged(const std::string& text) const {
    for (const std::string& line : log_lines) {
      if (line.find(text) != std::string::npos) {
        return true;
      }
    }
    return false;
  }

  LoopbackListener* listener = nullptr;
  std::string seen_encounter;
  std::vector<std::string> log_lines;
  std::unique_ptr<RoomServer> server;
  std::unique_ptr<ClientSession> first;
  std::unique_ptr<ClientSession> second;
  RecordingObserver first_view;
  RecordingObserver second_view;
};

// 只有一个服务器、没有人连的时候用。
struct BareServer {
  BareServer() {
    auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned.get();
    server.reset(new RoomServer(std::move(owned), CoopFactory(),
                                {"boss", "pair"}, kSeed));
  }

  // 服务器和给出的几个客户端各处理几轮消息。
  void Pump(std::initializer_list<ClientSession*> clients) {
    for (int i = 0; i < 4; ++i) {
      server->Update();
      for (ClientSession* client : clients) {
        client->Update();
      }
    }
  }

  LoopbackListener* listener = nullptr;
  std::unique_ptr<RoomServer> server;
};

// ---------- 房间 ----------

TEST(Server_NeedsAtLeastOneEncounter) {
  EXPECT_THROW(
      RoomServer(std::unique_ptr<ChannelListener>(new LoopbackListener()),
                 CoopFactory(), {}, kSeed),
      std::invalid_argument);
}

TEST(Server_SeatsPlayersInOrderOfArrival) {
  Table table;
  EXPECT_EQ(table.server->room_count(), 1u);
  EXPECT_EQ(table.server->player_count(), 2);
  EXPECT_EQ(table.first->seat(), 0);
  EXPECT_EQ(table.second->seat(), 1);
  EXPECT_TRUE(table.first->dedicated());
  EXPECT_TRUE(table.second->dedicated());
  EXPECT_EQ(table.first->room_code(), std::string(kCode));
  EXPECT_EQ(table.second->room_code(), std::string(kCode));
  EXPECT_EQ(table.first->state(), SessionState::kLobby);
  EXPECT_EQ(table.second->state(), SessionState::kLobby);
  // 两个人看到的房间状态和服务器的一样。
  for (const ClientSession* client : {table.first.get(), table.second.get()}) {
    EXPECT_TRUE(client->lobby().slots[0].connected);
    EXPECT_TRUE(client->lobby().slots[1].connected);
    EXPECT_FALSE(client->lobby().slots[2].connected);
    EXPECT_EQ(client->lobby().encounter_id, std::string("boss"));
  }
  EXPECT_TRUE(table.Logged("开了一个新房间 1234"));
  EXPECT_TRUE(table.Logged("[房间 1234]"));
  EXPECT_TRUE(table.Logged("1 号位"));
  EXPECT_TRUE(table.Logged("2 号位"));
}

TEST(Server_FirstPlayerWaitsAloneInTheLobby) {
  BareServer bare;
  ClientSession alone(bare.listener->Connect());
  bare.Pump({&alone});
  EXPECT_EQ(alone.state(), SessionState::kLobby);
  EXPECT_EQ(alone.seat(), 0);
  EXPECT_FALSE(alone.lobby().slots[1].connected);

  // 一个人选好角色、点了准备也不会开战。
  alone.SelectCharacter("striker");
  bare.Pump({&alone});
  alone.SetReady(true);
  bare.Pump({&alone});
  EXPECT_TRUE(alone.lobby().slots[0].ready);
  EXPECT_EQ(alone.state(), SessionState::kLobby);
}

TEST(Server_SelectionAndReadyAreSeenByBoth) {
  Table table;
  table.first->SelectCharacter("striker");
  table.second->SelectCharacter("poisoner");
  table.Pump();
  EXPECT_EQ(table.second->lobby().slots[0].character_id,
            std::string("striker"));
  EXPECT_EQ(table.first->lobby().slots[1].character_id,
            std::string("poisoner"));

  table.second->SetReady(true);
  table.Pump();
  EXPECT_TRUE(table.first->lobby().slots[1].ready);
  EXPECT_FALSE(table.in_battle());  // 1 号位还没准备

  // 换角色会取消自己的准备。
  table.second->SelectCharacter("striker");
  table.Pump();
  EXPECT_FALSE(table.first->lobby().slots[1].ready);
}

TEST(Server_CannotReadyWithoutCharacter) {
  Table table;
  table.first->SetReady(true);
  table.Pump();
  EXPECT_FALSE(table.room()->lobby().slots[0].ready);
}

TEST(Server_EitherPlayerCanChangeTheEncounter) {
  Table table;
  table.first->SelectCharacter("striker");
  table.second->SelectCharacter("poisoner");
  table.Pump();
  table.first->SetReady(true);
  table.Pump();

  table.second->SelectEncounter("abyss");
  table.Pump();
  EXPECT_EQ(table.first->lobby().encounter_id, std::string("abyss"));
  EXPECT_EQ(table.second->lobby().encounter_id, std::string("abyss"));
  // 对手变了，已经准备的人要重新确认。
  EXPECT_FALSE(table.first->lobby().slots[0].ready);

  table.first->SelectEncounter("pair");
  table.Pump();
  EXPECT_EQ(table.second->lobby().encounter_id, std::string("pair"));

  // 开战时工厂拿到的就是房间里选中的那一场。
  table.first->SetReady(true);
  table.second->SetReady(true);
  table.Pump();
  EXPECT_TRUE(table.in_battle());
  EXPECT_EQ(table.seen_encounter, std::string("pair"));
}

TEST(Server_UnknownEncounterIsIgnored) {
  Table table;
  table.first->SelectCharacter("striker");
  table.Pump();
  table.first->SetReady(true);
  table.Pump();
  table.second->SelectEncounter("no_such_encounter");
  table.Pump();
  EXPECT_EQ(table.room()->lobby().encounter_id, std::string("boss"));
  EXPECT_TRUE(table.room()->lobby().slots[0].ready);  // 没有变化，不用重新准备

  // 选中已经选中的那一场也不算变化。
  table.second->SelectEncounter("boss");
  table.Pump();
  EXPECT_TRUE(table.room()->lobby().slots[0].ready);
}

TEST(Server_FifthPlayerInARoomIsTurnedAway) {
  Table table;
  ClientSession third(table.listener->Connect(), kCode);
  ClientSession fourth(table.listener->Connect(), kCode);
  ClientSession fifth(table.listener->Connect(), kCode);
  for (int i = 0; i < 4; ++i) {
    table.Pump();
    third.Update();
    fourth.Update();
    fifth.Update();
  }
  EXPECT_EQ(third.seat(), 2);
  EXPECT_EQ(fourth.seat(), 3);
  EXPECT_EQ(fifth.state(), SessionState::kDisconnected);
  EXPECT_TRUE(fifth.refusal().find("已满") != std::string::npos);
  EXPECT_EQ(table.server->player_count(), 4);
  EXPECT_EQ(table.server->room_count(), 1u);
  EXPECT_EQ(table.first->state(), SessionState::kLobby);
  EXPECT_TRUE(table.Logged("房间已满"));
}

TEST(Server_WrongProtocolVersionIsDropped) {
  BareServer bare;
  std::unique_ptr<MessageChannel> stranger = bare.listener->Connect();
  Message hello = Message::Hello();
  hello.protocol_version = kProtocolVersion - 1;
  stranger->Send(hello);
  bare.server->Update();
  EXPECT_FALSE(stranger->is_open());
  EXPECT_EQ(bare.server->player_count(), 0);
  EXPECT_EQ(bare.server->room_count(), 0u);

  // 用 ClientSession 的人能看到原因。
  std::unique_ptr<MessageChannel> old_end = bare.listener->Connect();
  old_end->Send(hello);  // 抢在 ClientSession 自己的握手前面
  ClientSession old_game(std::move(old_end));
  bare.Pump({&old_game});
  EXPECT_EQ(old_game.state(), SessionState::kDisconnected);
  EXPECT_TRUE(old_game.refusal().find("版本") != std::string::npos);
  EXPECT_TRUE(old_game.refusal().find(std::to_string(hello.protocol_version)) !=
              std::string::npos);
  EXPECT_TRUE(old_game.refusal().find(std::to_string(kProtocolVersion)) !=
              std::string::npos);
}

TEST(Server_MessageBeforeHelloIsDropped) {
  BareServer bare;
  std::unique_ptr<MessageChannel> stranger = bare.listener->Connect();
  stranger->Send(Message::SetReady(true));
  bare.server->Update();
  EXPECT_FALSE(stranger->is_open());
  EXPECT_EQ(bare.server->player_count(), 0);
  EXPECT_EQ(bare.server->room_count(), 0u);
}

TEST(Server_UnfinishedHandshakeExpiresWithoutBlockingAnotherGuest) {
  auto listener = std::make_unique<LoopbackListener>();
  auto* entry = listener.get();
  Greeter door(std::move(listener), 4);
  const auto start = Greeter::Clock::now();
  auto silent = entry->Connect();
  EXPECT_TRUE(door.Poll(start).empty());
  EXPECT_TRUE(door.Poll(start + std::chrono::seconds(9)).empty());
  EXPECT_TRUE(silent->is_open());
  auto guest = entry->Connect();
  guest->Send(Message::Hello());
  const auto accepted = door.Poll(start + std::chrono::seconds(10));
  EXPECT_EQ(accepted.size(), 1u);
  EXPECT_FALSE(silent->is_open());
  EXPECT_EQ(door.pending_count(), 0u);
}

TEST(Server_SilentConnectionsCannotHoldTheSeats) {
  BareServer bare;
  // 连上来却一句话不说的连接：不占位置，积压太多时最早的被关掉。
  std::vector<std::unique_ptr<MessageChannel>> silent;
  for (std::size_t i = 0; i < RoomServer::kMaxPendingConnections + 1; ++i) {
    silent.push_back(bare.listener->Connect());
  }
  bare.server->Update();
  EXPECT_EQ(bare.server->player_count(), 0);
  EXPECT_EQ(bare.server->room_count(), 0u);
  EXPECT_FALSE(silent.front()->is_open());
  EXPECT_TRUE(silent.back()->is_open());

  // 正常的玩家仍然能坐进来。
  ClientSession first(bare.listener->Connect(), kCode);
  ClientSession second(bare.listener->Connect(), kCode);
  bare.Pump({&first, &second});
  EXPECT_EQ(bare.server->player_count(), 2);
  EXPECT_EQ(first.state(), SessionState::kLobby);
  EXPECT_EQ(second.state(), SessionState::kLobby);
}

TEST(Server_UnknownCharacterKeepsEveryoneInLobbyWithNotice) {
  Table table;
  table.first->SelectCharacter("striker");
  table.second->SelectCharacter("no_such_character");
  table.Pump();
  table.first->SetReady(true);
  table.second->SetReady(true);
  table.Pump();
  EXPECT_FALSE(table.in_battle());
  EXPECT_EQ(table.first->state(), SessionState::kLobby);
  // 两个人的准备都被取消，并且都能看到原因。
  EXPECT_FALSE(table.first->lobby().slots[0].ready);
  EXPECT_FALSE(table.first->lobby().slots[1].ready);
  EXPECT_FALSE(table.first->lobby().notice.empty());
  EXPECT_TRUE(table.first->lobby().notice == table.second->lobby().notice);

  // 改成正确的角色后可以正常开战，提示也清掉了。
  table.second->SelectCharacter("poisoner");
  table.Pump();
  table.first->SetReady(true);
  table.second->SetReady(true);
  table.Pump();
  EXPECT_TRUE(table.in_battle());
}

// ---------- 战斗同步 ----------

TEST(Server_BattleStartsForBothWithTheSameSnapshot) {
  Table table;
  table.EnterBattle();
  EXPECT_TRUE(table.in_battle());
  EXPECT_EQ(table.first->state(), SessionState::kInBattle);
  EXPECT_EQ(table.second->state(), SessionState::kInBattle);
  // 每个人操作的是自己位置上的那名玩家。
  EXPECT_EQ(table.first->battle_controller()->local_player(), 0);
  EXPECT_EQ(table.second->battle_controller()->local_player(), 1);
  EXPECT_TRUE(SameSnapshot(table.first->battle_controller()->snapshot(),
                           table.second->battle_controller()->snapshot()));
  EXPECT_EQ(table.first_view.snapshot_count, 1);
  EXPECT_TRUE(table.first_view.SequencesAreContiguous());
  EXPECT_TRUE(table.first_view.sequences == table.second_view.sequences);
  EXPECT_TRUE(table.Logged("战斗开始"));
}

TEST(Server_CommandsFromBothSeatsReachBoth) {
  Table table;
  table.EnterBattle();
  ClientBattleController* first = table.first->battle_controller();
  ClientBattleController* second = table.second->battle_controller();

  first->Submit(
      Command::PlayCard(0, HandIndexIn(first->snapshot(), 0, "heavy14"), 0));
  table.Pump();
  EXPECT_EQ(second->snapshot().enemies[0].hp, 26);
  EXPECT_EQ(second->snapshot().players[0].energy, 1);

  second->Submit(
      Command::PlayCard(1, HandIndexIn(second->snapshot(), 1, "strike6"), 0));
  table.Pump();
  EXPECT_EQ(first->snapshot().enemies[0].hp, 20);
  EXPECT_EQ(first->snapshot().players[1].energy, 2);

  EXPECT_TRUE(SameSnapshot(first->snapshot(), second->snapshot()));
  EXPECT_EQ(table.first_view.snapshot_count, 3);
  EXPECT_TRUE(table.first_view.SequencesAreContiguous());
  EXPECT_TRUE(table.first_view.sequences == table.second_view.sequences);
}

TEST(Server_PlayerCannotActForTheOtherSeat) {
  Table table;
  table.EnterBattle();
  ClientBattleController* second = table.second->battle_controller();
  // 2 号位的人在命令里谎称自己是 0 号玩家：服务器按连接所在的位置执行，
  // 花掉的是他自己的能量和手牌。
  second->Submit(
      Command::PlayCard(0, HandIndexIn(second->snapshot(), 1, "strike6"), 0));
  table.Pump();
  const BattleSnapshot& state = table.first->battle_controller()->snapshot();
  EXPECT_EQ(state.enemies[0].hp, 34);
  EXPECT_EQ(state.players[0].energy, 3);
  EXPECT_EQ(state.players[0].hand.size(), 5u);
  EXPECT_EQ(state.players[1].energy, 2);
  EXPECT_EQ(state.players[1].hand.size(), 4u);
}

TEST(Server_RejectionGoesOnlyToTheSender) {
  Table table;
  table.EnterBattle();
  ClientBattleController* second = table.second->battle_controller();
  second->Submit(Command::PlayCard(1, 99, 0));  // 手里没有这张牌
  table.Pump();
  EXPECT_EQ(table.second_view.rejections.size(), 1u);
  EXPECT_TRUE(table.first_view.rejections.empty());
  // 被拒绝的命令不产生新的快照。
  EXPECT_EQ(table.first_view.snapshot_count, 1);
  EXPECT_EQ(table.second_view.snapshot_count, 1);
}

TEST(Server_TurnPassesWhenBothSeatsEndTurn) {
  Table table;
  table.EnterBattle();
  table.first->battle_controller()->Submit(Command::EndTurn(0));
  table.Pump();
  EXPECT_EQ(table.second->battle_controller()->snapshot().turn_number, 1);
  table.second->battle_controller()->Submit(Command::EndTurn(1));
  table.Pump();
  // 敌人行动完，进入第二回合，两个人都看到了。
  EXPECT_EQ(table.first->battle_controller()->snapshot().turn_number, 2);
  EXPECT_EQ(table.second->battle_controller()->snapshot().turn_number, 2);
  EXPECT_TRUE(SameSnapshot(table.first->battle_controller()->snapshot(),
                           table.second->battle_controller()->snapshot()));
}

// 两人各打一张 6 点伤害的牌，打倒 12 点生命的敌人。
void WinQuickBattle(Table* table) {
  ClientBattleController* first = table->first->battle_controller();
  first->Submit(
      Command::PlayCard(0, HandIndexIn(first->snapshot(), 0, "strike6"), 0));
  table->Pump();
  ClientBattleController* second = table->second->battle_controller();
  second->Submit(
      Command::PlayCard(1, HandIndexIn(second->snapshot(), 1, "strike6"), 0));
  table->Pump();
}

TEST(Server_ReturnToLobbyOnlyAfterTheBattleIsOver) {
  Table table(12);
  table.EnterBattle();
  // 还没打完：谁请求都不行。
  table.second->RequestReturnToLobby();
  table.Pump();
  EXPECT_TRUE(table.in_battle());
  EXPECT_EQ(table.first->state(), SessionState::kInBattle);

  WinQuickBattle(&table);
  EXPECT_EQ(table.first->battle_controller()->snapshot().phase,
            BattlePhase::kVictory);
  EXPECT_TRUE(table.in_battle());  // 结算画面还开着
  EXPECT_TRUE(table.Logged("战斗结束：胜利"));

  // 打完之后，任意一个人（这里是 2 号位）都能带两人回房间。
  table.second->RequestReturnToLobby();
  table.Pump();
  EXPECT_FALSE(table.in_battle());
  EXPECT_EQ(table.first->state(), SessionState::kLobby);
  EXPECT_EQ(table.second->state(), SessionState::kLobby);
  EXPECT_TRUE(table.first->battle_controller() == nullptr);
  // 角色还在，准备要重新点。
  EXPECT_EQ(table.first->lobby().slots[0].character_id, std::string("striker"));
  EXPECT_FALSE(table.first->lobby().slots[0].ready);
  EXPECT_FALSE(table.first->lobby().slots[1].ready);
}

TEST(Server_SecondBattleStartsFresh) {
  Table table(12);
  table.EnterBattle();
  WinQuickBattle(&table);
  table.first->RequestReturnToLobby();
  table.Pump();

  table.first->SetReady(true);
  table.second->SetReady(true);
  table.Pump();
  EXPECT_TRUE(table.in_battle());
  const BattleSnapshot& state = table.second->battle_controller()->snapshot();
  EXPECT_EQ(state.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(state.enemies[0].hp, 12);
  EXPECT_EQ(state.turn_number, 1);
}

// ---------- 掉线 ----------

TEST(Server_LeavingTheLobbyMovesTheOtherUp) {
  Table table;
  table.first->SelectCharacter("striker");
  table.second->SelectCharacter("poisoner");
  table.Pump();
  table.second->SetReady(true);
  table.Pump();

  table.first.reset();  // 1 号位的人关掉了游戏
  table.Pump();
  EXPECT_EQ(table.server->player_count(), 1);
  // 留下的人挪到 1 号位，选好的角色跟着走，准备取消。
  EXPECT_EQ(table.second->seat(), 0);
  EXPECT_TRUE(table.second->lobby().slots[0].connected);
  EXPECT_EQ(table.second->lobby().slots[0].character_id,
            std::string("poisoner"));
  EXPECT_FALSE(table.second->lobby().slots[0].ready);
  EXPECT_FALSE(table.second->lobby().slots[1].connected);

  // 新来的人坐到他后面。
  ClientSession newcomer(table.listener->Connect(), kCode);
  for (int i = 0; i < 3; ++i) {
    table.server->Update();
    newcomer.Update();
    table.second->Update();
  }
  EXPECT_EQ(newcomer.seat(), 1);
  EXPECT_EQ(newcomer.state(), SessionState::kLobby);
  EXPECT_TRUE(table.second->lobby().slots[1].connected);
  EXPECT_TRUE(table.second->lobby().notice.empty());
}

TEST(Server_DisconnectInBattleLeavesTheOtherFighting) {
  Table table;
  table.EnterBattle();
  EXPECT_TRUE(table.in_battle());

  table.second.reset();  // 2 号位掉线
  table.Pump();
  // 留下的人没有被踢回房间：对方的角色倒下，他接着打。
  EXPECT_TRUE(table.in_battle());
  EXPECT_EQ(table.server->player_count(), 1);
  EXPECT_EQ(table.first->state(), SessionState::kInBattle);
  const BattleSnapshot& state = table.first->battle_controller()->snapshot();
  EXPECT_FALSE(state.players[1].alive);
  EXPECT_EQ(state.phase, BattlePhase::kPlayerTurn);
  EXPECT_TRUE(table.first_view.SequencesAreContiguous());
  EXPECT_TRUE(table.Logged("断开了连接"));

  // 战斗中途别人进不来，哪怕报的是同一个房间号。
  table.second.reset(new ClientSession(table.listener->Connect(), kCode));
  table.Pump();
  EXPECT_EQ(table.second->state(), SessionState::kDisconnected);
  EXPECT_TRUE(table.second->refusal().find("战斗") != std::string::npos);

  // 一个人打到输（每回合挨 4 点），之后可以带自己回房间，队友再连上来。
  for (int turn = 0;
       turn < 20 && state.phase == BattlePhase::kPlayerTurn; ++turn) {
    table.first->battle_controller()->Submit(Command::EndTurn(0));
    table.Pump();
  }
  EXPECT_EQ(state.phase, BattlePhase::kDefeat);
  table.first->RequestReturnToLobby();
  table.Pump();
  EXPECT_EQ(table.first->state(), SessionState::kLobby);
  EXPECT_FALSE(table.first->lobby().slots[1].connected);

  table.second.reset(new ClientSession(table.listener->Connect(), kCode));
  table.Pump();
  EXPECT_EQ(table.second->seat(), 1);
  table.second->SelectCharacter("poisoner");
  table.Pump();
  table.first->SetReady(true);
  table.second->SetReady(true);
  table.Pump();
  EXPECT_TRUE(table.in_battle());
  EXPECT_EQ(table.first->state(), SessionState::kInBattle);
}

TEST(Server_EmptyRoomIsClosedAndItsCodeCanBeReused) {
  Table table(12);
  table.EnterBattle();
  WinQuickBattle(&table);
  table.first.reset();
  table.second.reset();
  table.Pump();
  EXPECT_EQ(table.server->player_count(), 0);
  EXPECT_EQ(table.server->room_count(), 0u);
  EXPECT_TRUE(table.room() == nullptr);
  EXPECT_TRUE(table.Logged("房间 1234 没有人了"));

  table.first.reset(new ClientSession(table.listener->Connect(), kCode));
  table.Pump();
  table.second.reset(new ClientSession(table.listener->Connect(), kCode));
  table.Pump();
  EXPECT_EQ(table.first->seat(), 0);
  EXPECT_EQ(table.second->seat(), 1);
  // 上一桌人选的角色不会留给新来的人。
  EXPECT_TRUE(table.first->lobby().slots[0].character_id.empty());
  EXPECT_TRUE(table.first->lobby().slots[1].character_id.empty());
  table.EnterBattle();
  EXPECT_TRUE(table.in_battle());
}

// ---------- 多个房间 ----------

TEST(Rooms_NoCodeOpensANewRoomAndTellsItsCode) {
  BareServer bare;
  ClientSession host_like(bare.listener->Connect());
  bare.Pump({&host_like});
  EXPECT_EQ(host_like.state(), SessionState::kLobby);
  // 服务器挑的房间号：四位数字，写在 kWelcome 里。
  const std::string code = host_like.room_code();
  EXPECT_EQ(code.size(), static_cast<std::size_t>(kRoomCodeLength));
  EXPECT_TRUE(IsValidRoomCode(code));
  EXPECT_TRUE(bare.server->FindRoom(code) != nullptr);

  // 朋友拿着这个号进同一间。
  ClientSession friend_game(bare.listener->Connect(), code);
  bare.Pump({&host_like, &friend_game});
  EXPECT_EQ(friend_game.seat(), 1);
  EXPECT_EQ(friend_game.room_code(), code);
  EXPECT_EQ(bare.server->room_count(), 1u);
  EXPECT_EQ(host_like.lobby().ConnectedCount(), 2);
}

TEST(Rooms_JoinOnlyEntersARoomThatIsOpen) {
  BareServer bare;
  ClientSession host_like(bare.listener->Connect());
  bare.Pump({&host_like});
  const std::string code = host_like.room_code();

  // 「加入房间」：带着「只加入」的标记，房间开着就进得去。
  ClientSession friend_game(bare.listener->Connect(), code, true);
  bare.Pump({&host_like, &friend_game});
  EXPECT_EQ(friend_game.state(), SessionState::kLobby);
  EXPECT_EQ(friend_game.seat(), 1);
  EXPECT_EQ(friend_game.room_code(), code);
  EXPECT_TRUE(friend_game.refusal().empty());
  EXPECT_EQ(bare.server->room_count(), 1u);
}

TEST(Rooms_JoinOnlyWithAWrongCodeIsTurnedAway) {
  BareServer bare;
  ClientSession host_like(bare.listener->Connect(), "1234");
  bare.Pump({&host_like});

  // 房间号输错了：告诉他没有这一间，不悄悄新开一间让他一个人等。
  ClientSession lost(bare.listener->Connect(), "4321", true);
  bare.Pump({&host_like, &lost});
  EXPECT_EQ(lost.state(), SessionState::kDisconnected);
  EXPECT_TRUE(lost.refusal().find("没有这个房间") != std::string::npos);
  EXPECT_EQ(bare.server->room_count(), 1u);
  EXPECT_TRUE(bare.server->FindRoom("4321") == nullptr);
  EXPECT_EQ(host_like.lobby().ConnectedCount(), 1);

  // 不带标记的还是老规矩：没有这一间就开出来。
  ClientSession opener(bare.listener->Connect(), "4321");
  bare.Pump({&host_like, &opener});
  EXPECT_EQ(opener.state(), SessionState::kLobby);
  EXPECT_TRUE(bare.server->FindRoom("4321") != nullptr);
}

TEST(Rooms_EveryoneWithoutACodeGetsTheirOwnRoom) {
  BareServer bare;
  ClientSession a(bare.listener->Connect());
  ClientSession b(bare.listener->Connect());
  ClientSession c(bare.listener->Connect());
  bare.Pump({&a, &b, &c});
  EXPECT_EQ(bare.server->room_count(), 3u);
  EXPECT_TRUE(a.room_code() != b.room_code());
  EXPECT_TRUE(b.room_code() != c.room_code());
  EXPECT_TRUE(a.room_code() != c.room_code());
  for (const ClientSession* client : {&a, &b, &c}) {
    EXPECT_EQ(client->seat(), 0);
    EXPECT_EQ(client->lobby().ConnectedCount(), 1);
  }
}

TEST(Rooms_DifferentCodesAreDifferentRooms) {
  BareServer bare;
  ClientSession a1(bare.listener->Connect(), "1111");
  ClientSession b1(bare.listener->Connect(), "2222");
  bare.Pump({&a1, &b1});
  ClientSession a2(bare.listener->Connect(), "1111");
  ClientSession b2(bare.listener->Connect(), "2222");
  bare.Pump({&a1, &b1, &a2, &b2});
  EXPECT_EQ(bare.server->room_count(), 2u);
  const std::vector<std::string> codes = bare.server->room_codes();
  EXPECT_EQ(codes.size(), 2u);
  if (codes.size() == 2) {
    EXPECT_EQ(codes[0], std::string("1111"));
    EXPECT_EQ(codes[1], std::string("2222"));
  }
  // 一间里的动静不会传到另一间。
  a1.SelectCharacter("striker");
  a1.SelectEncounter("pair");
  bare.Pump({&a1, &b1, &a2, &b2});
  EXPECT_EQ(a2.lobby().slots[0].character_id, std::string("striker"));
  EXPECT_EQ(a2.lobby().encounter_id, std::string("pair"));
  EXPECT_TRUE(b2.lobby().slots[0].character_id.empty());
  EXPECT_EQ(b2.lobby().encounter_id, std::string("boss"));
}

TEST(Rooms_TwoBattlesRunSideBySide) {
  BareServer bare;
  ClientSession a1(bare.listener->Connect(), "1111");
  ClientSession b1(bare.listener->Connect(), "2222");
  bare.Pump({&a1, &b1});
  ClientSession a2(bare.listener->Connect(), "1111");
  ClientSession b2(bare.listener->Connect(), "2222");
  const auto pump = [&] { bare.Pump({&a1, &b1, &a2, &b2}); };
  pump();
  for (ClientSession* client : {&a1, &a2, &b1, &b2}) {
    client->SelectCharacter("striker");
  }
  pump();
  for (ClientSession* client : {&a1, &a2, &b1, &b2}) {
    client->SetReady(true);
  }
  pump();
  EXPECT_TRUE(bare.server->FindRoom("1111")->in_battle());
  EXPECT_TRUE(bare.server->FindRoom("2222")->in_battle());

  // 1111 房间里打一张牌：只有这一间的敌人掉血。
  ClientBattleController* a = a1.battle_controller();
  a->Submit(Command::PlayCard(0, HandIndexIn(a->snapshot(), 0, "heavy14"), 0));
  pump();
  EXPECT_EQ(a2.battle_controller()->snapshot().enemies[0].hp, 26);
  EXPECT_EQ(b1.battle_controller()->snapshot().enemies[0].hp, 40);
  EXPECT_EQ(b2.battle_controller()->snapshot().enemies[0].hp, 40);
}

TEST(Rooms_OneRoomClosingLeavesTheOthersAlone) {
  BareServer bare;
  ClientSession stay(bare.listener->Connect(), "2222");
  std::unique_ptr<ClientSession> leave(
      new ClientSession(bare.listener->Connect(), "1111"));
  bare.Pump({&stay, leave.get()});
  EXPECT_EQ(bare.server->room_count(), 2u);
  leave.reset();
  bare.Pump({&stay});
  EXPECT_EQ(bare.server->room_count(), 1u);
  EXPECT_TRUE(bare.server->FindRoom("1111") == nullptr);
  EXPECT_EQ(stay.state(), SessionState::kLobby);
}

TEST(Rooms_ServerStopsOpeningRoomsAtTheLimit) {
  BareServer bare;
  std::vector<std::unique_ptr<ClientSession>> clients;
  // 握手队列有上限，所以一小批一小批地连。
  while (clients.size() < RoomServer::kMaxRooms) {
    for (int i = 0; i < 8 && clients.size() < RoomServer::kMaxRooms; ++i) {
      clients.emplace_back(new ClientSession(bare.listener->Connect()));
    }
    bare.server->Update();
  }
  bare.server->Update();
  EXPECT_EQ(bare.server->room_count(), RoomServer::kMaxRooms);

  ClientSession extra(bare.listener->Connect());
  bare.Pump({&extra});
  EXPECT_EQ(extra.state(), SessionState::kDisconnected);
  EXPECT_TRUE(extra.refusal().find("开满") != std::string::npos);
  EXPECT_EQ(bare.server->room_count(), RoomServer::kMaxRooms);

  // 进已经开着的房间不受这个上限影响。
  clients[0]->Update();
  ClientSession guest(bare.listener->Connect(), clients[0]->room_code());
  bare.Pump({&guest});
  EXPECT_EQ(guest.state(), SessionState::kLobby);
  EXPECT_EQ(guest.seat(), 1);
}

// ---------- 三到四个人 ----------

TEST(Rooms_FourPlayersOnTheServer) {
  BareServer bare;
  std::vector<std::unique_ptr<ClientSession>> clients;
  std::vector<std::unique_ptr<RecordingObserver>> views;
  const auto pump = [&] {
    for (int i = 0; i < 4; ++i) {
      bare.server->Update();
      for (std::unique_ptr<ClientSession>& client : clients) {
        if (client != nullptr) {
          client->Update();
        }
      }
    }
  };
  for (int i = 0; i < 4; ++i) {
    clients.emplace_back(new ClientSession(bare.listener->Connect(), kCode));
    views.emplace_back(new RecordingObserver());
    clients.back()->set_battle_observer(views.back().get());
    pump();
  }
  for (int i = 0; i < 4; ++i) {
    EXPECT_EQ(clients[static_cast<std::size_t>(i)]->seat(), i);
    clients[static_cast<std::size_t>(i)]->SelectCharacter(
        i % 2 == 0 ? "striker" : "poisoner");
  }
  pump();
  for (std::unique_ptr<ClientSession>& client : clients) {
    client->SetReady(true);
  }
  pump();
  const Room* room = bare.server->FindRoom(kCode);
  EXPECT_TRUE(room != nullptr && room->in_battle());
  EXPECT_EQ(room->snapshot().players.size(), 4u);
  for (std::size_t i = 0; i < 4; ++i) {
    EXPECT_EQ(clients[i]->battle_controller()->local_player(),
              static_cast<int>(i));
    EXPECT_TRUE(SameSnapshot(clients[i]->battle_controller()->snapshot(),
                             room->snapshot()));
    EXPECT_TRUE(views[i]->sequences == views[0]->sequences);
  }

  // 2 号位（编号 1）中途掉线：角色倒下，三个人接着打，位置不动。
  clients[1].reset();
  pump();
  EXPECT_TRUE(room->in_battle());
  EXPECT_FALSE(room->snapshot().players[1].alive);
  EXPECT_EQ(clients[3]->seat(), 3);
  for (std::size_t i : {std::size_t{0}, std::size_t{2}, std::size_t{3}}) {
    clients[i]->battle_controller()->Submit(
        Command::EndTurn(static_cast<int>(i)));
  }
  pump();
  EXPECT_EQ(room->snapshot().turn_number, 2);
  EXPECT_EQ(room->snapshot().players[3].hp, 46);
}

// ---------- 界面用的统一封装 ----------

TEST(Server_OnlineSessionReportsSeatAndPermissions) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  RoomServer server(std::move(owned), CoopFactory(12), {"boss", "pair"}, kSeed);
  auto first = OnlineSession::CreateGuest(listener->Connect());
  const auto pump = [&](OnlineSession* other) {
    for (int i = 0; i < 4; ++i) {
      server.Update();
      first->Update();
      if (other != nullptr) {
        other->Update();
      }
    }
  };
  pump(nullptr);
  // 第一个人没填房间号，服务器给了一个；第二个人拿着它进来。
  EXPECT_TRUE(IsValidRoomCode(first->room_code()));
  EXPECT_FALSE(first->room_code().empty());
  auto second =
      OnlineSession::CreateGuest(listener->Connect(), first->room_code());
  pump(second.get());
  EXPECT_EQ(second->room_code(), first->room_code());
  EXPECT_TRUE(second->refusal().empty());

  EXPECT_FALSE(first->is_host());
  EXPECT_TRUE(first->is_dedicated());
  EXPECT_EQ(first->local_slot(), 0);
  EXPECT_EQ(second->local_slot(), 1);
  // 连着独立服务器时两个人都能换对手、都能带大家回房间。
  EXPECT_TRUE(first->can_choose_encounter());
  EXPECT_TRUE(second->can_return_to_lobby());

  second->SelectEncounter("pair");
  pump(second.get());
  EXPECT_EQ(first->lobby().encounter_id, std::string("pair"));

  first->SelectCharacter("striker");
  second->SelectCharacter("poisoner");
  pump(second.get());
  first->SetReady(true);
  second->SetReady(true);
  pump(second.get());
  EXPECT_EQ(first->state(), SessionState::kInBattle);
  EXPECT_EQ(first->battle_controller()->local_player(), 0);
  EXPECT_EQ(second->battle_controller()->local_player(), 1);

  BattleController* a = first->battle_controller();
  a->Submit(Command::PlayCard(0, HandIndexIn(a->snapshot(), 0, "strike6"), 0));
  pump(second.get());
  BattleController* b = second->battle_controller();
  b->Submit(Command::PlayCard(1, HandIndexIn(b->snapshot(), 1, "strike6"), 0));
  pump(second.get());
  EXPECT_EQ(first->battle_controller()->snapshot().phase,
            BattlePhase::kVictory);

  second->ReturnToLobby();
  pump(second.get());
  EXPECT_EQ(first->state(), SessionState::kLobby);
  EXPECT_EQ(second->state(), SessionState::kLobby);
}

}  // namespace
