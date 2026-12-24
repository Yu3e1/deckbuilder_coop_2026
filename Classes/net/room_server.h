// 独立服务器的全部逻辑：一个端口上同时开很多个房间。
#ifndef CLASSES_NET_ROOM_SERVER_H_
#define CLASSES_NET_ROOM_SERVER_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "net/channel.h"
#include "net/greeter.h"
#include "net/room.h"

namespace deckbuilder {

// 服务器自己不是玩家，每个房间里的人都是连上来的客户端。规则仍然只在
// 服务器这一侧运行（权威主机），客户端用的还是 ClientSession。
//
// 房间按房间号区分（kRoomCodeLength 位数字）：
//   - 握手时带了房间号：有这一间就进去；没有就用这个号新开一间。所以几个
//     朋友约好同一个号，谁先到都行。
//   - 握手时带了房间号和「只加入」的标记：有这一间才进去，没有就拒绝，
//     不新开。
//   - 握手时没带房间号：服务器挑一个没人用的号新开一间，号码在 kWelcome
//     里告诉他，他再告诉朋友。
//   - 一个房间里的人都走了，这个房间就关掉，号码可以再用。
// 一个房间最多 kMaxPlayers 人，里面的流程见 Room。
//
// 本类不拥有线程，也不读时钟：调用方（服务器程序的主循环，或者测试）
// 反复调用 Update() 即可。
class RoomServer {
 public:
  using Logger = Room::Logger;

  // encounter_ids：允许选的对手，第一个是每个房间一开始选中的，不能为空
  // （否则抛出 std::invalid_argument）。
  // seed：挑房间号用的随机数种子。
  RoomServer(std::unique_ptr<ChannelListener> listener,
             Room::BattleFactory factory,
             std::vector<std::string> encounter_ids, std::uint32_t seed);

  RoomServer(const RoomServer&) = delete;
  RoomServer& operator=(const RoomServer&) = delete;

  void set_logger(Logger logger);
  void EnableCheckpoints(std::string code, Room::Options storage) {
    save_code_ = std::move(code);
    storage_ = std::move(storage);
  }
  // 之后新开的房间里，联机冒险都用这个种子（测试用）。0 表示每一局现取
  // 随机的。
  void set_adventure_seed(std::uint32_t seed) { adventure_seed_ = seed; }

  // 主循环里反复调用：接受连接、安排房间、推进每个房间。不会阻塞。
  void Update();

  std::size_t room_count() const { return rooms_.size(); }
  // 所有房间里的总人数。
  int player_count() const;
  // 现在开着的房间号，从小到大。
  std::vector<std::string> room_codes() const;
  // 按房间号找房间，没有时返回 nullptr。
  const Room* FindRoom(const std::string& room_code) const;

  // 同时最多开这么多个房间，再多就让新来的人等一等。
  static constexpr std::size_t kMaxRooms = kMaxListings;
  // 握手完成前最多同时等这么多条连接。
  static constexpr std::size_t kMaxPendingConnections = 16;

 private:
  // 安排一条通过了握手的连接：进已有的房间，或者新开一间。
  void Place(Greeter::Arrival arrival);
  Message ListRooms() const;
  std::set<std::string> public_rooms_;
  // 挑一个没人用的房间号。
  std::string NewRoomCode();
  void Log(const std::string& line) const;

  Greeter greeter_;
  Room::BattleFactory factory_;
  std::vector<std::string> encounter_ids_;
  std::uint32_t adventure_seed_ = 0;
  std::string save_code_;
  Room::Options storage_;
  std::mt19937 rng_;
  Logger logger_;
  // 房间号 → 房间。用有序的 map，运行记录和测试里的顺序是确定的。
  std::map<std::string, std::unique_ptr<Room>> rooms_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_ROOM_SERVER_H_
