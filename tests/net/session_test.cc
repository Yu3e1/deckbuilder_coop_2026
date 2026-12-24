// 房间流程和战斗同步的测试，使用内存通道，不经过真实网络。
#include "core/content/game_content.h"
#include "net/net_test_support.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

// 一个房主会话和一个客机会话，用内存通道连在一起。
struct HostedRoom {
  explicit HostedRoom(int enemy_hp = 40) : HostedRoom(CoopFactory(enemy_hp)) {}

  explicit HostedRoom(Room::BattleFactory factory) {
    auto owned_listener =
        std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned_listener.get();
    host.reset(
        new HostSession(std::move(owned_listener), std::move(factory)));
    client.reset(new ClientSession(listener->Connect()));
    host->set_battle_observer(&host_view);
    client->set_battle_observer(&client_view);
    Pump();
  }

  // 让双方把手头的消息都处理完。内存通道没有延迟，来回几次就稳定了。
  void Pump() {
    for (int i = 0; i < 4; ++i) {
      host->Update();
      client->Update();
    }
  }

  // 双方选角色并准备，进入战斗。
  void EnterBattle() {
    host->SelectCharacter("striker");
    client->SelectCharacter("poisoner");
    Pump();
    host->SetReady(true);
    client->SetReady(true);
    Pump();
  }

  LoopbackListener* listener = nullptr;
  std::unique_ptr<HostSession> host;
  std::unique_ptr<ClientSession> client;
  RecordingObserver host_view;
  RecordingObserver client_view;
};

// ---------- 房间 ----------

TEST(Lobby_GuestJoinsAndBothSeeSameState) {
  HostedRoom room;
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_EQ(room.client->state(), SessionState::kLobby);
  EXPECT_TRUE(room.client->lobby().slots[0].connected);
  EXPECT_TRUE(room.client->lobby().slots[1].connected);
  EXPECT_FALSE(room.client->lobby().EveryoneReady());
}

TEST(Lobby_HostWaitsBeforeAnyoneJoins) {
  HostSession host(std::unique_ptr<ChannelListener>(new LoopbackListener()),
                   CoopFactory());
  host.SelectCharacter("striker");
  host.SetReady(true);
  host.Update();
  EXPECT_EQ(host.state(), SessionState::kWaitingForGuest);
  EXPECT_TRUE(host.battle_controller() == nullptr);
}

TEST(Lobby_SelectionAndReadyAreSynced) {
  HostedRoom room;
  room.host->SelectCharacter("striker");
  room.client->SelectCharacter("poisoner");
  room.Pump();
  EXPECT_EQ(room.client->lobby().slots[0].character_id, std::string("striker"));
  EXPECT_EQ(room.host->lobby().slots[1].character_id, std::string("poisoner"));

  room.client->SetReady(true);
  room.Pump();
  EXPECT_TRUE(room.host->lobby().slots[1].ready);
  EXPECT_EQ(room.host->state(), SessionState::kLobby);  // 房主还没准备

  // 换角色会取消准备。
  room.client->SelectCharacter("striker");
  room.Pump();
  EXPECT_FALSE(room.host->lobby().slots[1].ready);
}

TEST(Lobby_CannotReadyWithoutCharacter) {
  HostedRoom room;
  room.host->SetReady(true);
  room.client->SetReady(true);
  room.Pump();
  EXPECT_FALSE(room.host->lobby().slots[0].ready);
  EXPECT_FALSE(room.host->lobby().slots[1].ready);
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
}

TEST(Lobby_BattleStartsWhenBothReady) {
  HostedRoom room;
  room.EnterBattle();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.client->state(), SessionState::kInBattle);
  EXPECT_TRUE(room.host->battle_controller() != nullptr);
  EXPECT_TRUE(room.client->battle_controller() != nullptr);
  EXPECT_EQ(room.host->battle_controller()->local_player(), 0);
  EXPECT_EQ(room.client->battle_controller()->local_player(), 1);
  // 双方界面都收到了开场事件和首个快照，而且内容相同。
  EXPECT_EQ(room.host_view.snapshot_count, 1);
  EXPECT_EQ(room.client_view.snapshot_count, 1);
  EXPECT_FALSE(room.client_view.sequences.empty());
  EXPECT_TRUE(room.client_view.sequences == room.host_view.sequences);
  EXPECT_TRUE(SameSnapshot(room.host_view.last_snapshot,
                           room.client_view.last_snapshot));
  EXPECT_EQ(room.client_view.last_snapshot.players[1].hand.size(), 5u);
}

