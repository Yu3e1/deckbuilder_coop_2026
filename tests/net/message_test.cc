// 二进制读写、消息编解码、分帧的测试。
#include "net/message.h"

#include <stdexcept>

#include "core/content/game_content.h"
#include "net/byte_buffer.h"
#include "net/frame_codec.h"
#include "net/net_test_support.h"
#include "test_framework.h"

namespace {

using namespace test;  // NOLINT

TEST(ByteBuffer_RoundTripsValues) {
  ByteWriter writer;
  writer.WriteU8(200);
  writer.WriteI32(0);
  writer.WriteI32(-1);
  writer.WriteI32(2147483647);
  writer.WriteI32(-2147483647 - 1);
  writer.WriteBool(true);
  writer.WriteBool(false);
  writer.WriteString("");
  writer.WriteString("砚卫 打出【挥毫】");
  writer.WriteCount(3);

  ByteReader reader(writer.bytes());
  EXPECT_EQ(static_cast<int>(reader.ReadU8()), 200);
  EXPECT_EQ(reader.ReadI32(), 0);
  EXPECT_EQ(reader.ReadI32(), -1);
  EXPECT_EQ(reader.ReadI32(), 2147483647);
  EXPECT_EQ(reader.ReadI32(), -2147483647 - 1);
  EXPECT_TRUE(reader.ReadBool());
  EXPECT_FALSE(reader.ReadBool());
  EXPECT_EQ(reader.ReadString(), std::string(""));
  EXPECT_EQ(reader.ReadString(), std::string("砚卫 打出【挥毫】"));
  EXPECT_EQ(reader.ReadCount(10), 3u);
  EXPECT_TRUE(reader.AtEnd());
}

TEST(ByteBuffer_IntegersAreBigEndian) {
  ByteWriter writer;
  writer.WriteI32(0x01020304);
  EXPECT_EQ(writer.bytes(), std::string("\x01\x02\x03\x04", 4));
}

TEST(ByteBuffer_RejectsBadData) {
  const std::string three_bytes("\x00\x00\x00", 3);
  ByteReader truncated_int(three_bytes);
  EXPECT_THROW(truncated_int.ReadI32(), DecodeError);

  ByteWriter long_string;
  long_string.WriteI32(100);  // 声称后面有 100 字节，实际没有
  ByteReader truncated_string(long_string.bytes());
  EXPECT_THROW(truncated_string.ReadString(), DecodeError);

  ByteWriter negative;
  negative.WriteI32(-5);
  ByteReader negative_length(negative.bytes());
  EXPECT_THROW(negative_length.ReadString(), DecodeError);

  const std::string two("\x02", 1);
  ByteReader bad_bool(two);
  EXPECT_THROW(bad_bool.ReadBool(), DecodeError);

  ByteWriter huge;
  huge.WriteCount(1000000);
  ByteReader huge_count(huge.bytes());
  EXPECT_THROW(huge_count.ReadCount(4096), DecodeError);
}

// 一份字段都不是默认值的战斗状态，来自一场真实的战斗。
Message SampleStateUpdate() {
  std::unique_ptr<Battle> battle = MakeCoopBattle({"striker", "poisoner"});
  battle->Start();
  battle->Execute(Command::PlayCard(1, HandIndex(*battle, "poison4", 1), 0));
  battle->Execute(Command::PlayCard(0, HandIndex(*battle, "block5", 0)));
  return Message::StateUpdate(battle->log().events(), battle->Snapshot());
}

// 编码 → 解码 → 再编码，两次的字节应该完全一样。
void ExpectRoundTrip(const Message& message) {
  const std::string bytes = EncodeMessage(message);
  const Message decoded = DecodeMessage(bytes);
  EXPECT_EQ(decoded.type, message.type);
  EXPECT_TRUE(EncodeMessage(decoded) == bytes);
}

TEST(Message_EveryTypeRoundTrips) {
  ExpectRoundTrip(Message::Hello());

  LobbyState lobby;
  lobby.slots[0].connected = true;
  lobby.slots[0].character_id = "inkguard";
  lobby.slots[0].ready = true;
  lobby.slots[1].connected = true;
  lobby.encounter_id = "abyss";
  lobby.notice = "队友断开了连接，战斗已结束。";
  ExpectRoundTrip(Message::Lobby(lobby));
  lobby.slots[3].connected = true;
  lobby.slots[3].character_id = "blightscribe";
  ExpectRoundTrip(Message::Lobby(lobby));
  ExpectRoundTrip(Message::Welcome(1, true));
  ExpectRoundTrip(Message::Hello("1234"));
  ExpectRoundTrip(Message::Hello("1234", true));
  ExpectRoundTrip(Message::Welcome(3, true, "1234"));
  ExpectRoundTrip(Message::Refused("这个房间正在战斗中，等他们打完再进"));
  ExpectRoundTrip(Message::PlayerCommand(Command::PassCard(1, 2, 3)));
  ExpectRoundTrip(Message::SelectEncounter("pair"));
  ExpectRoundTrip(Message::ReturnToLobby());

  // 联机冒险的几种消息。
  ExpectRoundTrip(Message::AdventureStart(
      4000000000u, 2, {"inkguard", "blightscribe", "inkguard"}));
  PartyState party;
  party.leader = 2;
  for (int i = 0; i < 3; ++i) {
    PartyMember member;
    member.present = i != 1;
    member.character_id = "inkguard";
    member.name = "砚卫";
    member.hp = 30 + i;
    member.max_hp = 72;
    member.gold = 99;
    member.phase = i == 0 ? RunPhase::kInShop : RunPhase::kChoosingNode;
    member.vote = i == 2 ? "c1_r1_n0" : "";
    party.members.push_back(member);
  }
  ExpectRoundTrip(Message::AdventureState(party));
  ExpectRoundTrip(Message::AdventureState(PartyState()));
  ExpectRoundTrip(Message::AdventureVote("c1_r1_n0"));
  ExpectRoundTrip(Message::AdventureEnter("c1_r1_n0"));
  RunOp op;
  op.type = RunOpType::kBuyCard;
  op.index = 3;
  ExpectRoundTrip(Message::AdventureOp(op));
  op.type = RunOpType::kSelectBuildPath;
  op.index = 2;
  ExpectRoundTrip(Message::AdventureOp(op));
  op.type = RunOpType::kLeaveShop;
  op.index = 0;
  ExpectRoundTrip(Message::AdventureOp(op));

  ExpectRoundTrip(Message::SelectCharacter("blightscribe"));
  ExpectRoundTrip(Message::SetReady(true));
  ExpectRoundTrip(Message::PlayerCommand(Command::PlayCard(1, 3, 0)));
  ExpectRoundTrip(Message::PlayerCommand(Command::EndTurn(1)));
  ExpectRoundTrip(Message::PlayerCommand(Command::PassCard(1, 2)));
  ExpectRoundTrip(Message::PlayerCommand(Command::UseItem(1, 2, 0)));
  ExpectRoundTrip(Message::CommandRejected(RejectReason::kNotEnoughEnergy));
  ExpectRoundTrip(Message::CommandRejected(RejectReason::kTeammateHandFull));
  ExpectRoundTrip(Message::CommandRejected(RejectReason::kNoSuchItem));

  const Message update = SampleStateUpdate();
  ExpectRoundTrip(update);
  ExpectRoundTrip(Message::BattleStart(update.events, update.snapshot));
}

TEST(Message_DecodedFieldsMatch) {
  const Message lobby_in = [] {
    LobbyState lobby;
    lobby.slots[1].connected = true;
    lobby.slots[1].character_id = "blightscribe";
    lobby.slots[1].ready = true;
    lobby.encounter_id = "tome";
    lobby.notice = "无法开始战斗";
    return Message::Lobby(lobby);
  }();
  const Message lobby_out = DecodeMessage(EncodeMessage(lobby_in));
  EXPECT_FALSE(lobby_out.lobby.slots[0].connected);
  EXPECT_EQ(lobby_out.lobby.slots[1].character_id, std::string("blightscribe"));
  EXPECT_TRUE(lobby_out.lobby.slots[1].ready);
  EXPECT_EQ(lobby_out.lobby.encounter_id, std::string("tome"));
  EXPECT_EQ(lobby_out.lobby.notice, std::string("无法开始战斗"));

  const Message welcome =
      DecodeMessage(EncodeMessage(Message::Welcome(0, true)));
  EXPECT_EQ(welcome.seat, 0);
  EXPECT_TRUE(welcome.dedicated);
  const Message hosted =
      DecodeMessage(EncodeMessage(Message::Welcome(1, false)));
  EXPECT_EQ(hosted.seat, 1);
  EXPECT_FALSE(hosted.dedicated);
  // 房间号跟着握手和欢迎消息走。
  const Message hello = DecodeMessage(EncodeMessage(Message::Hello("0042")));
  EXPECT_EQ(hello.protocol_version, kProtocolVersion);
  EXPECT_EQ(hello.room_code, std::string("0042"));
  EXPECT_FALSE(hello.join_only);
  EXPECT_TRUE(DecodeMessage(EncodeMessage(Message::Hello())).room_code.empty());
  // 「只加入」的标记也跟着握手走。
  EXPECT_TRUE(
      DecodeMessage(EncodeMessage(Message::Hello("0042", true))).join_only);
  const Message roomed =
      DecodeMessage(EncodeMessage(Message::Welcome(3, true, "9001")));
  EXPECT_EQ(roomed.seat, 3);
  EXPECT_EQ(roomed.room_code, std::string("9001"));
  const Message refused =
      DecodeMessage(EncodeMessage(Message::Refused("房间已满，最多 4 人")));
  EXPECT_EQ(refused.type, MessageType::kRefused);
  EXPECT_EQ(refused.text, std::string("房间已满，最多 4 人"));
  // 位置只有 0 到 3：别的数字说明数据坏了，不能拿去当数组下标。
  EXPECT_THROW(
      DecodeMessage(EncodeMessage(Message::Welcome(kMaxPlayers, true))),
      DecodeError);
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::Welcome(-1, true))),
               DecodeError);

  const Message encounter =
      DecodeMessage(EncodeMessage(Message::SelectEncounter("abyss")));
  EXPECT_EQ(encounter.encounter_id, std::string("abyss"));

  const Message command = DecodeMessage(
      EncodeMessage(Message::PlayerCommand(Command::PlayCard(1, 3, 2))));
  EXPECT_EQ(command.command.type, CommandType::kPlayCard);
  EXPECT_EQ(command.command.player, 1);
  EXPECT_EQ(command.command.hand_index, 3);
  EXPECT_EQ(command.command.target_index, 2);

  const Message update_in = SampleStateUpdate();
  const Message update = DecodeMessage(EncodeMessage(update_in));
  EXPECT_EQ(update.events.size(), update_in.events.size());
  EXPECT_EQ(update.events.back().sequence, update_in.events.back().sequence);
  EXPECT_EQ(update.snapshot.phase, BattlePhase::kPlayerTurn);
  EXPECT_EQ(update.snapshot.players.size(), 2u);
  EXPECT_EQ(update.snapshot.players[0].name, std::string("房主"));
  EXPECT_EQ(update.snapshot.players[0].block, 5);
  EXPECT_EQ(update.snapshot.players[1].hand.size(), 4u);
  EXPECT_EQ(update.snapshot.enemies[0].poison, 4);
  EXPECT_EQ(update.snapshot.enemies[0].intent.damage, 4);
  EXPECT_EQ(update.snapshot.enemies[0].intent.target_player, kNoTarget);
}

