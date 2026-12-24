#include <memory>
#include <string>
#include "net/net_test_support.h"
#include "net/byte_buffer.h"
#include "net/room_server.h"
#include "net/resume_channel.h"
#include "ui/room_browser.h"
#include "test_framework.h"

namespace {
using namespace deckbuilder;
using namespace test;
using Status = RoomBrowser::Status;
using Clock = RoomBrowser::Clock;

class DirectoryGame {
 public:
  DirectoryGame()
      : listener(new LoopbackListener()),
        server(std::unique_ptr<ChannelListener>(listener),
               CoopFactory(), {"boss", "pair"}, 2026) {}

  ClientSession* Enter(bool publish, const std::string& code = "") {
    std::unique_ptr<MessageChannel> wire(new ResumeChannel(listener->Connect(),
        [] { return std::unique_ptr<MessageChannel>(); }, publish));
    players.emplace_back(new ClientSession(std::move(wire), code, !code.empty()));
    Pump();
    return players.back().get();
  }

  void Pump() {
    for (int i = 0; i < 5; ++i) {
      server.Update();
      for (auto& client : players) client->Update();
    }
  }

  std::vector<RoomListing> List() {
    RoomBrowser browser;
    const auto now = Clock::now();
    auto work = browser.Start([this] { return listener->Connect(); }, now);
    work();
    browser.Poll(now);
    server.Update();
    EXPECT_TRUE(browser.Poll(now));
    EXPECT_TRUE(browser.status() == Status::kOnline);
    return browser.rows();
  }