TEST(Lobby_UnknownCharacterDoesNotStartBattle) {
  HostedRoom room;
  room.host->SelectCharacter("striker");
  room.client->SelectCharacter("no_such_character");
  room.Pump();
  room.host->SetReady(true);
  room.client->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_FALSE(room.host->last_error().empty());
  // 双方的准备都被取消，客机也看到了。
  EXPECT_FALSE(room.client->lobby().slots[0].ready);
  EXPECT_FALSE(room.client->lobby().slots[1].ready);
}

TEST(Lobby_WrongProtocolVersionIsDropped) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  HostSession host(std::move(owned), CoopFactory());
  std::unique_ptr<MessageChannel> stranger = listener->Connect();
  Message hello = Message::Hello();
  hello.protocol_version = kProtocolVersion + 1;
  stranger->Send(hello);
  host.Update();
  EXPECT_EQ(host.state(), SessionState::kWaitingForGuest);
  EXPECT_FALSE(stranger->is_open());
  EXPECT_FALSE(host.lobby().slots[1].connected);
  // 断开之前说明了原因，对面的界面可以显示出来。
  const std::vector<Message> replies = stranger->Receive();
  EXPECT_EQ(replies.size(), 1u);
  if (!replies.empty()) {
    EXPECT_EQ(replies[0].type, MessageType::kRefused);
    EXPECT_FALSE(replies[0].text.empty());
  }
}

TEST(Lobby_MessageBeforeHelloIsDropped) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  HostSession host(std::move(owned), CoopFactory());
  std::unique_ptr<MessageChannel> stranger = listener->Connect();
  stranger->Send(Message::SetReady(true));
  host.Update();
  EXPECT_EQ(host.state(), SessionState::kWaitingForGuest);
  EXPECT_FALSE(stranger->is_open());
}

TEST(Lobby_FifthPlayerIsTurnedAwayWithAReason) {
  HostedRoom room;
  ClientSession third(room.listener->Connect());
  ClientSession fourth(room.listener->Connect());
  ClientSession fifth(room.listener->Connect());
  for (int i = 0; i < 4; ++i) {
    room.Pump();
    third.Update();
    fourth.Update();
    fifth.Update();
  }
  // 房间一共四个位置：第三、第四个人进得来，第五个人被请走。
  EXPECT_EQ(third.state(), SessionState::kLobby);
  EXPECT_EQ(third.seat(), 2);
  EXPECT_EQ(fourth.state(), SessionState::kLobby);
  EXPECT_EQ(fourth.seat(), 3);
  EXPECT_EQ(room.host->lobby().ConnectedCount(), 4);
  EXPECT_EQ(fifth.state(), SessionState::kDisconnected);
  EXPECT_FALSE(fifth.refusal().empty());
  // 已经在房间里的人不受影响。
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_EQ(room.client->state(), SessionState::kLobby);
  EXPECT_TRUE(room.client->refusal().empty());
}

TEST(Lobby_GuestLearnsItsSeatFromTheHost) {
  HostedRoom room;
  // 房主开的房间：客机坐 1 号位，对面不是独立服务器。
  EXPECT_EQ(room.client->seat(), 1);
  EXPECT_FALSE(room.client->dedicated());
}

TEST(Lobby_HostChoosesEncounterAndGuestSeesIt) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  std::string seen_encounter;
  HostSession host(std::move(owned), CoopFactory(40, &seen_encounter), "boss");
  ClientSession client(listener->Connect());
  const auto pump = [&] {
    for (int i = 0; i < 4; ++i) {
      host.Update();
      client.Update();
    }
  };
  pump();
  EXPECT_EQ(client.lobby().encounter_id, std::string("boss"));

  host.SelectCharacter("striker");
  client.SelectCharacter("poisoner");
  pump();
  client.SetReady(true);
  pump();
  host.SelectEncounter("abyss");
  pump();
  EXPECT_EQ(client.lobby().encounter_id, std::string("abyss"));
  EXPECT_FALSE(client.lobby().slots[1].ready);  // 对手换了，要重新准备

  host.SetReady(true);
  client.SetReady(true);
  pump();
  EXPECT_EQ(host.state(), SessionState::kInBattle);
  EXPECT_EQ(seen_encounter, std::string("abyss"));
}