// 用正式内容打出来的一份状态：手里有废牌，敌人带晕墨和纸裂，场上有
// 召唤出来的敌人，意图里有「特殊招式」和「削弱」。
Message SampleExpansionUpdate() {
  const GameContent& content = GameContent::Instance();
  PlayerSetup host;
  host.character_id = "inkguard";
  host.deck_ids = {"pause_stroke", "ink_screen", "hidden_edge", "burn_boats"};
  PlayerSetup guest;
  guest.character_id = "blightscribe";
  guest.deck_ids = {"veil", "corrode+"};
  std::unique_ptr<Battle> battle =
      content.CreateBattle({host, guest}, {"seal_strip", "rubbing_shade"}, 7);
  battle->Start();
  battle->Execute(Command::EndTurn(0));
  battle->Execute(Command::EndTurn(1));  // 封条给每人塞一张污页，拓影施加纸裂
  // 破釜带「消耗」，用来检查消耗堆和消耗事件能传过去。
  battle->Execute(Command::PlayCard(0, HandIndex(*battle, "burn_boats", 0)));
  battle->Execute(Command::PlayCard(0, HandIndex(*battle, "hidden_edge", 0)));
  battle->Execute(
      Command::PlayCard(0, HandIndex(*battle, "pause_stroke", 0), 0));
  battle->Execute(Command::PlayCard(0, HandIndex(*battle, "ink_screen", 0)));
  return Message::StateUpdate(battle->log().events(), battle->Snapshot());
}

