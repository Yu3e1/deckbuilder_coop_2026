#include "net/message.h"

#include <utility>

#include "net/byte_buffer.h"

namespace deckbuilder {

namespace {

// 各种列表长度的上限，远大于正常值，只为挡住坏数据。
constexpr std::size_t kMaxListSize = 4096;
// 一个字最多几笔。现有的字最多 5 笔，留一点余量。
constexpr std::size_t kMaxGlyphStrokes = 32;

// 读取一个枚举值，并检查它没有超过该枚举的最后一项。
// 写成模板是因为每种枚举的检查方式完全一样。
// 注意：给枚举追加新值时，要同步修改调用处传入的 last。
template <typename Enum>
Enum ReadEnum(ByteReader& reader, Enum last) {
  const std::uint8_t value = reader.ReadU8();
  if (value > static_cast<std::uint8_t>(last)) {
    throw DecodeError("enum value out of range");
  }
  return static_cast<Enum>(value);
}

template <typename Enum>
void WriteEnum(ByteWriter& writer, Enum value) {
  writer.WriteU8(static_cast<std::uint8_t>(value));
}

// ---- 各个结构体的读写，写和读的字段顺序必须完全一致 ----

void WriteCommand(ByteWriter& writer, const Command& command) {
  WriteEnum(writer, command.type);
  writer.WriteI32(command.player);
  writer.WriteI32(command.hand_index);
  writer.WriteI32(command.target_index);
}

Command ReadCommand(ByteReader& reader) {
  Command command;
  command.type = ReadEnum(reader, CommandType::kUseItem);
  command.player = reader.ReadI32();
  command.hand_index = reader.ReadI32();
  command.target_index = reader.ReadI32();
  return command;
}

void WriteEvent(ByteWriter& writer, const BattleEvent& event) {
  writer.WriteI32(event.sequence);
  WriteEnum(writer, event.type);
  writer.WriteString(event.source);
  writer.WriteString(event.target);
  writer.WriteI32(event.value);
  writer.WriteString(event.detail);
}

BattleEvent ReadEvent(ByteReader& reader) {
  BattleEvent event;
  event.sequence = reader.ReadI32();
  event.type = ReadEnum(reader, EventType::kBattleEnd);
  event.source = reader.ReadString();
  event.target = reader.ReadString();
  event.value = reader.ReadI32();
  event.detail = reader.ReadString();
  return event;
}

void WriteCard(ByteWriter& writer, const CardSnapshot& card) {
  writer.WriteString(card.id);
  writer.WriteString(card.name);
  writer.WriteString(card.description);
  writer.WriteI32(card.cost);
  WriteEnum(writer, card.type);
  WriteEnum(writer, card.target_type);
  WriteEnum(writer, card.rarity);
  writer.WriteBool(card.upgraded);
  writer.WriteBool(card.playable);
  WriteEnum(writer, card.stroke);
  writer.WriteI32(card.passed_by);
}

CardSnapshot ReadCard(ByteReader& reader) {
  CardSnapshot card;
  card.id = reader.ReadString();
  card.name = reader.ReadString();
  card.description = reader.ReadString();
  card.cost = reader.ReadI32();
  card.type = ReadEnum(reader, CardType::kStatus);
  card.target_type = ReadEnum(reader, TargetType::kAlly);
  card.rarity = ReadEnum(reader, CardRarity::kSpecial);
  card.upgraded = reader.ReadBool();
  card.playable = reader.ReadBool();
  card.stroke = ReadEnum(reader, Stroke::kDian);
  card.passed_by = reader.ReadI32();
  return card;
}

void WriteRelic(ByteWriter& writer, const RelicSnapshot& relic) {
  writer.WriteString(relic.id);
  writer.WriteString(relic.name);
  writer.WriteString(relic.description);
}

RelicSnapshot ReadRelic(ByteReader& reader) {
  RelicSnapshot relic;
  relic.id = reader.ReadString();
  relic.name = reader.ReadString();
  relic.description = reader.ReadString();
  return relic;
}

void WriteIds(ByteWriter& writer, const std::vector<std::string>& ids) {
  writer.WriteCount(ids.size());
  for (const std::string& id : ids) {
    writer.WriteString(id);
  }
}

std::vector<std::string> ReadIds(ByteReader& reader) {
  std::vector<std::string> ids;
  const std::size_t count = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < count; ++i) {
    ids.push_back(reader.ReadString());
  }
  return ids;
}

void WritePlayer(ByteWriter& writer, const PlayerSnapshot& player) {
  writer.WriteString(player.character_id);
  writer.WriteString(player.name);
  writer.WriteI32(player.hp);
  writer.WriteI32(player.max_hp);
  writer.WriteI32(player.block);
  writer.WriteI32(player.poison);
  writer.WriteI32(player.strength);
  writer.WriteI32(player.daze);
  writer.WriteI32(player.fracture);
  writer.WriteI32(player.energy);
  writer.WriteBool(player.alive);
  writer.WriteBool(player.ended_turn);
  writer.WriteI32(player.cards_played);
  writer.WriteBool(player.passed_card);
  writer.WriteBool(player.assist_used);
  writer.WriteString(player.pass_skill);
  writer.WriteString(player.pass_effect);
  writer.WriteCount(player.hand.size());
  for (const CardSnapshot& card : player.hand) {
    WriteCard(writer, card);
  }
  writer.WriteI32(player.draw_pile_size);
  writer.WriteI32(player.discard_pile_size);
  writer.WriteI32(player.exhaust_pile_size);
  WriteIds(writer, player.draw_pile_ids);
  WriteIds(writer, player.discard_pile_ids);
  WriteIds(writer, player.exhaust_pile_ids);
  writer.WriteCount(player.items.size());
  for (const ItemSnapshot& item : player.items) {
    writer.WriteString(item.id);
    writer.WriteString(item.name);
    writer.WriteString(item.description);
    WriteEnum(writer, item.target_type);
  }
  writer.WriteCount(player.relics.size());
  for (const RelicSnapshot& relic : player.relics) {
    WriteRelic(writer, relic);
  }
}

PlayerSnapshot ReadPlayer(ByteReader& reader) {
  PlayerSnapshot player;
  player.character_id = reader.ReadString();
  player.name = reader.ReadString();
  player.hp = reader.ReadI32();
  player.max_hp = reader.ReadI32();
  player.block = reader.ReadI32();
  player.poison = reader.ReadI32();
  player.strength = reader.ReadI32();
  player.daze = reader.ReadI32();
  player.fracture = reader.ReadI32();
  player.energy = reader.ReadI32();
  player.alive = reader.ReadBool();
  player.ended_turn = reader.ReadBool();
  player.cards_played = reader.ReadI32();
  player.passed_card = reader.ReadBool();
  player.assist_used = reader.ReadBool();
  player.pass_skill = reader.ReadString();
  player.pass_effect = reader.ReadString();
  const std::size_t hand_size = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < hand_size; ++i) {
    player.hand.push_back(ReadCard(reader));
  }
  player.draw_pile_size = reader.ReadI32();
  player.discard_pile_size = reader.ReadI32();
  player.exhaust_pile_size = reader.ReadI32();
  player.draw_pile_ids = ReadIds(reader);
  player.discard_pile_ids = ReadIds(reader);
  player.exhaust_pile_ids = ReadIds(reader);
  const std::size_t item_count = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < item_count; ++i) {
    ItemSnapshot item;
    item.id = reader.ReadString();
    item.name = reader.ReadString();
    item.description = reader.ReadString();
    item.target_type = ReadEnum(reader, TargetType::kAlly);
    player.items.push_back(std::move(item));
  }
  const std::size_t relic_count = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < relic_count; ++i) {
    player.relics.push_back(ReadRelic(reader));
  }
  return player;
}