TEST(Lobby_GuestCannotOverrideTheHost) {
  HostedRoom room;
  room.EnterBattle();
  // 房主开的房间里，客机发来的「换对手」「返回房间」请求不被采纳。
  room.client->RequestReturnToLobby();
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.client->state(), SessionState::kInBattle);

  HostedRoom lobby;
  lobby.host->SelectEncounter("pair");
  lobby.Pump();
  lobby.client->SelectEncounter("abyss");
  lobby.Pump();
  EXPECT_EQ(lobby.host->lobby().encounter_id, std::string("pair"));
}

TEST(Lobby_StartFailureIsShownToTheGuestToo) {
  HostedRoom room;
  room.host->SelectCharacter("striker");
  room.client->SelectCharacter("no_such_character");
  room.Pump();
  room.host->SetReady(true);
  room.client->SetReady(true);
  room.Pump();
  EXPECT_FALSE(room.client->lobby().notice.empty());
  EXPECT_TRUE(room.client->lobby().notice == room.host->lobby().notice);
}

// ---------- 战斗同步 ----------

TEST(Sync_GuestCommandIsExecutedOnHostAndSeenByBoth) {
  HostedRoom room;
  room.EnterBattle();
  ClientBattleController* client = room.client->battle_controller();
  const int index = HandIndexIn(client->snapshot(), 1, "strike6");
  client->Submit(Command::PlayCard(1, index, 0));
  room.Pump();

  const BattleSnapshot& host_state = room.host->battle_controller()->snapshot();
  EXPECT_EQ(host_state.enemies[0].hp, 34);
  EXPECT_EQ(host_state.players[1].energy, 2);
  EXPECT_EQ(host_state.players[0].energy, 3);
  EXPECT_TRUE(SameSnapshot(host_state, client->snapshot()));
  EXPECT_EQ(room.client_view.snapshot_count, 2);
  EXPECT_TRUE(room.client_view.SequencesAreContiguous());
  EXPECT_TRUE(room.host_view.SequencesAreContiguous());
  EXPECT_TRUE(room.client_view.sequences == room.host_view.sequences);
}

TEST(Sync_HostCommandIsSeenByGuest) {
  HostedRoom room;
  room.EnterBattle();
  HostBattleController* host = room.host->battle_controller();
  host->Submit(
      Command::PlayCard(0, HandIndexIn(host->snapshot(), 0, "heavy14"), 0));
  room.Pump();
  EXPECT_EQ(room.client->battle_controller()->snapshot().enemies[0].hp, 26);
  EXPECT_EQ(room.client->battle_controller()->snapshot().players[0].energy, 1);
}

TEST(Sync_RejectionGoesOnlyToTheSender) {
  HostedRoom room;
  room.EnterBattle();
  const int host_snapshots = room.host_view.snapshot_count;
  const int client_snapshots = room.client_view.snapshot_count;

  // 客机的非法命令：只有客机收到拒绝。
  // 按牌名找下标：洗牌结果随标准库实现而不同，不能假定 0 号是攻击牌。
  const int guest_strike =
      HandIndexIn(room.client->battle_controller()->snapshot(), 1, "strike6");
  room.client->battle_controller()->Submit(
      Command::PlayCard(1, guest_strike, 9));
  room.Pump();
  EXPECT_EQ(room.client_view.rejections.size(), 1u);
  if (room.client_view.rejections.empty()) {
    return;
  }
  EXPECT_EQ(room.client_view.rejections[0], RejectReason::kInvalidTarget);
  EXPECT_TRUE(room.host_view.rejections.empty());

  // 房主的非法命令：只有房主收到拒绝。
  room.host->battle_controller()->Submit(Command::PlayCard(0, 99, 0));
  room.Pump();
  EXPECT_EQ(room.host_view.rejections.size(), 1u);
  if (room.host_view.rejections.empty()) {
    return;
  }
  EXPECT_EQ(room.host_view.rejections[0], RejectReason::kCardNotInHand);
  EXPECT_EQ(room.client_view.rejections.size(), 1u);

  // 被拒绝的命令不产生新的事件和快照。
  EXPECT_EQ(room.host_view.snapshot_count, host_snapshots);
  EXPECT_EQ(room.client_view.snapshot_count, client_snapshots);
  EXPECT_EQ(room.host->battle_controller()->snapshot().enemies[0].hp, 40);
}