TEST(Message_ExpansionFieldsSurviveTheTrip) {
  const Message in = SampleExpansionUpdate();
  ExpectRoundTrip(in);
  const Message out = DecodeMessage(EncodeMessage(in));
  EXPECT_TRUE(SameSnapshot(out.snapshot, in.snapshot));

  const PlayerSnapshot& host = out.snapshot.players[0];
  EXPECT_EQ(host.strength, 2);
  EXPECT_EQ(host.exhaust_pile_size, 1);
  // 版本 6：三个牌堆里的牌也传过去了。破釜进了消耗堆。
  EXPECT_EQ(host.exhaust_pile_ids.size(), 1u);
  EXPECT_EQ(host.exhaust_pile_ids[0], std::string("burn_boats"));
  EXPECT_TRUE(host.discard_pile_ids == in.snapshot.players[0].discard_pile_ids);
  EXPECT_TRUE(host.draw_pile_ids == in.snapshot.players[0].draw_pile_ids);
  EXPECT_EQ(host.discard_pile_ids.size(),
            static_cast<std::size_t>(host.discard_pile_size));
  EXPECT_EQ(host.fracture, in.snapshot.players[0].fracture);
  EXPECT_EQ(host.fracture + out.snapshot.players[1].fracture, 1);
  // 手里剩下的那张是污页：废牌，不能打出。
  EXPECT_EQ(host.hand.size(), 1u);
  EXPECT_EQ(host.hand[0].id, std::string("blot_page"));
  EXPECT_TRUE(host.hand[0].type == CardType::kStatus);
  EXPECT_TRUE(host.hand[0].rarity == CardRarity::kSpecial);
  EXPECT_FALSE(host.hand[0].playable);
  bool saw_upgraded = false;
  for (const CardSnapshot& card : out.snapshot.players[1].hand) {
    saw_upgraded = saw_upgraded || (card.upgraded && card.id == "corrode+");
  }
  EXPECT_TRUE(saw_upgraded);

  const EnemySnapshot& strip = out.snapshot.enemies[0];
  EXPECT_EQ(strip.fracture, 2);
  EXPECT_EQ(strip.daze, 1);
  EXPECT_EQ(out.snapshot.enemies[1].daze, 1);
  EXPECT_EQ(strip.intent.name, in.snapshot.enemies[0].intent.name);
  // 抽打 8，晕墨后 6；打的如果正好是带纸裂的那名玩家，再变成 9。
  EXPECT_EQ(strip.intent.damage, in.snapshot.enemies[0].intent.damage);
  EXPECT_TRUE(strip.intent.damage == 6 || strip.intent.damage == 9);
  const Intent& rubbing = out.snapshot.enemies[1].intent;
  EXPECT_EQ(rubbing.name, std::string("重拓"));

  bool saw_cards_added = false;
  bool saw_exhausted = false;
  for (const BattleEvent& event : out.events) {
    saw_cards_added = saw_cards_added || event.type == EventType::kCardsAdded;
    saw_exhausted = saw_exhausted || event.type == EventType::kCardExhausted;
  }
  EXPECT_TRUE(saw_cards_added);
  EXPECT_TRUE(saw_exhausted);
}