void WriteIntent(ByteWriter& writer, const Intent& intent) {
  WriteEnum(writer, intent.type);
  writer.WriteString(intent.name);
  writer.WriteI32(intent.damage);
  writer.WriteI32(intent.hits);
  writer.WriteI32(intent.block);
  writer.WriteI32(intent.strength);
  WriteEnum(writer, intent.debuff);
  writer.WriteI32(intent.debuff_stacks);
  writer.WriteString(intent.special);
  writer.WriteI32(intent.target_player);
}

Intent ReadIntent(ByteReader& reader) {
  Intent intent;
  intent.type = ReadEnum(reader, IntentType::kSpecial);
  intent.name = reader.ReadString();
  intent.damage = reader.ReadI32();
  intent.hits = reader.ReadI32();
  intent.block = reader.ReadI32();
  intent.strength = reader.ReadI32();
  intent.debuff = ReadEnum(reader, StatusType::kNextTurnDraw);
  intent.debuff_stacks = reader.ReadI32();
  intent.special = reader.ReadString();
  intent.target_player = reader.ReadI32();
  return intent;
}

void WriteEnemy(ByteWriter& writer, const EnemySnapshot& enemy) {
  writer.WriteString(enemy.id);
  writer.WriteString(enemy.name);
  writer.WriteI32(enemy.hp);
  writer.WriteI32(enemy.max_hp);
  writer.WriteI32(enemy.block);
  writer.WriteI32(enemy.poison);
  writer.WriteI32(enemy.strength);
  writer.WriteI32(enemy.daze);
  writer.WriteI32(enemy.fracture);
  writer.WriteBool(enemy.alive);
  WriteIntent(writer, enemy.intent);
  WriteEnum(writer, enemy.boss_state);
}