TEST(Sync_AssistSealAndResolutionReachBothPlayersOnce) {
  HostedRoom room([](const std::vector<std::string>&, const std::string&) {
    PlayerSetup host;
    host.character_id = "inkguard";
    host.deck_ids = {"paper_press"};
    PlayerSetup guest;
    guest.character_id = "blightscribe";
    guest.deck_ids = {"needle"};
    return GameContent::Instance().CreateBattle({host, guest}, {"paper_wraith"}, 7);
  });
  room.EnterBattle();
  auto* host = room.host->battle_controller();
  auto* guest = room.client->battle_controller();
  host->Submit(Command::PassCard(0, 0));
  room.Pump();
  EXPECT_TRUE(SameSnapshot(host->snapshot(), guest->snapshot()));
  EXPECT_EQ(guest->snapshot().players[1].hand.back().passed_by, 0);
  EXPECT_EQ(guest->snapshot().players[0].pass_skill, "护墨");
  guest->Submit(Command::PlayCard(1, 1));
  room.Pump();
  EXPECT_TRUE(SameSnapshot(host->snapshot(), guest->snapshot()));
  EXPECT_TRUE(guest->snapshot().players[1].assist_used);
  EXPECT_EQ(guest->snapshot().players[1].block, 8);
  EXPECT_TRUE(room.client_view.sequences == room.host_view.sequences);
  EXPECT_TRUE(room.client_view.SequencesAreContiguous());
}

TEST(Sync_PassedCardMovesBetweenTheTwoScreens) {
  HostedRoom room;
  room.EnterBattle();
  ClientBattleController* client = room.client->battle_controller();
  HostBattleController* host = room.host->battle_controller();
  // 客机把「护友」递给房主。
  client->Submit(
      Command::PassCard(1, HandIndexIn(client->snapshot(), 1, "guard_ally7")));
  room.Pump();
  EXPECT_EQ(host->snapshot().players[0].hand.size(), 6u);
  EXPECT_EQ(host->snapshot().players[1].hand.size(), 4u);
  EXPECT_TRUE(HandIndexIn(host->snapshot(), 0, "guard_ally7") >= 0);
  EXPECT_TRUE(host->snapshot().players[1].passed_card);
  EXPECT_TRUE(SameSnapshot(host->snapshot(), client->snapshot()));
  EXPECT_TRUE(room.client_view.sequences == room.host_view.sequences);

  // 同一回合再递一次：只有客机收到拒绝。
  client->Submit(Command::PassCard(1, 0));
  room.Pump();
  EXPECT_EQ(room.client_view.rejections.size(), 1u);
  if (!room.client_view.rejections.empty()) {
    EXPECT_EQ(room.client_view.rejections[0], RejectReason::kAlreadyPassed);
  }
  EXPECT_TRUE(room.host_view.rejections.empty());

  // 房主可以把收到的牌打出来，也可以递一张回去。
  host->Submit(
      Command::PlayCard(0, HandIndexIn(host->snapshot(), 0, "guard_ally7")));
  host->Submit(
      Command::PassCard(0, HandIndexIn(host->snapshot(), 0, "block5")));
  room.Pump();
  EXPECT_EQ(client->snapshot().players[1].block, 7);
  EXPECT_TRUE(HandIndexIn(client->snapshot(), 1, "block5") >= 0);
  EXPECT_EQ(client->snapshot().players[0].hand.size(), 4u);
  EXPECT_TRUE(SameSnapshot(host->snapshot(), client->snapshot()));
}

