#include "net/greeter.h"
#include "net/frame_codec.h"
#include "net/net_test_support.h"
#include "net/resume_channel.h"
#include "test_framework.h"
#include <thread>

namespace {
using namespace test;

TEST(Resume_ReplaysBothDirectionsWithoutDuplicateCommands) {
  auto listener = new LoopbackListener();
  Greeter gate(std::unique_ptr<ChannelListener>(listener), 8);
  auto first = listener->Connect();
  auto* cable = first.get();
  auto spare = std::make_shared<ResumeChannel::Wire>(listener->Connect());
  ResumeChannel client(std::move(first), [spare]() { return std::move(*spare); });
  client.Send(Message::Hello("1234"));
  auto arrivals = gate.Poll();
  EXPECT_EQ(arrivals.size(), 1u);
  if (arrivals.empty()) return;
  auto& server = arrivals.front().channel;
  server->Send(Message::Welcome(1, true, "1234"));
  EXPECT_EQ(client.Receive().size(), 1u);
  client.Send(Message::SetReady(true));
  EXPECT_EQ(server->Receive().size(), 1u);
  cable->Close();
  client.Send(Message::SelectCharacter("seal_carver"));
  server->Send(Message::AdventureEnter("next"));
  int enters = 0, commands = 0;
  for (int i = 0; i < 250 && (!enters || !commands); ++i) {
    EXPECT_TRUE(gate.Poll().empty());
    for (const auto& m : client.Receive()) {
      EXPECT_EQ(m.node_id, std::string("next"));
      ++enters;
    }
    for (const auto& m : server->Receive()) {
      EXPECT_EQ(m.character_id, std::string("seal_carver"));
      ++commands;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  EXPECT_EQ(enters, 1);
  EXPECT_EQ(commands, 1);
  EXPECT_TRUE(client.is_open() && server->is_open());
  client.Close();
  server->Receive();
  EXPECT_FALSE(server->is_open());
}

TEST(Resume_UnknownTicketNeverCreatesASeat) {
  auto listener = new LoopbackListener();
  Greeter gate(std::unique_ptr<ChannelListener>(listener), 8);
  auto client = listener->Connect();
  auto hello = Message::Hello();
  hello.text = std::string(32, 'a');
  client->Send(hello);
  EXPECT_TRUE(gate.Poll().empty());
  EXPECT_FALSE(client->is_open());
}

TEST(Resume_ExpiredSeatCannotBeRebound) {
  ResumeChannel::Link link;
  link.deadline = ResumeChannel::Clock::now() - std::chrono::seconds(1);
  LoopbackListener listener;
  EXPECT_FALSE(link.Accept(listener.Connect()));
}
}  // namespace

namespace {
TEST(Frames_LargeBurstThenPartialHeader) {
  FrameAssembler frames;
  std::string batch;
  for (int i = 0; i < 4096; ++i) batch += MakeFrame(std::to_string(i));
  const auto tail = MakeFrame("last");
  batch += tail.substr(0, 3);
  frames.Append(batch.data(), batch.size());
  std::string value;
  for (int i = 0; i < 4096; ++i) {
    EXPECT_TRUE(frames.Next(&value));
    EXPECT_EQ(value, std::to_string(i));
  }
  EXPECT_FALSE(frames.Next(&value));
  frames.Append(tail.data() + 3, tail.size() - 3);
  EXPECT_TRUE(frames.Next(&value));
  EXPECT_EQ(value, std::string("last"));
  EXPECT_FALSE(frames.Next(&value));
}

TEST(BattleLog_OnlyNewEventsAfterLongCombat) {
  BattleLog log;
  for (int i = 0; i < 10000; ++i)
    log.Add(EventType::kBattleStart, "", "", i, "");
  auto recent = log.EventsAfter(9998);
  EXPECT_EQ(recent.size(), 2u);
  EXPECT_EQ(recent.front().sequence, 9999);
  EXPECT_EQ(recent.back().sequence, 10000);
  EXPECT_TRUE(log.EventsAfter(10001).empty());
  EXPECT_EQ(log.EventsAfter(-1).size(), 10000u);
}
}  // namespace