EnemySnapshot ReadEnemy(ByteReader& reader) {
  EnemySnapshot enemy;
  enemy.id = reader.ReadString();
  enemy.name = reader.ReadString();
  enemy.hp = reader.ReadI32();
  enemy.max_hp = reader.ReadI32();
  enemy.block = reader.ReadI32();
  enemy.poison = reader.ReadI32();
  enemy.strength = reader.ReadI32();
  enemy.daze = reader.ReadI32();
  enemy.fracture = reader.ReadI32();
  enemy.alive = reader.ReadBool();
  enemy.intent = ReadIntent(reader);
  enemy.boss_state = ReadEnum(reader, BossState::kSealBroken);
  return enemy;
}

void WriteGlyph(ByteWriter& writer, const GlyphSnapshot& glyph) {
  writer.WriteString(glyph.name);
  writer.WriteCount(glyph.strokes.size());
  for (const Stroke stroke : glyph.strokes) {
    WriteEnum(writer, stroke);
  }
  writer.WriteString(glyph.effect);
}

GlyphSnapshot ReadGlyph(ByteReader& reader) {
  GlyphSnapshot glyph;
  glyph.name = reader.ReadString();
  const std::size_t stroke_count = reader.ReadCount(kMaxGlyphStrokes);
  for (std::size_t i = 0; i < stroke_count; ++i) {
    glyph.strokes.push_back(ReadEnum(reader, Stroke::kDian));
  }
  glyph.effect = reader.ReadString();
  return glyph;
}

void WriteCopybook(ByteWriter& writer, const CopybookSnapshot& copybook) {
  writer.WriteBool(copybook.active);
  WriteGlyph(writer, copybook.current);
  writer.WriteI32(copybook.progress);
  WriteGlyph(writer, copybook.next);
  writer.WriteI32(copybook.completed_count);
}

CopybookSnapshot ReadCopybook(ByteReader& reader) {
  CopybookSnapshot copybook;
  copybook.active = reader.ReadBool();
  copybook.current = ReadGlyph(reader);
  copybook.progress = reader.ReadI32();
  copybook.next = ReadGlyph(reader);
  copybook.completed_count = reader.ReadI32();
  // 进度不能超出这个字的笔画数：界面按进度给笔画上色，越界就是坏数据。
  if (copybook.progress < 0 || static_cast<std::size_t>(copybook.progress) >
                                   copybook.current.strokes.size()) {
    throw DecodeError("copybook progress out of range");
  }
  return copybook;
}

void WriteSnapshot(ByteWriter& writer, const BattleSnapshot& snapshot) {
  WriteEnum(writer, snapshot.phase);
  writer.WriteI32(snapshot.turn_number);
  writer.WriteI32(snapshot.last_event_sequence);
  writer.WriteCount(snapshot.players.size());
  for (const PlayerSnapshot& player : snapshot.players) {
    WritePlayer(writer, player);
  }
  writer.WriteCount(snapshot.enemies.size());
  for (const EnemySnapshot& enemy : snapshot.enemies) {
    WriteEnemy(writer, enemy);
  }
  WriteCopybook(writer, snapshot.copybook);
}

BattleSnapshot ReadSnapshot(ByteReader& reader) {
  BattleSnapshot snapshot;
  snapshot.phase = ReadEnum(reader, BattlePhase::kDefeat);
  snapshot.turn_number = reader.ReadI32();
  snapshot.last_event_sequence = reader.ReadI32();
  const std::size_t player_count = reader.ReadCount(kMaxPlayers);
  for (std::size_t i = 0; i < player_count; ++i) {
    PlayerSnapshot player = ReadPlayer(reader);
    for (const CardSnapshot& card : player.hand) {
      if (card.passed_by != kNoTarget &&
          (card.passed_by < 0 ||
           static_cast<std::size_t>(card.passed_by) >= player_count ||
           static_cast<std::size_t>(card.passed_by) == i)) {
        throw DecodeError("invalid pass sender");
      }
    }
    snapshot.players.push_back(std::move(player));
  }
  const std::size_t enemy_count = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < enemy_count; ++i) {
    snapshot.enemies.push_back(ReadEnemy(reader));
  }
  snapshot.copybook = ReadCopybook(reader);
  return snapshot;
}