TEST(Sync_GuestCannotActAsHost) {
  HostedRoom room;
  room.EnterBattle();
  // 客机谎称自己是 0 号玩家，想替房主打出 2 费的 heavy14。
  const int host_heavy =
      HandIndexIn(room.host->battle_controller()->snapshot(), 0, "heavy14");
  room.client->battle_controller()->Submit(Command::PlayCard(0, host_heavy, 0));
  room.Pump();
  const BattleSnapshot& state = room.host->battle_controller()->snapshot();
  // 命令被当作 1 号玩家的：房主的手牌和能量没有变化。
  EXPECT_EQ(state.players[0].hand.size(), 5u);
  EXPECT_EQ(state.players[0].energy, 3);
  EXPECT_TRUE(HandIndexIn(state, 0, "heavy14") >= 0);
}

TEST(Sync_EnemyActsAfterBothEndTurn) {
  HostedRoom room;
  room.EnterBattle();
  room.host->battle_controller()->Submit(Command::EndTurn(0));
  room.Pump();
  EXPECT_EQ(room.client->battle_controller()->snapshot().turn_number, 1);
  EXPECT_TRUE(
      room.client->battle_controller()->snapshot().players[0].ended_turn);

  room.client->battle_controller()->Submit(Command::EndTurn(1));
  room.Pump();
  const BattleSnapshot& state = room.client->battle_controller()->snapshot();
  EXPECT_EQ(state.turn_number, 2);
  EXPECT_EQ(state.players[0].hp, 46);
  EXPECT_EQ(state.players[1].hp, 46);
  EXPECT_TRUE(SameSnapshot(state, room.host->battle_controller()->snapshot()));
}

TEST(Sync_BothSeeVictory) {
  HostedRoom room(12);  // 敌人只有 12 点生命
  room.EnterBattle();
  HostBattleController* host = room.host->battle_controller();
  ClientBattleController* client = room.client->battle_controller();
  host->Submit(
      Command::PlayCard(0, HandIndexIn(host->snapshot(), 0, "strike6"), 0));
  room.Pump();
  client->Submit(
      Command::PlayCard(1, HandIndexIn(client->snapshot(), 1, "strike6"), 0));
  room.Pump();
  EXPECT_EQ(host->snapshot().phase, BattlePhase::kVictory);
  EXPECT_EQ(client->snapshot().phase, BattlePhase::kVictory);
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);

  // 战斗结束后的命令被拒绝。
  client->Submit(Command::EndTurn(1));
  room.Pump();
  EXPECT_EQ(room.client_view.rejections.size(), 1u);
  if (!room.client_view.rejections.empty()) {
    EXPECT_EQ(room.client_view.rejections.back(), RejectReason::kBattleOver);
  }

  // 返回房间：双方准备清空，可以再开一场。
  room.host->ReturnToLobby();
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  EXPECT_EQ(room.client->state(), SessionState::kLobby);
  EXPECT_TRUE(room.client->battle_controller() == nullptr);
  EXPECT_FALSE(room.client->lobby().slots[0].ready);
  room.host->SetReady(true);
  room.client->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.client->state(), SessionState::kInBattle);
  EXPECT_EQ(room.client->battle_controller()->snapshot().enemies[0].hp, 12);
}

// ---------- 断线 ----------

TEST(Disconnect_InLobbyHostGoesBackToWaiting) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  HostSession host(std::move(owned), CoopFactory());
  std::unique_ptr<MessageChannel> guest = listener->Connect();
  guest->Send(Message::Hello());
  host.SelectCharacter("striker");
  host.Update();
  host.SetReady(true);
  EXPECT_EQ(host.state(), SessionState::kLobby);

  guest->Close();
  host.Update();
  EXPECT_EQ(host.state(), SessionState::kWaitingForGuest);
  EXPECT_FALSE(host.lobby().slots[1].connected);
  EXPECT_FALSE(host.lobby().slots[0].ready);  // 房主的准备也取消

  // 新的客机可以加入。
  std::unique_ptr<MessageChannel> again = listener->Connect();
  again->Send(Message::Hello());
  host.Update();
  EXPECT_EQ(host.state(), SessionState::kLobby);
  EXPECT_TRUE(host.lobby().slots[1].connected);
}