TEST(Message_SpecialAndDebuffIntentsRoundTrip) {
  BattleSnapshot snapshot;
  snapshot.phase = BattlePhase::kPlayerTurn;
  snapshot.enemies.resize(2);
  snapshot.enemies[0].intent.type = IntentType::kSpecial;
  snapshot.enemies[0].intent.name = "封缄";
  snapshot.enemies[0].intent.special = "塞入 1 张污页";
  snapshot.enemies[0].intent.block = 6;
  snapshot.enemies[1].intent.type = IntentType::kDebuff;
  snapshot.enemies[1].intent.damage = 4;
  snapshot.enemies[1].intent.debuff = StatusType::kFracture;
  snapshot.enemies[1].intent.debuff_stacks = 2;
  const Message in = Message::StateUpdate({}, snapshot);
  const Message out = DecodeMessage(EncodeMessage(in));
  EXPECT_TRUE(out.snapshot.enemies[0].intent.type == IntentType::kSpecial);
  EXPECT_EQ(out.snapshot.enemies[0].intent.special,
            std::string("塞入 1 张污页"));
  EXPECT_EQ(out.snapshot.enemies[0].intent.block, 6);
  EXPECT_TRUE(out.snapshot.enemies[1].intent.type == IntentType::kDebuff);
  EXPECT_TRUE(out.snapshot.enemies[1].intent.debuff == StatusType::kFracture);
  EXPECT_EQ(out.snapshot.enemies[1].intent.debuff_stacks, 2);
}