void WriteEventsAndSnapshot(ByteWriter& writer, const Message& message) {
  writer.WriteCount(message.events.size());
  for (const BattleEvent& event : message.events) {
    WriteEvent(writer, event);
  }
  WriteSnapshot(writer, message.snapshot);
}

void ReadEventsAndSnapshot(ByteReader& reader, Message* message) {
  const std::size_t event_count = reader.ReadCount(kMaxListSize);
  for (std::size_t i = 0; i < event_count; ++i) {
    message->events.push_back(ReadEvent(reader));
  }
  message->snapshot = ReadSnapshot(reader);
}

void WriteParty(ByteWriter& writer, const PartyState& party) {
  writer.WriteCount(party.members.size());
  for (const PartyMember& member : party.members) {
    writer.WriteBool(member.present);
    writer.WriteString(member.character_id);
    writer.WriteString(member.name);
    writer.WriteI32(member.hp);
    writer.WriteI32(member.max_hp);
    writer.WriteI32(member.gold);
    WriteEnum(writer, member.phase);
    writer.WriteString(member.vote);
  }
  writer.WriteI32(party.leader);
}

PartyState ReadParty(ByteReader& reader) {
  PartyState party;
  const std::size_t count = reader.ReadCount(kMaxPlayers);
  for (std::size_t i = 0; i < count; ++i) {
    PartyMember member;
    member.present = reader.ReadBool();
    member.character_id = reader.ReadString();
    member.name = reader.ReadString();
    member.hp = reader.ReadI32();
    member.max_hp = reader.ReadI32();
    member.gold = reader.ReadI32();
    member.phase = ReadEnum(reader, RunPhase::kDefeat);
    member.vote = reader.ReadString();
    party.members.push_back(member);
  }
  party.leader = reader.ReadI32();
  if (party.leader < 0 || party.leader >= kMaxPlayers) {
    throw DecodeError("party leader out of range");
  }
  return party;
}

}  // namespace

int LobbyState::ConnectedCount() const {
  int count = 0;
  for (const LobbySlot& slot : slots) {
    if (slot.connected) {
      ++count;
    }
  }
  return count;
}

int LobbyState::ReadyCount() const {
  int count = 0;
  for (const LobbySlot& slot : slots) {
    if (slot.connected && !slot.character_id.empty() && slot.ready) ++count;
  }
  return count;
}

bool LobbyState::EveryoneReady() const {
  const int players = ConnectedCount();
  return players >= kMinOnlinePlayers && ReadyCount() == players;
}

bool IsValidRoomCode(const std::string& code) {
  if (code.empty()) {
    return true;
  }
  if (code.size() != static_cast<std::size_t>(kRoomCodeLength)) {
    return false;
  }
  for (const char c : code) {
    if (c < '0' || c > '9') {
      return false;
    }
  }
  return true;
}

Message Message::Hello(const std::string& room_code, bool join_only) {
  Message message;
  message.type = MessageType::kHello;
  message.room_code = room_code;
  message.join_only = join_only;
  return message;
}

Message Message::Lobby(const LobbyState& lobby) {
  Message message;
  message.type = MessageType::kLobbyState;
  message.lobby = lobby;
  return message;
}

Message Message::SelectCharacter(const std::string& character_id) {
  Message message;
  message.type = MessageType::kSelectCharacter;
  message.character_id = character_id;
  return message;
}

Message Message::SetReady(bool ready) {
  Message message;
  message.type = MessageType::kSetReady;
  message.ready = ready;
  return message;
}

Message Message::BattleStart(std::vector<BattleEvent> events,
                             BattleSnapshot snapshot) {
  Message message;
  message.type = MessageType::kBattleStart;
  message.events = std::move(events);
  message.snapshot = std::move(snapshot);
  return message;
}

Message Message::PlayerCommand(const Command& command) {
  Message message;
  message.type = MessageType::kCommand;
  message.command = command;
  return message;
}

Message Message::StateUpdate(std::vector<BattleEvent> events,
                             BattleSnapshot snapshot) {
  Message message;
  message.type = MessageType::kStateUpdate;
  message.events = std::move(events);
  message.snapshot = std::move(snapshot);
  return message;
}