TEST(Disconnect_InBattleHostFightsOnAlone) {
  auto owned = std::unique_ptr<LoopbackListener>(new LoopbackListener());
  LoopbackListener* listener = owned.get();
  HostSession host(std::move(owned), CoopFactory());
  std::unique_ptr<MessageChannel> client_end = listener->Connect();
  MessageChannel* wire = client_end.get();
  ClientSession client(std::move(client_end));
  RecordingObserver host_view;
  host.set_battle_observer(&host_view);
  for (int i = 0; i < 3; ++i) {
    host.Update();
    client.Update();
  }
  host.SelectCharacter("striker");
  client.SelectCharacter("poisoner");
  host.Update();
  host.SetReady(true);
  client.SetReady(true);
  host.Update();
  client.Update();
  EXPECT_EQ(host.state(), SessionState::kInBattle);
  EXPECT_EQ(client.state(), SessionState::kInBattle);

  wire->Close();  // 网线被拔掉
  host.Update();
  client.Update();
  EXPECT_EQ(client.state(), SessionState::kDisconnected);
  // 房主这边战斗没有断：对方的角色倒下，自己接着打。
  EXPECT_EQ(host.state(), SessionState::kInBattle);
  const BattleSnapshot& state = host.battle_controller()->snapshot();
  EXPECT_FALSE(state.players[1].alive);
  EXPECT_TRUE(state.players[0].alive);
  EXPECT_EQ(state.phase, BattlePhase::kPlayerTurn);
  EXPECT_TRUE(host_view.SequencesAreContiguous());

  // 一个人也能把回合过下去；断线的一方再点按钮不能崩溃。
  host.battle_controller()->Submit(Command::EndTurn(0));
  client.battle_controller()->Submit(Command::EndTurn(1));
  host.Update();
  client.Update();
  EXPECT_EQ(host.battle_controller()->snapshot().turn_number, 2);

  // 回到房间：只剩房主一个人，等别人再来。
  host.ReturnToLobby();
  EXPECT_EQ(host.state(), SessionState::kWaitingForGuest);
  EXPECT_FALSE(host.lobby().slots[1].connected);
  EXPECT_TRUE(host.lobby().notice.empty());
}

// ---------- 三到四个人 ----------

// 一个房主加几个客机。
struct BigRoom {
  explicit BigRoom(int guest_count, int enemy_hp = 40) {
    auto owned_listener =
        std::unique_ptr<LoopbackListener>(new LoopbackListener());
    listener = owned_listener.get();
    host.reset(
        new HostSession(std::move(owned_listener), CoopFactory(enemy_hp)));
    host->set_battle_observer(&host_view);
    for (int i = 0; i < guest_count; ++i) {
      AddGuest();
    }
  }

  // 一个个地进：先到的坐前面的位置。
  ClientSession* AddGuest() {
    wires.push_back(nullptr);
    std::unique_ptr<MessageChannel> end = listener->Connect();
    wires.back() = end.get();
    guests.emplace_back(new ClientSession(std::move(end)));
    views.emplace_back(new RecordingObserver());
    guests.back()->set_battle_observer(views.back().get());
    Pump();
    return guests.back().get();
  }

  void Pump() {
    for (int i = 0; i < 4; ++i) {
      host->Update();
      for (std::unique_ptr<ClientSession>& guest : guests) {
        guest->Update();
      }
    }
  }

  // 每个人都选角色并准备。
  void EnterBattle() {
    host->SelectCharacter("striker");
    for (std::unique_ptr<ClientSession>& guest : guests) {
      guest->SelectCharacter("poisoner");
    }
    Pump();
    host->SetReady(true);
    for (std::unique_ptr<ClientSession>& guest : guests) {
      guest->SetReady(true);
    }
    Pump();
  }

  LoopbackListener* listener = nullptr;
  std::unique_ptr<HostSession> host;
  RecordingObserver host_view;
  std::vector<std::unique_ptr<ClientSession>> guests;
  std::vector<std::unique_ptr<RecordingObserver>> views;
  std::vector<MessageChannel*> wires;  // 每个客机那一端的通道，用来拔线
};

TEST(Party_EveryoneSeesTheSameFourSeats) {
  BigRoom room(3);
  EXPECT_EQ(room.host->lobby().ConnectedCount(), 4);
  for (int i = 0; i < 3; ++i) {
    EXPECT_EQ(room.guests[static_cast<std::size_t>(i)]->seat(), i + 1);
    EXPECT_EQ(room.guests[static_cast<std::size_t>(i)]->lobby().ConnectedCount(),
              4);
  }
  room.guests[2]->SelectCharacter("poisoner");
  room.Pump();
  EXPECT_EQ(room.guests[0]->lobby().slots[3].character_id,
            std::string("poisoner"));
}

