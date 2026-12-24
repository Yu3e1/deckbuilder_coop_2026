#include "net/room_server.h"

#include <stdexcept>

#include "net/message.h"

namespace deckbuilder {

constexpr std::size_t RoomServer::kMaxRooms;
constexpr std::size_t RoomServer::kMaxPendingConnections;

RoomServer::RoomServer(std::unique_ptr<ChannelListener> listener,
                       Room::BattleFactory factory,
                       std::vector<std::string> encounter_ids,
                       std::uint32_t seed)
    : greeter_(std::move(listener), kMaxPendingConnections),
      factory_(std::move(factory)),
      encounter_ids_(std::move(encounter_ids)),
      rng_(seed) {
  greeter_.SetDirectory([this] { return ListRooms(); });
  if (encounter_ids_.empty()) {
    throw std::invalid_argument("server needs at least one encounter");
  }
}

void RoomServer::set_logger(Logger logger) {
  logger_ = std::move(logger);
  greeter_.set_logger(logger_);
}

void RoomServer::Update() {
  for (Greeter::Arrival& arrival : greeter_.Poll()) {
    Place(std::move(arrival));
  }
  for (auto it = rooms_.begin(); it != rooms_.end();) {
    it->second->Update();
    if (it->second->player_count() == 0) {
      Log("房间 " + it->first + " 没有人了，已关闭");
      public_rooms_.erase(it->first);
      it = rooms_.erase(it);
    } else {
      ++it;
    }
  }
}

int RoomServer::player_count() const {
  int count = 0;
  for (const auto& entry : rooms_) {
    count += entry.second->player_count();
  }
  return count;
}

std::vector<std::string> RoomServer::room_codes() const {
  std::vector<std::string> codes;
  for (const auto& entry : rooms_) {
    codes.push_back(entry.first);
  }
  return codes;
}

const Room* RoomServer::FindRoom(const std::string& room_code) const {
  const auto found = rooms_.find(room_code);
  return found == rooms_.end() ? nullptr : found->second.get();
}

void RoomServer::Place(Greeter::Arrival arrival) {
  auto found = rooms_.find(arrival.room_code);
  if (!arrival.room_code.empty() && found != rooms_.end()) {
    found->second->Join(std::move(arrival.channel));
    return;
  }
  if (arrival.join_only) {
    // 他是来找朋友的：房间号对不上就告诉他，不要悄悄给他新开一间。
    Log("拒绝了一个连接：没有房间 " + arrival.room_code);
    arrival.channel->Send(Message::Refused("没有这个房间，请核对房间号"));
    arrival.channel->Close();
    return;
  }
  if (rooms_.size() >= kMaxRooms) {
    Log("拒绝了一个连接：房间已经开满");
    arrival.channel->Send(
        Message::Refused("服务器上的房间已经开满了，过一会儿再试"));
    arrival.channel->Close();
    return;
  }
  const std::string code =
      arrival.room_code.empty() ? NewRoomCode() : arrival.room_code;
  Room::Options options;
  options.room_code = code;
  options.encounter_ids = encounter_ids_;
  options.encounter_id = encounter_ids_.front();
  options.adventure_seed = adventure_seed_;
  if (code == save_code_) {
    options.load = storage_.load;
    options.save = storage_.save;
  }
  std::unique_ptr<Room> room(new Room(factory_, options));
  // 每个房间的运行记录前面带上房间号。
  const Logger logger = logger_;
  room->set_logger([logger, code](const std::string& line) {
    if (logger) {
      logger("[房间 " + code + "] " + line);
    }
  });
  Log("开了一个新房间 " + code);
  room->Join(std::move(arrival.channel));
  if (arrival.public_room) public_rooms_.insert(code);
  rooms_[code] = std::move(room);
}

Message RoomServer::ListRooms() const {
  Message response;
  response.type = MessageType::kRoomList;
  for (const auto& code : public_rooms_) {
    const Room* room = FindRoom(code);
    if (!room || room->in_battle() || room->in_adventure()) continue;
    const int players = room->player_count();
    if (players > 0 && players < kMaxPlayers) {
      response.listings.push_back({code, players, room->lobby().encounter_id});
    }
  }
  return response;
}

std::string RoomServer::NewRoomCode() {
  // 房间数有上限（远小于号码总数），所以一定挑得到。
  int limit = 1;
  for (int i = 0; i < kRoomCodeLength; ++i) {
    limit *= 10;
  }
  for (;;) {
    std::string code =
        std::to_string(rng_() % static_cast<std::uint32_t>(limit));
    while (code.size() < static_cast<std::size_t>(kRoomCodeLength)) {
      code.insert(code.begin(), '0');
    }
    if (code != save_code_ && rooms_.find(code) == rooms_.end()) {
      return code;
    }
  }
}

void RoomServer::Log(const std::string& line) const {
  if (logger_) {
    logger_(line);
  }
}

}  // namespace deckbuilder
