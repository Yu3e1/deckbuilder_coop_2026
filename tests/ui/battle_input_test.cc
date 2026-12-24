#include "test_framework.h"
#include "ui/battle_input.h"

using namespace deckbuilder;

TEST(BattleInput_SecondClickCannotOverwriteQueuedCommand) {
  BattleInput input;
  EXPECT_TRUE(input.Queue(Command::PlayCard(0, 3)));
  EXPECT_FALSE(input.Queue(Command::EndTurn(0)));
  EXPECT_TRUE(input.queued());
  EXPECT_EQ(input.Take(false).hand_index, 3);
  EXPECT_FALSE(input.busy());
  EXPECT_TRUE(input.Queue(Command::PlayCard(0, 1)));
}

TEST(BattleInput_OtherPlayerDoesNotAcknowledgeMyCommand) {
  BattleInput input;
  input.Queue(Command::PlayCard(0, 3));
  input.Take(true);
  BattleEvent event;
  event.source = "砚卫（2 号位）";
  event.type = EventType::kCardPlayed;
  input.Observe(event, "砚卫（1 号位）");
  EXPECT_TRUE(input.waiting());
  EXPECT_FALSE(input.Queue(Command::PlayCard(0, 3)));
  event.source = "砚卫（1 号位）";
  event.type = EventType::kCardPassed;
  input.Observe(event, event.source);
  EXPECT_TRUE(input.waiting());
  event.type = EventType::kCardPlayed;
  input.Observe(event, event.source);
  EXPECT_FALSE(input.busy());
}

TEST(BattleInput_PassItemEndTurnAndRejectionUnlock) {
  BattleInput input;
  const CommandType types[] = {CommandType::kPassCard, CommandType::kUseItem,
                               CommandType::kEndTurn};
  const EventType events[] = {EventType::kCardPassed, EventType::kItemUsed,
                              EventType::kTurnEnd};
  for (int i = 0; i < 3; ++i) {
    Command order;
    order.type = types[i];
    EXPECT_TRUE(input.Queue(order));
    input.Take(true);
    BattleEvent event;
    event.type = events[i];
    event.source = "执灯人";
    input.Observe(event, event.source);
    EXPECT_FALSE(input.busy());
  }
  input.Queue(Command::EndTurn(0));
  input.Take(true);
  input.Reset();
  EXPECT_FALSE(input.busy());
}

TEST(BattleInput_PendingLabelFollowsTheCommandUntilAcknowledged) {
  BattleInput input;
  EXPECT_TRUE(input.Queue(Command::PassCard(0, 1, 2)));
  EXPECT_TRUE(input.CancelUnsent());
  EXPECT_TRUE(input.Queue(Command::PassCard(0, 1, 2)));
  input.Take(true);
  EXPECT_FALSE(input.CancelUnsent());
  EXPECT_EQ(std::string(input.PendingLabel()), std::string("递牌确认中"));
  BattleEvent received;
  received.type = EventType::kCardPassed;
  received.source = "甲";
  input.Observe(received, "乙");
  EXPECT_TRUE(input.waiting());
  input.Observe(received, "甲");
  EXPECT_TRUE(std::string(input.PendingLabel()).empty());
}

TEST(BattleInput_ReconnectDropsUnsentClickButKeepsPendingReceipt) {
  BattleInput input;
  EXPECT_TRUE(input.Queue(Command::EndTurn(1)));
  input.CancelUnsent();
  EXPECT_FALSE(input.busy());
  EXPECT_TRUE(input.Queue(Command::UseItem(1, 0, 0)));
  input.Take(true);
  input.CancelUnsent();
  EXPECT_TRUE(input.waiting());
  EXPECT_FALSE(input.Queue(Command::UseItem(1, 0, 0)));
  BattleEvent reply;
  reply.source = "蚀师";
  reply.type = EventType::kItemUsed;
  input.Observe(reply, reply.source);
  EXPECT_FALSE(input.busy());
}
