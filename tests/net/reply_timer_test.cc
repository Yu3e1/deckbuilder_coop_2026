#include "net/reply_timer.h"
#include "net/greeter.h"
#include "net/resume_channel.h"
#include "net/net_test_support.h"
#include "test_framework.h"

namespace {
using namespace test;
using namespace deckbuilder;
using std::chrono::milliseconds;

TEST(ReplyTimer_MeasuresHandshakeAndCommandSeparately) {
  ReplyTimer timer;
  const auto start = ReplyTimer::Clock::time_point();
  EXPECT_EQ(timer.recent_ms(), -1);
  timer.Sent(0, start);
  timer.Acknowledge(0, start + milliseconds(42));
  EXPECT_EQ(timer.recent_ms(), 42);
  timer.Sent(1, start + milliseconds(120));
  timer.Acknowledge(1, start + milliseconds(341));
  EXPECT_EQ(timer.recent_ms(), 221);
}

TEST(ReplyTimer_IgnoresOlderAndRepeatedConfirmations) {
  ReplyTimer timer;
  const auto now = ReplyTimer::Clock::time_point();
  timer.Sent(7, now);
  timer.Sent(8, now + milliseconds(15));
  timer.Acknowledge(7, now + milliseconds(40));
  EXPECT_EQ(timer.recent_ms(), -1);
  timer.Acknowledge(8, now + milliseconds(85));
  timer.Acknowledge(8, now + milliseconds(2000));
  EXPECT_EQ(timer.recent_ms(), 70);
}

TEST(ReplyTimer_ClearsDroppedLinkAndIgnoresSleep) {
  ReplyTimer timer;
  const auto now = ReplyTimer::Clock::time_point();
  timer.Sent(1, now);
  timer.Acknowledge(1, now);
  EXPECT_EQ(timer.recent_ms(), 0);
  timer.Sent(2, now);
  timer.Reset();
  timer.Acknowledge(2, now + milliseconds(300));
  EXPECT_EQ(timer.recent_ms(), -1);
  timer.Sent(3, now);
  timer.Acknowledge(3, now + milliseconds(9000));
  EXPECT_EQ(timer.recent_ms(), -1);
}

TEST(ReplyTimer_SlowActionOnlyUntilMatchingReply) {
  ReplyTimer timer;
  const auto now = ReplyTimer::Clock::time_point();
  EXPECT_FALSE(timer.waiting(now + milliseconds(900)));
  timer.Sent(0, now);
  EXPECT_FALSE(timer.waiting(now + milliseconds(900)));
  timer.Acknowledge(0, now + milliseconds(10));
  timer.Sent(1, now + milliseconds(30));
  EXPECT_FALSE(timer.waiting(now + milliseconds(379)));
  EXPECT_TRUE(timer.waiting(now + milliseconds(380)));
  timer.Acknowledge(0, now + milliseconds(390));
  EXPECT_TRUE(timer.waiting(now + milliseconds(400)));
  timer.Acknowledge(1, now + milliseconds(440));
  EXPECT_FALSE(timer.waiting(now + milliseconds(441)));
  EXPECT_EQ(timer.recent_ms(), 410);
  timer.Sent(2, now + milliseconds(460));
  timer.Reset();
  EXPECT_FALSE(timer.waiting(now + milliseconds(900)));
}

TEST(ReplyTimer_ReportsOnlyConnectedClientWithoutExtraCommands) {
  auto* listener = new LoopbackListener();
  Greeter gate(std::unique_ptr<ChannelListener>(listener), 4);
  auto first = listener->Connect();
  auto* cable = first.get();
  ResumeChannel client(std::move(first), [] { return ResumeChannel::Wire(); });
  client.Send(Message::Hello("0123"));
  EXPECT_EQ(client.response_ms(), -1);
  auto peers = gate.Poll();
  EXPECT_EQ(peers.size(), 1u);
  if (peers.empty()) return;
  auto& peer = peers.front().channel;
  EXPECT_TRUE(client.Receive().empty());
  EXPECT_TRUE(client.response_ms() >= 0);
  EXPECT_EQ(peer->response_ms(), -1);
  client.Send(Message::SetReady(true));
  EXPECT_EQ(peer->Receive().size(), 1u);
  EXPECT_TRUE(client.Receive().empty());
  EXPECT_TRUE(peer->Receive().empty());
  cable->Close();
  client.Receive();
  EXPECT_EQ(client.response_ms(), -1);
  EXPECT_TRUE(client.reconnect_seconds() > 0);
}
}  // namespace