// 「成字」和「递牌」：用正式内容开一场双人战斗，递一张牌，再写一笔。
Message SampleCopybookUpdate() {
  const GameContent& content = GameContent::Instance();
  PlayerSetup host;
  host.character_id = "inkguard";
  host.deck_ids = {"paper_press", "brushstroke", "guard_strike", "grind_ink"};
  PlayerSetup guest;
  guest.character_id = "blightscribe";
  guest.deck_ids = {"needle", "sidestep", "corrode", "detonate", "trace_copy"};
  std::unique_ptr<Battle> battle =
      content.CreateBattle({host, guest}, {"paper_wraith"}, 7);
  battle->Start();
  battle->Execute(Command::PassCard(0, HandIndex(*battle, "paper_press", 0)));
  battle->Execute(Command::PlayCard(1, HandIndex(*battle, "trace_copy", 1)));
  return Message::StateUpdate(battle->log().events(), battle->Snapshot());
}

TEST(Message_RejectsOutOfRoomAndSelfPassSenders) {
  Message update = SampleCopybookUpdate();
  CardSnapshot& card = update.snapshot.players[1].hand.back();
  for (int invalid : {-2, 1, 2, 99}) {
    card.passed_by = invalid;
    EXPECT_THROW(DecodeMessage(EncodeMessage(update)), DecodeError);
  }
}

TEST(Message_CopybookStrokesAndPassedCardSurviveTheTrip) {
  EXPECT_EQ(kProtocolVersion, 16);
  const Message in = SampleCopybookUpdate();
  ExpectRoundTrip(in);
  const Message out = DecodeMessage(EncodeMessage(in));
  EXPECT_TRUE(SameSnapshot(out.snapshot, in.snapshot));

  const CopybookSnapshot& copybook = out.snapshot.copybook;
  EXPECT_TRUE(copybook.active);
  EXPECT_EQ(copybook.progress, 1);  // 「描红」写了一笔
  EXPECT_EQ(copybook.current.name, in.snapshot.copybook.current.name);
  EXPECT_TRUE(copybook.current.strokes == in.snapshot.copybook.current.strokes);
  EXPECT_TRUE(copybook.current.strokes.size() >= 2u);
  EXPECT_EQ(copybook.current.effect, in.snapshot.copybook.current.effect);
  EXPECT_FALSE(copybook.next.name.empty());
  EXPECT_TRUE(copybook.next.strokes == in.snapshot.copybook.next.strokes);
  EXPECT_EQ(copybook.completed_count, 0);

  // 递牌：房主少一张，客机手里多了一张带「横」的镇纸。
  EXPECT_TRUE(out.snapshot.players[0].passed_card);
  EXPECT_FALSE(out.snapshot.players[1].passed_card);
  EXPECT_EQ(out.snapshot.players[0].cards_played, 0);
  EXPECT_EQ(out.snapshot.players[1].cards_played, 1);
  EXPECT_EQ(out.snapshot.players[0].hand.size(), 3u);
  EXPECT_EQ(out.snapshot.players[0].pass_skill, "护墨");
  EXPECT_EQ(out.snapshot.players[1].pass_skill, "引毒");
  EXPECT_FALSE(out.snapshot.players[1].assist_used);
  const int passed = HandIndexIn(out.snapshot, 1, "paper_press");
  EXPECT_TRUE(passed >= 0);
  if (passed >= 0) {
    EXPECT_EQ(out.snapshot.players[1].hand[static_cast<std::size_t>(passed)].passed_by, 0);
    EXPECT_TRUE(
        out.snapshot.players[1].hand[static_cast<std::size_t>(passed)].stroke ==
        Stroke::kHeng);
  }
  for (const CardSnapshot& card : out.snapshot.players[0].hand) {
    EXPECT_TRUE(card.stroke != Stroke::kNone);
  }

  bool saw_passed = false;
  bool saw_stroke = false;
  bool saw_changed = false;
  for (const BattleEvent& event : out.events) {
    saw_passed = saw_passed || event.type == EventType::kCardPassed;
    saw_stroke = saw_stroke || event.type == EventType::kGlyphStroke;
    saw_changed = saw_changed || event.type == EventType::kGlyphChanged;
  }
  EXPECT_TRUE(saw_passed);
  EXPECT_TRUE(saw_stroke);
  EXPECT_TRUE(saw_changed);

  const Message command = DecodeMessage(
      EncodeMessage(Message::PlayerCommand(Command::PassCard(1, 2))));
  EXPECT_EQ(command.command.type, CommandType::kPassCard);
  EXPECT_EQ(command.command.hand_index, 2);
  const Message rejected = DecodeMessage(
      EncodeMessage(Message::CommandRejected(RejectReason::kAlreadyPassed)));
  EXPECT_EQ(rejected.reject_reason, RejectReason::kAlreadyPassed);
}

