#include "net/greeter.h"
#include "net/frame_codec.h"
#include "net/net_test_support.h"
#include "net/resume_channel.h"
#include "test_framework.h"
#include <atomic>
#include <future>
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
  EXPECT_EQ(client.reconnect_seconds(), 0);
  cable->Close();
  client.Receive();
  EXPECT_TRUE(client.reconnect_seconds() > 0);
  EXPECT_TRUE(client.reconnect_seconds() <= 30);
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
  EXPECT_EQ(client.reconnect_seconds(), 0);
  EXPECT_EQ(server->reconnect_seconds(), 0);
  client.Close();
  server->Receive();
  EXPECT_FALSE(server->is_open());
}

TEST(Resume_CountdownClearsAfterClosing) {
  LoopbackListener listener;
  auto link = std::make_shared<ResumeChannel::Link>();
  link->wire = listener.Connect();
  ResumeChannel channel(link);
  EXPECT_EQ(channel.reconnect_seconds(), 0);
  link->deadline = ResumeChannel::Clock::now() + std::chrono::seconds(15);
  EXPECT_TRUE(channel.reconnect_seconds() > 0);
  EXPECT_TRUE(channel.reconnect_seconds() <= 15);
  channel.Close();
  EXPECT_EQ(channel.reconnect_seconds(), 0);
}

TEST(Resume_ExpiredLinkDoesNotProcessLateCommand) {
  LoopbackListener listener;
  auto link = std::make_shared<ResumeChannel::Link>();
  link->wire = listener.Connect();
  auto sender = listener.Accept();
  ResumeChannel channel(link);
  Message packet;
  packet.type = MessageType::kLink;
  packet.serial = 1;
  packet.text = EncodeMessage(Message::SetReady(true));
  sender->Send(packet);
  link->deadline = ResumeChannel::Clock::now() - std::chrono::seconds(1);
  EXPECT_TRUE(channel.Receive().empty());
  EXPECT_FALSE(channel.is_open());
  EXPECT_TRUE(channel.reconnect_expired());
  EXPECT_EQ(channel.reconnect_seconds(), 0);
}

TEST(Resume_OnlyUnconfirmedPacketsAreRetained) {
  ResumeChannel::Link link;
  for (int i = 1; i <= 3; ++i) {
    Message packet;
    packet.serial = i;
    link.pending.push_back(packet);
  }
  link.Acknowledge(2);
  link.Acknowledge(1);
  EXPECT_EQ(link.pending.size(), 1u);
  EXPECT_EQ(link.pending.at(0).serial, 3);
  link.Acknowledge(3);
  EXPECT_TRUE(link.pending.empty());
}

TEST(Resume_ReplayedCommandStillNeedsItsOwnReceipt) {
  LoopbackListener listener;
  ResumeChannel client(listener.Connect(), [] { return ResumeChannel::Wire(); });
  auto server = listener.Accept();
  client.Send(Message::Hello());
  server->Receive();
  client.Send(Message::SetReady(true));  // 在握手完成前排队。
  EXPECT_TRUE(server->Receive().empty());
  Message bind;
  bind.type = MessageType::kLink;
  bind.serial = -1;
  bind.text = std::string(32, 'c');
  server->Send(bind);
  client.Receive();
  const auto sent = server->Receive();
  EXPECT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent.at(0).serial, 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(370));
  EXPECT_TRUE(client.waiting_for_reply());
  Message ack;
  ack.type = MessageType::kLink;
  server->Send(ack);
  client.Receive();
  EXPECT_TRUE(client.waiting_for_reply());
  ack.ack = 1;
  server->Send(ack);
  client.Receive();
  EXPECT_FALSE(client.waiting_for_reply());
}

TEST(Resume_DuplicateFrameIsAcknowledgedOncePerBatch) {
  LoopbackListener listener;
  auto link = std::make_shared<ResumeChannel::Link>();
  link->wire = listener.Connect();
  auto peer = listener.Accept();
  ResumeChannel server(link);
  Message packet;
  packet.type = MessageType::kLink;
  packet.serial = 1;
  packet.text = EncodeMessage(Message::SetReady(true));
  peer->Send(packet);
  peer->Send(packet);
  EXPECT_EQ(server.Receive().size(), 1u);
  const auto receipts = peer->Receive();
  EXPECT_EQ(receipts.size(), 1u);
  EXPECT_EQ(receipts.at(0).ack, 1);
  peer->Send(packet);
  EXPECT_TRUE(server.Receive().empty());
  EXPECT_EQ(peer->Receive().at(0).ack, 1);
  server.Close();
  EXPECT_FALSE(server.reconnect_expired());
}

TEST(Resume_FastDisconnectDoesNotRedialEveryFrame) {
  LoopbackListener listener;
  auto first = listener.Connect();
  auto sender = listener.Accept();
  auto calls = std::make_shared<std::atomic<int>>(0);
  ResumeChannel client(std::move(first), [calls]() -> ResumeChannel::Wire {
    ++*calls;
    return nullptr;
  });
  client.Send(Message::Hello());
  Message binding;
  binding.type = MessageType::kLink;
  binding.serial = -1;
  binding.text = std::string(32, 'b');
  sender->Send(binding);
  client.Receive();
  sender->Close();
  client.Receive();
  for (int i = 0; i < 100 && calls->load() == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  for (int i = 0; i < 60; ++i) client.Receive();
  EXPECT_EQ(calls->load(), 1);
  EXPECT_TRUE(client.reconnect_seconds() > 0);
}

TEST(Resume_LeavingDoesNotWaitForSlowDial) {
  // 用两个信号代替真实网络。离开房间后才准后台的连接尝试结束。
  LoopbackListener listener;
  auto wire = listener.Connect();
  auto peer = listener.Accept();
  auto started = std::make_shared<std::promise<void>>();
  auto ready = started->get_future();
  std::promise<void> release;
  auto gate = release.get_future().share();
  auto finished = std::make_shared<std::promise<bool>>();
  auto result = finished->get_future();
  {
    ResumeChannel client(std::move(wire), [started, gate, finished]() {
      started->set_value();
      const bool released = gate.wait_for(std::chrono::seconds(2)) ==
                            std::future_status::ready;
      finished->set_value(released);
      return ResumeChannel::Wire();
    });
    client.Send(Message::Hello());
    Message bind;
    bind.type = MessageType::kLink;
    bind.serial = -1;
    bind.text = std::string(32, 'a');
    peer->Send(bind);
    client.Receive();
    peer->Close();
    client.Receive();
    EXPECT_TRUE(ready.wait_for(std::chrono::seconds(2)) ==
                std::future_status::ready);
  }
  release.set_value();
  EXPECT_TRUE(result.wait_for(std::chrono::seconds(2)) ==
              std::future_status::ready);
  EXPECT_TRUE(result.get());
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