Message Message::CommandRejected(RejectReason reason) {
  Message message;
  message.type = MessageType::kCommandRejected;
  message.reject_reason = reason;
  return message;
}

Message Message::Welcome(int seat, bool dedicated,
                         const std::string& room_code) {
  Message message;
  message.type = MessageType::kWelcome;
  message.seat = seat;
  message.dedicated = dedicated;
  message.room_code = room_code;
  return message;
}

Message Message::Refused(const std::string& text) {
  Message message;
  message.type = MessageType::kRefused;
  message.text = text;
  return message;
}

Message Message::SelectEncounter(const std::string& encounter_id) {
  Message message;
  message.type = MessageType::kSelectEncounter;
  message.encounter_id = encounter_id;
  return message;
}

Message Message::ReturnToLobby() {
  Message message;
  message.type = MessageType::kReturnToLobby;
  return message;
}

Message Message::AdventureStart(std::uint32_t seed, int difficulty,
                                std::vector<std::string> character_ids) {
  Message message;
  message.type = MessageType::kAdventureStart;
  message.seed = seed;
  message.difficulty = difficulty;
  message.character_ids = std::move(character_ids);
  return message;
}

Message Message::AdventureState(PartyState party) {
  Message message;
  message.type = MessageType::kAdventureState;
  message.party = std::move(party);
  return message;
}

Message Message::AdventureVote(const std::string& node_id) {
  Message message;
  message.type = MessageType::kAdventureVote;
  message.node_id = node_id;
  return message;
}

Message Message::AdventureEnter(const std::string& node_id) {
  Message message;
  message.type = MessageType::kAdventureEnter;
  message.node_id = node_id;
  return message;
}

Message Message::AdventureOp(const RunOp& op) {
  Message message;
  message.type = MessageType::kAdventureOp;
  message.op = op;
  return message;
}

std::string EncodeMessage(const Message& message) {
  ByteWriter writer;
  WriteEnum(writer, message.type);
  switch (message.type) {
    case MessageType::kHello:
      writer.WriteI32(message.protocol_version);
      writer.WriteString(message.room_code);
      writer.WriteBool(message.join_only);
      writer.WriteString(message.text);
      break;
    case MessageType::kRoomList:
      writer.WriteCount(message.listings.size());
      for (const auto& row : message.listings) {
        writer.WriteString(row.code);
        writer.WriteI32(row.players);
        writer.WriteString(row.encounter);
      }
      break;
    case MessageType::kLink:
      writer.WriteI32(message.serial);
      writer.WriteI32(message.ack);
      writer.WriteString(message.text);
      break;
    case MessageType::kLobbyState:
      for (const LobbySlot& slot : message.lobby.slots) {
        writer.WriteBool(slot.connected);
        writer.WriteString(slot.character_id);
        writer.WriteBool(slot.ready);
      }
      writer.WriteString(message.lobby.encounter_id);
      writer.WriteString(message.lobby.notice);
      break;
    case MessageType::kSelectCharacter:
      writer.WriteString(message.character_id);
      break;
    case MessageType::kSetReady:
      writer.WriteBool(message.ready);
      break;
    case MessageType::kCommand:
      WriteCommand(writer, message.command);
      break;
    case MessageType::kBattleStart:
    case MessageType::kStateUpdate:
      WriteEventsAndSnapshot(writer, message);
      break;
    case MessageType::kCommandRejected:
      WriteEnum(writer, message.reject_reason);
      break;
    case MessageType::kWelcome:
      writer.WriteI32(message.seat);
      writer.WriteBool(message.dedicated);
      writer.WriteString(message.room_code);
      break;
    case MessageType::kSelectEncounter:
      writer.WriteString(message.encounter_id);
      break;
    case MessageType::kReturnToLobby:
      break;  // 没有正文
    case MessageType::kRefused:
      writer.WriteString(message.text);
      break;
    case MessageType::kAdventureStart:
      // 种子是 32 位无符号数，按位原样放进 I32。
      writer.WriteI32(static_cast<std::int32_t>(message.seed));
      writer.WriteI32(message.difficulty);
      WriteIds(writer, message.character_ids);
      writer.WriteString(message.text);
      break;
    case MessageType::kAdventureState:
      WriteParty(writer, message.party);
      break;
    case MessageType::kAdventureVote:
    case MessageType::kAdventureEnter:
      writer.WriteString(message.node_id);
      break;
    case MessageType::kAdventureOp:
      WriteEnum(writer, message.op.type);
      writer.WriteI32(message.op.index);
      break;
  }
  return writer.bytes();
}