TEST(Message_ItemsAndItemUseSurviveTheTrip) {
  // 联机练习战里两人各带两颗墨丸；房主用掉一颗朱砂丸之后的状态更新。
  std::unique_ptr<Battle> battle =
      GameContent::Instance().CreateEncounterBattle(
          {"inkguard", "blightscribe"}, "floor1", 7, {"房主", "客机"});
  battle->Start();
  battle->Execute(Command::UseItem(0, 0, 0));
  const Message in =
      Message::StateUpdate(battle->log().events(), battle->Snapshot());
  ExpectRoundTrip(in);
  const Message out = DecodeMessage(EncodeMessage(in));
  EXPECT_EQ(out.snapshot.players[0].items.size(), 1u);
  EXPECT_EQ(out.snapshot.players[1].items.size(), 2u);
  const ItemSnapshot& item = out.snapshot.players[1].items[0];
  EXPECT_EQ(item.id, in.snapshot.players[1].items[0].id);
  EXPECT_EQ(item.name, std::string("朱砂丸"));
  EXPECT_FALSE(item.description.empty());
  EXPECT_TRUE(item.target_type == TargetType::kSingleEnemy);
  bool saw_item = false;
  for (const BattleEvent& event : out.events) {
    saw_item = saw_item || event.type == EventType::kItemUsed;
  }
  EXPECT_TRUE(saw_item);

  const Message command = DecodeMessage(
      EncodeMessage(Message::PlayerCommand(Command::UseItem(1, 2, 0))));
  EXPECT_EQ(command.command.type, CommandType::kUseItem);
  EXPECT_EQ(command.command.hand_index, 2);
  EXPECT_EQ(command.command.target_index, 0);
}

TEST(Message_EmptyCopybookRoundTrips) {
  // 没有启用「成字」的战斗：字帖是空的，照样能编解码。
  const Message in = SampleStateUpdate();
  EXPECT_FALSE(in.snapshot.copybook.active);
  const Message out = DecodeMessage(EncodeMessage(in));
  EXPECT_FALSE(out.snapshot.copybook.active);
  EXPECT_TRUE(out.snapshot.copybook.current.strokes.empty());
}

TEST(Message_RejectsCopybookProgressBeyondTheGlyph) {
  BattleSnapshot snapshot;
  snapshot.copybook.active = true;
  snapshot.copybook.current.name = "十";
  snapshot.copybook.current.strokes = {Stroke::kHeng, Stroke::kShu};
  snapshot.copybook.progress = 2;
  EXPECT_EQ(DecodeMessage(EncodeMessage(Message::StateUpdate({}, snapshot)))
                .snapshot.copybook.progress,
            2);
  snapshot.copybook.progress = 3;
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::StateUpdate({}, snapshot))),
               DecodeError);
  snapshot.copybook.progress = -1;
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::StateUpdate({}, snapshot))),
               DecodeError);
}

TEST(Message_RoomCodeIsFourDigitsOrEmpty) {
  EXPECT_TRUE(IsValidRoomCode(""));
  EXPECT_TRUE(IsValidRoomCode("0000"));
  EXPECT_TRUE(IsValidRoomCode("9999"));
  EXPECT_FALSE(IsValidRoomCode("123"));
  EXPECT_FALSE(IsValidRoomCode("12345"));
  EXPECT_FALSE(IsValidRoomCode("12a4"));
  EXPECT_FALSE(IsValidRoomCode("12 4"));
  EXPECT_FALSE(IsValidRoomCode("-123"));
  // 不合规矩的房间号在解码时就被挡下，到不了房间那一层。
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::Hello("12a4"))),
               DecodeError);
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::Hello("123456"))),
               DecodeError);
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::Welcome(0, true, "abcd"))),
               DecodeError);
}

