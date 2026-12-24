#include "test_framework.h"
#include "ui/room_connection.h"

#include <stdexcept>

using namespace deckbuilder;

TEST(RoomConnection_CancelBeforeStartSkipsDial) {
  RoomConnection connection;
  int calls = 0;
  auto work = connection.Start([&] {
    ++calls;
    return RoomConnection::Channel();
  });
  EXPECT_TRUE(connection.busy());
  EXPECT_FALSE(connection.ready());
  connection.Cancel();
  work();
  EXPECT_EQ(calls, 0);
  EXPECT_FALSE(connection.busy());
  EXPECT_FALSE(connection.ready());
}

TEST(RoomConnection_LateOldResultCannotEnterNewRoom) {
  RoomConnection connection;
  std::function<void()> retry;
  auto first = connection.Start([&] {
    // 旧任务仍在执行时，模拟主界面取消并发起新的连接。
    connection.Cancel();
    retry = connection.Start([] { return RoomConnection::Channel(); });
    return RoomConnection::Channel();
  });
  first();
  EXPECT_TRUE(connection.busy());
  EXPECT_FALSE(connection.ready());
  retry();
  EXPECT_TRUE(connection.ready());
  connection.Take();
  EXPECT_FALSE(connection.busy());
}

TEST(RoomConnection_FailureAllowsRetry) {
  RoomConnection connection;
  auto work = connection.Start([]() -> RoomConnection::Channel {
    throw std::runtime_error("connection failed");
  });
  work();
  EXPECT_TRUE(connection.ready());
  bool reported = false;
  try {
    connection.Take();
  } catch (const std::runtime_error&) {
    reported = true;
  }
  EXPECT_TRUE(reported);
  EXPECT_FALSE(connection.busy());
  connection.Start([] { return RoomConnection::Channel(); })();
  EXPECT_TRUE(connection.ready());
  connection.Cancel();
  EXPECT_FALSE(connection.ready());
}

TEST(RoomProblem_DistinguishesDefaultCustomAndLan) {
  const auto online = RoomProblem::Dial(NetworkError::Kind::kTimeout, true, true);
  const auto custom = RoomProblem::Dial(NetworkError::Kind::kNetwork, true, false);
  const auto lan = RoomProblem::Dial(NetworkError::Kind::kNetwork, false, false);
  EXPECT_TRUE(online.retry && custom.retry && lan.retry);
  EXPECT_TRUE(online.text.find("超时") != std::string::npos);
  EXPECT_TRUE(custom.text.find("内置地址") != std::string::npos);
  EXPECT_TRUE(lan.text.find("房主") != std::string::npos);
  EXPECT_FALSE(RoomProblem::Dial(NetworkError::Kind::kAddress, true, false).retry);
}

TEST(RoomProblem_RetryOnlyWhenTheSameRequestCanSucceed) {
  EXPECT_TRUE(RoomProblem::Refused("房间已满，最多 4 人").retry);
  EXPECT_TRUE(RoomProblem::Refused("这个房间正在冒险途中，中途进不去").retry);
  EXPECT_TRUE(RoomProblem::Refused("这个房间正在战斗中，等他们打完再进").retry);
  EXPECT_TRUE(RoomProblem::Refused("服务器上的房间已经开满了").retry);
  EXPECT_FALSE(RoomProblem::Refused("没有这个房间，请核对房间号").retry);
  EXPECT_FALSE(RoomProblem::Refused(ProtocolMismatch(kProtocolVersion - 1)).retry);
}

TEST(RoomProblem_DefaultNetworkExceptionRemainsUsable) {
  const NetworkError ordinary("不能连接");
  const NetworkError timed("超时", NetworkError::Kind::kTimeout);
  EXPECT_TRUE(ordinary.kind() == NetworkError::Kind::kNetwork);
  EXPECT_TRUE(timed.kind() == NetworkError::Kind::kTimeout);
  EXPECT_EQ(std::string(timed.what()), std::string("超时"));
}
