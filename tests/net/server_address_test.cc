// 「在线联机」的服务器地址：写在程序里的默认值，和换地址用的小文件。
#include <string>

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