TEST(Message_HelloFromAnotherVersionStillDecodes) {
  // 别的版本的握手后面跟着什么不一定：只读到版本号为止，交给会话去拒绝，
  // 而不是当成坏数据（那样对面连原因都收不到）。
  ByteWriter old_hello;
  old_hello.WriteU8(static_cast<std::uint8_t>(MessageType::kHello));
  old_hello.WriteI32(kProtocolVersion - 1);
  const Message old_version = DecodeMessage(old_hello.bytes());
  EXPECT_EQ(old_version.type, MessageType::kHello);
  EXPECT_EQ(old_version.protocol_version, kProtocolVersion - 1);

  ByteWriter new_hello;
  new_hello.WriteU8(static_cast<std::uint8_t>(MessageType::kHello));
  new_hello.WriteI32(kProtocolVersion + 1);
  new_hello.WriteString("whatever comes next");
  new_hello.WriteI32(12345);
  const Message new_version = DecodeMessage(new_hello.bytes());
  EXPECT_EQ(new_version.protocol_version, kProtocolVersion + 1);
  EXPECT_TRUE(new_version.room_code.empty());
}

TEST(Lobby_ProgressOnlyCountsPresentPlayersWithCharacters) {
  LobbyState lobby;
  lobby.slots[0].ready = true;
  lobby.slots[1].connected = true;
  lobby.slots[1].ready = true;
  EXPECT_EQ(lobby.ReadyCount(), 0);
  lobby.slots[1].character_id = "inkguard";
  EXPECT_EQ(lobby.ReadyCount(), 1);
  EXPECT_FALSE(lobby.EveryoneReady());
  lobby.slots[2] = lobby.slots[1];
  EXPECT_TRUE(lobby.EveryoneReady());
  lobby.slots[2].connected = false;
  EXPECT_EQ(lobby.ReadyCount(), 1);
}

TEST(Lobby_EveryoneReadyNeedsTwoAndCountsOnlyThosePresent) {
  LobbyState lobby;
  EXPECT_FALSE(lobby.EveryoneReady());
  lobby.slots[0].connected = true;
  lobby.slots[0].character_id = "inkguard";
  lobby.slots[0].ready = true;
  EXPECT_FALSE(lobby.EveryoneReady());  // 一个人不开战
  lobby.slots[1].connected = true;
  lobby.slots[1].character_id = "blightscribe";
  EXPECT_FALSE(lobby.EveryoneReady());
  lobby.slots[1].ready = true;
  EXPECT_TRUE(lobby.EveryoneReady());  // 空着的两个位置不用等
  EXPECT_EQ(lobby.ConnectedCount(), 2);
  lobby.slots[2].connected = true;
  EXPECT_FALSE(lobby.EveryoneReady());  // 第三个人还没选角色
  lobby.slots[2].character_id = "inkguard";
  lobby.slots[2].ready = true;
  lobby.slots[3] = lobby.slots[2];
  EXPECT_TRUE(lobby.EveryoneReady());
  EXPECT_EQ(lobby.ConnectedCount(), 4);
}

TEST(Message_RejectsGarbage) {
  EXPECT_THROW(DecodeMessage(""), DecodeError);
  EXPECT_THROW(DecodeMessage(std::string("\x00", 1)), DecodeError);
  EXPECT_THROW(DecodeMessage(std::string("\x63", 1)), DecodeError);

  // 合法消息后面多出一个字节。
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::SetReady(true)) + "x"),
               DecodeError);

  // 枚举值越界：把拒绝原因改成 200。
  std::string rejected =
      EncodeMessage(Message::CommandRejected(RejectReason::kNone));
  rejected[1] = static_cast<char>(200);
  EXPECT_THROW(DecodeMessage(rejected), DecodeError);
}