  LoopbackListener* listener;
  RoomServer server;
  std::vector<std::unique_ptr<ClientSession>> players;
};

TEST(RoomList_QueryDoesNotCreateRoomsOrSeats) {
  DirectoryGame game;
  EXPECT_TRUE(game.List().empty());
  EXPECT_TRUE(game.List().empty());
  EXPECT_EQ(game.server.player_count(), 0);
  EXPECT_TRUE(game.server.room_count() == 0);
}

TEST(RoomList_InvitationOnlyIsDefault) {
  DirectoryGame game;
  auto* owner = game.Enter(false);
  EXPECT_TRUE(game.List().empty());
  auto* friend_player = game.Enter(false, owner->room_code());
  EXPECT_TRUE(friend_player->state() == SessionState::kLobby);
  EXPECT_TRUE(game.List().empty());
  EXPECT_EQ(game.server.player_count(), 2);
}

TEST(RoomList_ShowsOpenSeatsAndCurrentMode) {
  DirectoryGame game;
  auto* owner = game.Enter(true);
  const auto code = owner->room_code();
  auto rows = game.List();
  EXPECT_TRUE(rows.size() == 1);
  EXPECT_EQ(rows.at(0).code, code);
  EXPECT_EQ(rows.at(0).players, 1);
  owner->SelectEncounter("pair");
  game.Enter(false, code);
  rows = game.List();
  EXPECT_EQ(rows.at(0).players, 2);
  EXPECT_EQ(rows.at(0).encounter, std::string("pair"));
}

TEST(RoomList_FullRoomsReturnAfterAnExplicitLeave) {
  DirectoryGame game;
  const auto code = game.Enter(true)->room_code();
  for (int i = 0; i < 3; ++i) game.Enter(false, code);
  EXPECT_TRUE(game.List().empty());
  game.players.pop_back();
  game.Pump();
  EXPECT_EQ(game.List().at(0).players, 3);
}

TEST(RoomList_NoBusyRoomDuringBattle) {
  DirectoryGame game;
  auto* first = game.Enter(true);
  auto* second = game.Enter(false, first->room_code());
  first->SelectCharacter("striker");
  second->SelectCharacter("poisoner");
  game.Pump();
  first->SetReady(true);
  second->SetReady(true);
  game.Pump();
  EXPECT_TRUE(first->state() == SessionState::kInBattle);
  EXPECT_TRUE(game.List().empty());
}

TEST(RoomList_StaleSelectionNeverCreatesReplacement) {
  DirectoryGame game;
  const auto code = game.Enter(true)->room_code();
  game.players.clear();
  game.Pump();
  EXPECT_TRUE(game.List().empty());
  auto* stale = game.Enter(false, code);
  EXPECT_TRUE(!stale->refusal().empty());
  EXPECT_TRUE(game.server.room_count() == 0);
  EXPECT_EQ(game.server.player_count(), 0);
}

TEST(RoomList_CannotAdvertiseAnExistingCode) {
  DirectoryGame game;
  const auto code = game.Enter(false)->room_code();
  auto* refused = game.Enter(true, code);
  EXPECT_TRUE(!refused->refusal().empty());
  EXPECT_TRUE(game.List().empty());
  EXPECT_EQ(game.server.player_count(), 1);
}

TEST(RoomList_ValidatesMetadata) {
  Message reply;
  reply.type = MessageType::kRoomList;
  for (const auto& row : std::vector<RoomListing>{{"", 1, "boss"}, {"33", 1, "boss"},
       {"0ab1", 2, "boss"}, {"0103", 0, "boss"}, {"0103", 4, "boss"},
       {"0103", 1, ""}, {"0103", 1, std::string(65, 'x')}}) {
    reply.listings = {row};
    EXPECT_THROW(DecodeMessage(EncodeMessage(reply)), DecodeError);
  }
  reply.listings = {{"0101", 2, "boss"}, {"0101", 1, "pair"}};
  EXPECT_THROW(DecodeMessage(EncodeMessage(reply)), DecodeError);
}

TEST(RoomList_FullDirectoryAndLimit) {
  Message reply;
  reply.type = MessageType::kRoomList;
  for (int i = 0; i < 64; ++i) {
    reply.listings.push_back({std::to_string(1000 + i), 3, "boss"});
  }
  EXPECT_TRUE(DecodeMessage(EncodeMessage(reply)).listings.size() == 64);
  reply.listings.push_back({"9567", 1, "boss"});
  EXPECT_THROW(DecodeMessage(EncodeMessage(reply)), DecodeError);
}

Status FromRefusal(const std::string& text) {
  RoomBrowser browser;
  LoopbackListener listener;
  const auto now = Clock::now();
  browser.Start([&] { return listener.Connect(); }, now)();
  browser.Poll(now);
  auto server = listener.Accept();
  server->Send(Message::Refused(text));
  server->Close();
  browser.Poll(now);
  return browser.status();
}

TEST(RoomList_OlderServerRemainsAvailableForInvites) {
  EXPECT_TRUE(FromRefusal("重连已过期，请重新进入房间") == Status::kLegacy);
  EXPECT_TRUE(FromRefusal(ProtocolMismatch(1)) == Status::kMismatch);
  EXPECT_TRUE(FromRefusal("稍后重试") == Status::kUnavailable);
}

TEST(RoomList_CancelQueuedRefreshAndTimeOut) {
  RoomBrowser browser;
  const auto now = Clock::now();
  int count = 0;
  auto connect = [&] { ++count; return std::unique_ptr<MessageChannel>(); };
  auto first = browser.Start(connect, now);
  auto second = browser.Start(connect, now);
  first();
  EXPECT_EQ(count, 0);
  EXPECT_TRUE(browser.Poll(now + std::chrono::seconds(5)));
  second();
  EXPECT_EQ(count, 0);
  EXPECT_TRUE(browser.status() == Status::kUnavailable);
  EXPECT_TRUE(browser.rows().empty());
}

TEST(RoomList_UnresponsiveServerCannotBlockManualJoin) {
  DirectoryGame game;
  RoomBrowser browser;
  const auto now = Clock::now();
  browser.Start([&] { return game.listener->Connect(); }, now)();
  browser.Poll(now);
  EXPECT_TRUE(browser.Poll(now + std::chrono::seconds(6)));
  EXPECT_TRUE(game.Enter(false)->state() == SessionState::kLobby);
  EXPECT_TRUE(browser.rows().empty());
}

TEST(RoomHistory_OnlyThisServerNewestFirst) {
  RecentRooms history;
  history.Remember("a", "0000");
  history.Remember("a", "0001");
  history.Remember("a", "0002");
  history.Remember("a", "0003");
  history.Remember("a", "0001");
  history.Remember("b", "0001");
  EXPECT_TRUE(history.For("a") == std::vector<std::string>({"0001","0003","0002"}));
  EXPECT_TRUE(history.For("b").size() == 1);
  history.Forget("a", "0001");
  EXPECT_EQ(history.For("a").at(0), std::string("0003"));
  history.Forget("a", "");
  EXPECT_TRUE(history.For("a").empty());
  EXPECT_TRUE(history.For("b").size() == 1);
}

TEST(RoomHistory_RejectsIncompleteOrInvalidCodes) {
  RecentRooms history;
  for (const char* code : {"", "123", "abc1", "12345"}) history.Remember("one", code);
  history.Remember("", "1234");
  EXPECT_TRUE(history.For("one").empty());
  EXPECT_TRUE(history.For("").empty());
}

}  // namespace
