// 「在线联机」的服务器地址：写在程序里的默认值，和换地址用的小文件。
#include <string>

#include "net/message.h"
#include "net/server_address.h"
#include "test_framework.h"

using namespace deckbuilder;

TEST(ServerAddress_BuiltInIsUsedWithoutAFile) {
  EXPECT_FALSE(std::string(BuiltInServerAddress()).empty());
  EXPECT_EQ(ChooseServerAddress(""), std::string(BuiltInServerAddress()));
}

TEST(ServerAddress_FileOverridesTheBuiltIn) {
  EXPECT_EQ(ChooseServerAddress("10.0.0.8\n"), std::string("10.0.0.8"));
  EXPECT_EQ(ChooseServerAddress("game.example-host.net"),
            std::string("game.example-host.net"));
}

TEST(ServerAddress_SkipsBlankLinesCommentsAndSpaces) {
  const std::string text =
      "\r\n# 服务器搬家后把新地址写在下面\r\n\r\n   192.168.1.20  \r\n10.0.0.1\n";
  EXPECT_EQ(ParseServerAddress(text), std::string("192.168.1.20"));
}

TEST(ServerAddress_BadFileFallsBackToTheBuiltIn) {
  // 带端口、带空格、带别的符号的都不认，退回写在程序里的地址。
  EXPECT_EQ(ParseServerAddress("10.0.0.8:47000"), std::string(""));
  EXPECT_EQ(ParseServerAddress("10.0.0.8 extra"), std::string(""));
  EXPECT_EQ(ParseServerAddress("http://example.com/"), std::string(""));
  EXPECT_EQ(ParseServerAddress(std::string(300, 'a')), std::string(""));
  EXPECT_EQ(ParseServerAddress("# 只有说明，没有地址\n\n"), std::string(""));
  EXPECT_EQ(ChooseServerAddress("10.0.0.8:47000"),
            std::string(BuiltInServerAddress()));
}

TEST(ServerAddress_RejectsAmbiguousOrUnusableIpv4) {
  for (const char* bad : {"", ".1.2.3", "10.0.0.", "1..2.3", "1.2.3.4.5",
                          "192.168.01.2", "0.0.0.0", "10.0.256.1", "127.1",
                          "224.0.0.1", "255.255.255.255", "10.1.1.2:47000"}) {
    EXPECT_FALSE(IsGameIpv4(bad));
    EXPECT_FALSE(IsServerHost(bad));
  }
  EXPECT_TRUE(IsGameIpv4("127.0.0.1"));
  EXPECT_TRUE(IsGameIpv4("100.110.128.253"));
  EXPECT_TRUE(IsGameIpv4("192.168.1.12"));
}

TEST(ServerAddress_HandlesWindowsFilesAndDnsLabels) {
  EXPECT_EQ(ParseServerAddress("\xEF\xBB\xBF# server\r\n10.0.1.23\r\n"),
            std::string("10.0.1.23"));
  EXPECT_TRUE(IsServerHost("game-node.example.net"));
  EXPECT_FALSE(IsServerHost("game..net"));
  EXPECT_FALSE(IsServerHost("game-.net"));
  EXPECT_FALSE(IsServerHost("-game.net"));
  EXPECT_FALSE(IsServerHost(std::string(64, 'a') + ".net"));
}

TEST(ServerAddress_PrefersLanAndKeepsVirtualAlternatives) {
  const auto ips = OrderedLocalAddresses({"198.18.0.1", "169.254.2.1", "127.0.0.1",
      "100.72.1.7", "192.168.2.3", "0.0.0.0", "10.9.8.7", "192.168.2.3"});
  EXPECT_EQ(ips.size(), 5u);
  EXPECT_EQ(ips.at(0), std::string("192.168.2.3"));
  EXPECT_EQ(ips.at(1), std::string("10.9.8.7"));
  EXPECT_EQ(ips.at(2), std::string("100.72.1.7"));
  EXPECT_EQ(ips.at(4), std::string("198.18.0.1"));
}

TEST(ServerAddress_ShowsBothProtocolsAndHandlesOldRefusals) {
  const auto refusal = ProtocolMismatch(kProtocolVersion - 1);
  EXPECT_EQ(ConnectionRefusal(refusal), refusal);
  EXPECT_TRUE(refusal.find(std::to_string(kProtocolVersion)) != std::string::npos);
  EXPECT_TRUE(refusal.find(std::to_string(kProtocolVersion - 1)) != std::string::npos);
  EXPECT_TRUE(ConnectionRefusal("两边的游戏版本不一样，请都更新到最新版")
                  .find("未报告") != std::string::npos);
  EXPECT_TRUE(ConnectionRefusal("没有这个房间，请核对房间号")
                  .find("服务器地址") != std::string::npos);
  EXPECT_EQ(ConnectionRefusal("房间已满"), std::string("房间已满"));
}