TEST(Message_AdventureFieldsSurviveTheTrip) {
  const Message start = DecodeMessage(EncodeMessage(
      Message::AdventureStart(4000000000u, 1, {"inkguard", "blightscribe"})));
  // 种子用满了 32 位也原样回来。
  EXPECT_TRUE(start.seed == 4000000000u);
  EXPECT_EQ(start.difficulty, 1);
  EXPECT_EQ(start.character_ids.size(), 2u);
  EXPECT_EQ(start.character_ids[1], std::string("blightscribe"));

  PartyState party;
  party.leader = 1;
  PartyMember member;
  member.present = true;
  member.name = "蚀师";
  member.hp = 7;
  member.max_hp = 60;
  member.gold = 123;
  member.phase = RunPhase::kChoosingReward;
  member.vote = "node";
  party.members.assign(2, member);
  const Message state =
      DecodeMessage(EncodeMessage(Message::AdventureState(party)));
  EXPECT_EQ(state.party.members.size(), 2u);
  EXPECT_EQ(state.party.leader, 1);
  EXPECT_EQ(state.party.members[1].hp, 7);
  EXPECT_EQ(state.party.members[1].gold, 123);
  EXPECT_TRUE(state.party.members[1].phase == RunPhase::kChoosingReward);
  EXPECT_EQ(state.party.members[1].vote, std::string("node"));

  RunOp op;
  op.type = RunOpType::kRestUpgrade;
  op.index = 9;
  const Message sent = DecodeMessage(EncodeMessage(Message::AdventureOp(op)));
  EXPECT_TRUE(sent.op.type == RunOpType::kRestUpgrade);
  EXPECT_EQ(sent.op.index, 9);
}

TEST(Message_BadAdventureDataIsRejected) {
  // 一局冒险至少一个人，最多 kMaxPlayers 个人。
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::AdventureStart(1, 0, {}))),
               DecodeError);
  EXPECT_THROW(
      DecodeMessage(EncodeMessage(Message::AdventureStart(
          1, 0, {"a", "b", "c", "d", "e"}))),
      DecodeError);
  PartyState party;
  party.members.resize(5);
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::AdventureState(party))),
               DecodeError);
  party.members.resize(2);
  party.leader = 9;
  EXPECT_THROW(DecodeMessage(EncodeMessage(Message::AdventureState(party))),
               DecodeError);
  // 操作类型越界。
  RunOp op;
  std::string bytes = EncodeMessage(Message::AdventureOp(op));
  bytes[1] = static_cast<char>(200);
  EXPECT_THROW(DecodeMessage(bytes), DecodeError);
}

TEST(Message_EveryTruncationIsRejectedCleanly) {
  // 把一条完整的状态消息从任意位置截断，都必须抛出 DecodeError，
  // 不能崩溃，也不能当成合法消息。
  const std::string bytes = EncodeMessage(SampleStateUpdate());
  EXPECT_TRUE(bytes.size() > 200);
  int rejected = 0;
  for (std::size_t length = 0; length < bytes.size(); ++length) {
    try {
      DecodeMessage(bytes.substr(0, length));
    } catch (const DecodeError&) {
      ++rejected;
    }
  }
  EXPECT_EQ(rejected, static_cast<int>(bytes.size()));
}

TEST(Frame_ReassemblesMessagesFromArbitraryChunks) {
  const std::string first = EncodeMessage(Message::SetReady(true));
  const std::string second = EncodeMessage(SampleStateUpdate());
  const std::string stream = MakeFrame(first) + MakeFrame(second);

  // 一个字节一个字节地喂进去。
  FrameAssembler slow;
  std::vector<std::string> frames;
  std::string payload;
  for (char byte : stream) {
    slow.Append(&byte, 1);
    while (slow.Next(&payload)) {
      frames.push_back(payload);
    }
  }
  EXPECT_EQ(frames.size(), 2u);
  EXPECT_TRUE(frames[0] == first);
  EXPECT_TRUE(frames[1] == second);

  // 两条消息一次全到。
  FrameAssembler fast;
  fast.Append(stream.data(), stream.size());
  EXPECT_TRUE(fast.Next(&payload));
  EXPECT_TRUE(payload == first);
  EXPECT_TRUE(fast.Next(&payload));
  EXPECT_TRUE(payload == second);
  EXPECT_FALSE(fast.Next(&payload));
}

TEST(Frame_EmptyPayloadIsAllowed) {
  FrameAssembler assembler;
  const std::string frame = MakeFrame("");
  assembler.Append(frame.data(), frame.size());
  std::string payload = "old";
  EXPECT_TRUE(assembler.Next(&payload));
  EXPECT_TRUE(payload.empty());
}

TEST(Frame_RejectsBadLength) {
  std::string payload;
  FrameAssembler negative;
  negative.Append("\xff\xff\xff\xff", 4);
  EXPECT_THROW(negative.Next(&payload), DecodeError);

  FrameAssembler huge;
  huge.Append("\x7f\x00\x00\x00", 4);
  EXPECT_THROW(huge.Next(&payload), DecodeError);

  EXPECT_THROW(MakeFrame(std::string(kMaxFrameSize + 1, 'x')),
               std::length_error);
}

}  // namespace