TEST(Party_BattleWaitsForEveryoneInTheRoom) {
  BigRoom room(2);
  room.host->SelectCharacter("striker");
  room.guests[0]->SelectCharacter("poisoner");
  room.guests[1]->SelectCharacter("striker");
  room.Pump();
  room.host->SetReady(true);
  room.guests[0]->SetReady(true);
  room.Pump();
  // 三个人里两个准备了：还不开始。
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  room.guests[1]->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.guests[1]->state(), SessionState::kInBattle);
  EXPECT_EQ(room.guests[1]->battle_controller()->local_player(), 2);
  EXPECT_EQ(room.host->battle_controller()->snapshot().players.size(), 3u);
  for (std::size_t i = 0; i < 2; ++i) {
    EXPECT_TRUE(room.views[i]->sequences == room.host_view.sequences);
    EXPECT_TRUE(SameSnapshot(room.views[i]->last_snapshot,
                             room.host_view.last_snapshot));
  }
}

TEST(Party_NewcomerClearsEveryonesReady) {
  BigRoom room(1);
  room.host->SelectCharacter("striker");
  room.guests[0]->SelectCharacter("poisoner");
  room.Pump();
  room.host->SetReady(true);
  // 房主已经准备了，这时又进来一个人：准备取消，不会带着新来的人开战。
  ClientSession* late = room.AddGuest();
  EXPECT_FALSE(room.host->lobby().slots[0].ready);
  room.host->SetReady(true);
  room.guests[0]->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kLobby);
  late->SelectCharacter("striker");
  room.Pump();
  late->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
}

TEST(Party_FourPlayersFightTogether) {
  BigRoom room(3, 30);
  room.EnterBattle();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  const BattleSnapshot& start = room.host->battle_controller()->snapshot();
  EXPECT_EQ(start.players.size(), 4u);

  // 四号位出牌，所有人都看到。
  ClientBattleController* last = room.guests[2]->battle_controller();
  EXPECT_EQ(last->local_player(), 3);
  last->Submit(
      Command::PlayCard(3, HandIndexIn(last->snapshot(), 3, "strike6"), 0));
  room.Pump();
  EXPECT_EQ(room.guests[0]->battle_controller()->snapshot().enemies[0].hp, 24);
  EXPECT_EQ(room.host->battle_controller()->snapshot().players[3].energy, 2);

  // 四个人都结束回合，敌人才行动：全体各挨 4 点。
  room.host->battle_controller()->Submit(Command::EndTurn(0));
  for (int i = 0; i < 2; ++i) {
    room.guests[static_cast<std::size_t>(i)]->battle_controller()->Submit(
        Command::EndTurn(i + 1));
  }
  room.Pump();
  EXPECT_EQ(room.host->battle_controller()->snapshot().turn_number, 1);
  last->Submit(Command::EndTurn(3));
  room.Pump();
  const BattleSnapshot& state = room.host->battle_controller()->snapshot();
  EXPECT_EQ(state.turn_number, 2);
  for (std::size_t i = 0; i < 4; ++i) {
    EXPECT_EQ(state.players[i].hp, 46);
  }
  for (std::size_t i = 0; i < 3; ++i) {
    EXPECT_TRUE(room.views[i]->SequencesAreContiguous());
    EXPECT_TRUE(SameSnapshot(
        room.guests[i]->battle_controller()->snapshot(), state));
  }
}

TEST(Party_CardIsPassedToTheChosenTeammate) {
  BigRoom room(2);
  room.EnterBattle();
  ClientBattleController* second = room.guests[0]->battle_controller();
  // 2 号位（编号 1）把「护友」递给 3 号位（编号 2），不是默认的那个人。
  second->Submit(Command::PassCard(
      1, HandIndexIn(second->snapshot(), 1, "guard_ally7"), 2));
  room.Pump();
  const BattleSnapshot& state = room.host->battle_controller()->snapshot();
  EXPECT_EQ(state.players[2].hand.size(), 6u);
  EXPECT_EQ(state.players[0].hand.size(), 5u);
  EXPECT_EQ(state.players[1].hand.size(), 4u);

  // 递给自己、递给不存在的人：被拒绝。
  ClientBattleController* third = room.guests[1]->battle_controller();
  third->Submit(Command::PassCard(2, 0, 2));
  third->Submit(Command::PassCard(2, 0, 3));
  room.Pump();
  EXPECT_EQ(room.views[1]->rejections.size(), 2u);
  for (RejectReason reason : room.views[1]->rejections) {
    EXPECT_EQ(reason, RejectReason::kInvalidTarget);
  }
}

