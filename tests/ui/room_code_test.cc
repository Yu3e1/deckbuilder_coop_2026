#include "test_framework.h"
#include "ui/room_code.h"

using namespace deckbuilder;

TEST(RoomCode_KeepsLeadingZeroAndSupportsFullWidth) {
  EXPECT_EQ(PastedRoomCode(" 0123\r\n"), std::string("0123"));
  EXPECT_EQ(PastedRoomCode("０１ ２３"), std::string("0123"));
  EXPECT_EQ(PastedRoomCode("0 0 0 0"), std::string("0000"));
}

TEST(RoomCode_RejectsOtherClipboardContent) {
  for (const char* invalid : {"", "123", "12345", "x1234", "A 1234", "10.0.0.1",
                              "1234.0", "１２３Ａ", "\xef\xbc"}) {
    EXPECT_TRUE(PastedRoomCode(invalid).empty());
  }
}

TEST(RoomInvite_DefaultAndCustomKeepTheWholeCode) {
  for (bool builtin : {true, false}) {
    const auto text = RoomInvite::Make("0042", builtin);
    const auto invite = RoomInvite::Parse(" \r\n" + text + "\n");
    EXPECT_EQ(invite.code, std::string("0042"));
    EXPECT_TRUE(invite.source == (builtin ? RoomInvite::Source::kDefaultServer
                                         : RoomInvite::Source::kCustomServer));
    EXPECT_FALSE(invite.different_protocol);
    EXPECT_TRUE(text.find("0042") != std::string::npos);
    EXPECT_TRUE(text.find("127.0.0.1") == std::string::npos);
  }
}

TEST(RoomInvite_ShortChineseLabelIsUnambiguous) {
  EXPECT_EQ(PastedRoomCode("房间号： ００４２"), std::string("0042"));
  EXPECT_EQ(PastedRoomCode("房号: 0311"), std::string("0311"));
  EXPECT_EQ(PastedRoomCode("房号 0000"), std::string("0000"));
  for (const char* bad : {"房号 1234 转发", "房号：0134 房号：1234",
                          "房间号 12345", "房号 12.34", "房号:0042:47000"}) {
    EXPECT_TRUE(PastedRoomCode(bad).empty());
  }
}

TEST(RoomInvite_RejectsAmbiguousAndUnrelatedNumbers) {
  const auto text = RoomInvite::Make("0071", true);
  for (const auto& bad : {text + text, text + " 1234", text + " http://x",
                          std::string("2026-12-20 1234"), std::string(513, ' '),
                          std::string("192.168.0.1:47000"), std::string("r8.3 1234")}) {
    EXPECT_TRUE(PastedRoomCode(bad).empty());
  }
  EXPECT_TRUE(RoomInvite::Make("", true).empty());
  EXPECT_TRUE(RoomInvite::Make("12345", true).empty());
  EXPECT_TRUE(RoomInvite::Make("12a4", false).empty());
}

TEST(RoomInvite_ChatWhitespaceAndFullWidthDigits) {
  auto text = RoomInvite::Make("0123", true);
  text.replace(text.find("0123"), 4, "０１\t２３");
  text.replace(text.find('\n'), 1, "\r\n");
  EXPECT_EQ(PastedRoomCode(text), std::string("0123"));
  EXPECT_TRUE(RoomInvite::Parse("0011").source == RoomInvite::Source::kNumber);
}

TEST(RoomInvite_MismatchedProtocolCannotSupplyJoinCode) {
  auto text = RoomInvite::Make("0000", true);
  const auto current = std::to_string(kProtocolVersion);
  text.replace(text.rfind(current), current.size(), "999");
  EXPECT_TRUE(RoomInvite::Parse(text).different_protocol);
  EXPECT_TRUE(RoomInvite::Parse(text).PasteError(true, true).find("999") !=
              std::string::npos);
  EXPECT_TRUE(PastedRoomCode(text).empty());
}

TEST(RoomInvite_WillNotSwitchServersFromClipboard) {
  const auto normal = RoomInvite::Parse(RoomInvite::Make("0311", true));
  const auto custom = RoomInvite::Parse(RoomInvite::Make("0311", false));
  EXPECT_TRUE(normal.PasteError(true, true).empty());
  EXPECT_FALSE(normal.PasteError(true, false).empty());
  EXPECT_FALSE(normal.PasteError(false, false).empty());
  EXPECT_TRUE(custom.PasteError(true, false).empty());
  EXPECT_FALSE(custom.PasteError(true, true).empty());
  EXPECT_TRUE(RoomInvite::Parse("0311").PasteError(true, false).empty());
  EXPECT_FALSE(RoomInvite::Parse("").PasteError(true, true).empty());
}