Message DecodeMessage(const std::string& payload) {
  ByteReader reader(payload);
  Message message;
  const std::uint8_t raw_type = reader.ReadU8();
  if (raw_type < static_cast<std::uint8_t>(MessageType::kHello) ||
      raw_type > static_cast<std::uint8_t>(MessageType::kRoomList)) {
    throw DecodeError("unknown message type");
  }
  message.type = static_cast<MessageType>(raw_type);
  switch (message.type) {
    case MessageType::kHello:
      message.protocol_version = reader.ReadI32();
      // 版本不同的程序发来的握手，后面的内容不一定是这个格式：只有版本
      // 对得上才接着读房间号，对不上的留给会话去拒绝。
      if (message.protocol_version != kProtocolVersion) {
        return message;
      }
      message.room_code = reader.ReadString();
      if (!IsValidRoomCode(message.room_code)) {
        throw DecodeError("bad room code");
      }
      message.join_only = reader.ReadBool();
      message.text = reader.ReadString();
      if (message.text.size() > 64) throw DecodeError("bad ticket");
      break;
    case MessageType::kRoomList: {
      const auto count = reader.ReadCount(kMaxListings);
      for (std::size_t i = 0; i < count; ++i) {
        RoomListing row;
        row.code = reader.ReadString();
        row.players = reader.ReadI32();
        row.encounter = reader.ReadString();
        if (row.code.empty() || !IsValidRoomCode(row.code) ||
            row.players < 1 || row.players >= kMaxPlayers ||
            row.encounter.empty() || row.encounter.size() > 64) {
          throw DecodeError("invalid room listing");
        }
        for (const auto& other : message.listings) {
          if (row.code == other.code) throw DecodeError("duplicate room listing");
        }
        message.listings.push_back(row);
      }
      break;
    }
    case MessageType::kLink:
      message.serial = reader.ReadI32();
      message.ack = reader.ReadI32();
      message.text = reader.ReadString();
      break;
    case MessageType::kLobbyState:
      for (LobbySlot& slot : message.lobby.slots) {
        slot.connected = reader.ReadBool();
        slot.character_id = reader.ReadString();
        slot.ready = reader.ReadBool();
      }
      message.lobby.encounter_id = reader.ReadString();
      message.lobby.notice = reader.ReadString();
      break;
    case MessageType::kSelectCharacter:
      message.character_id = reader.ReadString();
      break;
    case MessageType::kSetReady:
      message.ready = reader.ReadBool();
      break;
    case MessageType::kCommand:
      message.command = ReadCommand(reader);
      break;
    case MessageType::kBattleStart:
    case MessageType::kStateUpdate:
      ReadEventsAndSnapshot(reader, &message);
      break;
    case MessageType::kCommandRejected:
      message.reject_reason = ReadEnum(reader, RejectReason::kNoSuchItem);
      break;
    case MessageType::kWelcome:
      message.seat = reader.ReadI32();
      if (message.seat < 0 || message.seat >= kMaxPlayers) {
        throw DecodeError("seat out of range");
      }
      message.dedicated = reader.ReadBool();
      message.room_code = reader.ReadString();
      if (!IsValidRoomCode(message.room_code)) {
        throw DecodeError("bad room code");
      }
      break;
    case MessageType::kSelectEncounter:
      message.encounter_id = reader.ReadString();
      break;
    case MessageType::kReturnToLobby:
      break;
    case MessageType::kRefused:
      message.text = reader.ReadString();
      break;
    case MessageType::kAdventureStart:
      message.seed = static_cast<std::uint32_t>(reader.ReadI32());
      message.difficulty = reader.ReadI32();
      message.character_ids = ReadIds(reader);
      message.text = reader.ReadString();
      if (message.character_ids.empty() ||
          message.character_ids.size() > static_cast<std::size_t>(kMaxPlayers)) {
        throw DecodeError("bad party size");
      }
      break;
    case MessageType::kAdventureState:
      message.party = ReadParty(reader);
      break;
    case MessageType::kAdventureVote:
    case MessageType::kAdventureEnter:
      message.node_id = reader.ReadString();
      break;
    case MessageType::kAdventureOp:
      message.op.type = ReadEnum(reader, RunOpType::kSelectBuildPath);
      message.op.index = reader.ReadI32();
      break;
  }
  if (!reader.AtEnd()) {
    throw DecodeError("unexpected bytes after message");
  }
  return message;
}

}  // namespace deckbuilder