TEST(Party_SeatsMoveUpWhenSomeoneLeavesTheLobby) {
  BigRoom room(3);
  room.guests[1]->SelectCharacter("poisoner");
  room.guests[2]->SelectCharacter("striker");
  room.Pump();
  room.wires[0]->Close();  // 2 号位走了
  room.Pump();
  // 后面的两个人各往前挪一位，选好的角色跟着走。
  EXPECT_EQ(room.guests[0]->state(), SessionState::kDisconnected);
  EXPECT_EQ(room.guests[1]->seat(), 1);
  EXPECT_EQ(room.guests[2]->seat(), 2);
  const LobbyState& lobby = room.guests[2]->lobby();
  EXPECT_EQ(lobby.ConnectedCount(), 3);
  EXPECT_EQ(lobby.slots[1].character_id, std::string("poisoner"));
  EXPECT_EQ(lobby.slots[2].character_id, std::string("striker"));
  EXPECT_FALSE(lobby.slots[3].connected);
  EXPECT_FALSE(lobby.notice.empty());

  // 挪过位置的人照样能开战，玩家编号就是新的位置号。
  room.host->SelectCharacter("striker");
  room.Pump();
  room.host->SetReady(true);
  room.guests[1]->SetReady(true);
  room.guests[2]->SetReady(true);
  room.Pump();
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.guests[2]->battle_controller()->local_player(), 2);
  EXPECT_EQ(room.host->battle_controller()->snapshot().players.size(), 3u);
}

TEST(Party_NobodyJoinsInTheMiddleOfABattle) {
  BigRoom room(1);
  room.EnterBattle();
  ClientSession late(room.listener->Connect());
  for (int i = 0; i < 4; ++i) {
    room.Pump();
    late.Update();
  }
  EXPECT_EQ(late.state(), SessionState::kDisconnected);
  EXPECT_FALSE(late.refusal().empty());
  EXPECT_EQ(room.host->state(), SessionState::kInBattle);
  EXPECT_EQ(room.host->battle_controller()->snapshot().players.size(), 2u);
}

TEST(Party_TheRestFightOnWhenOneDropsOut) {
  BigRoom room(2);
  room.EnterBattle();
  // 房主和 3 号位已经结束回合，只差 2 号位，这时他掉线了。
  room.host->battle_controller()->Submit(Command::EndTurn(0));
  room.guests[1]->battle_controller()->Submit(Command::EndTurn(2));
  room.Pump();
  EXPECT_EQ(room.host->battle_controller()->snapshot().turn_number, 1);
  room.wires[0]->Close();
  room.Pump();

  const BattleSnapshot& state = room.host->battle_controller()->snapshot();
  EXPECT_FALSE(state.players[1].alive);
  // 不用再等他：敌人行动，进入下一回合。
  EXPECT_EQ(state.turn_number, 2);
  EXPECT_EQ(state.players[0].hp, 46);
  EXPECT_EQ(state.players[2].hp, 46);
  EXPECT_EQ(room.guests[1]->state(), SessionState::kInBattle);
  // 战斗中位置不动：3 号位还是 2 号玩家。
  EXPECT_EQ(room.guests[1]->seat(), 2);
  EXPECT_TRUE(SameSnapshot(
      room.guests[1]->battle_controller()->snapshot(), state));
  EXPECT_TRUE(room.views[1]->sequences == room.host_view.sequences);

  // 回到房间后空位才补上。
  room.host->ReturnToLobby();
  room.Pump();
  EXPECT_EQ(room.guests[1]->state(), SessionState::kLobby);
  EXPECT_EQ(room.guests[1]->seat(), 1);
  EXPECT_EQ(room.host->lobby().ConnectedCount(), 2);
  EXPECT_FALSE(room.host->lobby().slots[2].connected);
}

}  // namespace
