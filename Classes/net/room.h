// 一个联机房间：位置、选角色、准备、开战、战斗中的命令、有人离开。
#ifndef CLASSES_NET_ROOM_H_
#define CLASSES_NET_ROOM_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "adventure/adventure_run.h"
#include "adventure/coop_adventure.h"
#include "core/battle/battle.h"
#include "core/battle/battle_controller.h"
#include "net/channel.h"
#include "net/message.h"

namespace deckbuilder {

// 房间是联机时规则的唯一执行者（权威主机）：战斗只在这里运行，连进来的
// 客户端只发命令、收事件和快照。房主的游戏（HostSession）和独立服务器
// （RoomServer）用的都是这个类，区别只有一条：
//   - 房主开的房间：0 号位是本机玩家，没有连接，操作直接调用本类的方法；
//     只有房主能换对手、能带大家回房间。
//   - 服务器上的房间：每个位置都是连进来的玩家，谁都可以换对手，打完后
//     谁都可以带大家回房间。
//
// 流程：
//   1. 通过了握手的连接用 Join 进来，坐第一个空位，收到 kWelcome（坐几
//      号位）和 kLobbyState。最多 kMaxPlayers 人，满了或者里面正在战斗
//      就进不来（先回 kRefused 再断开）。
//   2. 房间里每个人选角色、准备。至少 kMinOnlinePlayers 人，并且在场的
//      人都准备好了，就开战：位置号就是战斗里的玩家编号。
//   3. 战斗中各人发来的命令都由这里校验和执行，结果同时发给所有人。
//      玩家编号以命令从哪个位置来为准，不相信消息里自己填的。
//   4. 有人离开：在房间里，后面的人往前挪一个位置（挪了的人会再收到一次
//      kWelcome）；在战斗中，他的角色倒下，其余的人接着打。
//   5. 战斗结束后回到房间，可以再来一局。
//
// 把对手选成「冒险」（kAdventureEncounterId）时，第 2 步开的不是一场战斗，
// 而是一局联机冒险（规则在 CoopAdventure 里）：
//   - 开始时发 kAdventureStart，每个客户端照着建出自己那一局的副本。
//   - 在地图上每人发 kAdventureVote 投票；在场的人都投了，这里定下来，
//     发 kAdventureEnter。进的是战斗节点，就接着像第 3 步那样打一场。
//   - 各人自己的事（选奖励、休整、奇遇、买东西）用 kAdventureOp 发来，
//     这里在他的那一局上照做一遍。
//   - 每次有变化都发一份 kAdventureState，大家能看到队友在做什么。
//   - 有人离开：他不再投票和参战，其余的人接着走；位置在下一场战斗之前
//     往前补。
//   - 冒险结束（通关或全队倒下）后回到房间。
//
// 本类不拥有线程，也不读时钟：调用方反复调用 Update() 即可，所以可以
// 用内存通道完整测试。
class Room {
 public:
  // 按各个位置选的角色 id（按位置顺序）和选中的对手 id 创建一场战斗
  // （还没有 Start）。可以抛出异常（例如角色 id 不存在），此时不会开战。
  using BattleFactory = std::function<std::unique_ptr<Battle>(
      const std::vector<std::string>& character_ids,
      const std::string& encounter_id)>;
  // 接收一行运行记录（谁进来了、选了什么、战斗结果）。
  using Logger = std::function<void(const std::string& line)>;

  struct Options {
    // 0 号位是不是本机玩家（房主开的房间）。
    bool local_host = false;
    // 房间号，写在 kWelcome 里告诉进来的人。房主开的房间没有，留空。
    std::string room_code;
    // 允许选的对手。空表示不限制（房主开的房间：房主自己挑）。
    std::vector<std::string> encounter_ids;
    // 一开始选中的对手。
    std::string encounter_id;
    // 联机冒险用的种子。0 表示每一局现取一个随机的；测试里填固定值。
    std::uint32_t adventure_seed = 0;
    std::function<std::vector<RunSave>()> load;
    std::function<bool(const std::vector<RunSave>&)> save;
  };

  Room(BattleFactory factory, Options options);

  ~Room();

  Room(const Room&) = delete;
  Room& operator=(const Room&) = delete;

  void set_logger(Logger logger) { logger_ = std::move(logger); }

  // 一条已经通过握手的连接想进来。进不来时回一条 kRefused 说明原因，
  // 关掉连接，返回 false。
  bool Join(std::unique_ptr<MessageChannel> channel);

  // 处理各个位置发来的消息、检查有没有人离开、看能不能开战。不会阻塞。
  void Update();

  // ---- 本机玩家（只有 local_host 的房间能用，否则调用无效）----
  void SelectCharacter(const std::string& character_id);
  void SetReady(bool ready);
  void SelectEncounter(const std::string& encounter_id);
  // 提交本机玩家的战斗命令。被拒绝时通知 local_observer。
  void Submit(const Command& command);
  // 结束这场战斗（或者这一局冒险），带所有人回到房间。
  void ReturnToLobby();
  // 联机冒险里投票走哪个节点。
  void VoteNode(const std::string& node_id);
  // 本机的战斗界面。战斗事件和快照发给各个连接的同时也交给它。
  void set_local_observer(BattleObserver* observer) {
    local_observer_ = observer;
  }

  // ---- 查询 ----
  const LobbyState& lobby() const { return lobby_; }
  // 有一场战斗。联机冒险里打完的那场战斗会留到下一场开始，所以冒险途中
  // 这里可能一直是 true。
  bool in_battle() const { return battle_ != nullptr; }
  // 正在一局联机冒险里。
  bool in_adventure() const { return adventure_ != nullptr; }
  // 这一局联机冒险；不在冒险里时为 nullptr。
  const CoopAdventure* adventure() const { return adventure_.get(); }
  // 本机玩家（0 号位）的那一局，房主的界面直接在它上面操作。不是房主开的
  // 房间，或者不在冒险里时为 nullptr。
  std::shared_ptr<AdventureRun> local_run() const;
  // 最近一次发给大家的队伍状态。
  const PartyState& party() const { return party_; }
  // 连进来的人数（不算本机玩家）。
  int remote_count() const;
  // 房间里的总人数。
  int player_count() const { return lobby_.ConnectedCount(); }
  // 最新的战斗快照；还没打过时是空的。
  const BattleSnapshot& snapshot() const { return snapshot_; }
  // 最近一次开战失败的原因，没有时为空。
  const std::string& last_error() const { return last_error_; }
  const std::string& room_code() const { return options_.room_code; }

 private:
  void HandleMessage(int seat, const Message& message);
  void ChooseCharacter(int seat, const std::string& character_id);
  void ChooseReady(int seat, bool ready);
  void ChooseEncounter(int seat, const std::string& encounter_id);
  void Execute(int seat, const Command& command);
  void OnSeatGone(int seat);
  // 把有人的位置挪到前面，中间不留空位。只在不打仗的时候做。
  void CompactSeats();
  // 位置有变动之后调用：往前挪，再把新的房间状态发给所有人。正在
  // Update() 里逐个位置处理消息时先记下，等这一轮处理完再做。
  void SettleSeats();
  void StartBattleIfReady();
  // 开一局联机冒险。可以抛出异常（角色 id 不存在），此时什么都没开。
  void StartAdventure(const std::vector<std::string>& character_ids);
  // 联机冒险往前推一步：收战斗结果、补位置、定投票、开下一场战斗，
  // 有变化就把队伍状态发给大家。
  void AdvanceAdventure();
  void BroadcastParty();
  // 放下这一局冒险。房主的界面可能还拿着 0 号位的那一局，先把它通知
  // 本类的回调摘掉。
  void DropAdventure();
  // 回到房间：战斗和冒险都结束。
  void EndBattle();
  // 把 after_sequence 之后的事件和最新快照发给所有人。
  void Publish(int after_sequence, MessageType type);
  void Broadcast(const Message& message);
  void BroadcastLobby();
  void ClearReady();
  bool IsAllowedEncounter(const std::string& encounter_id) const;
  bool IsLocalSeat(int seat) const { return options_.local_host && seat == 0; }
  // 正在打仗或者冒险：这时候不能进人、不能换角色和对手。
  bool playing() const { return in_battle() || in_adventure(); }
  // 运行记录和提示里对位置的称呼。
  std::string SeatName(int seat) const;
  void Log(const std::string& line) const;

  BattleFactory factory_;
  Options options_;
  Logger logger_;
  // 各个位置上的连接。空位和本机玩家的位置为 nullptr。
  // 下标就是战斗中的玩家编号。
  std::unique_ptr<MessageChannel> seats_[kMaxPlayers];
  LobbyState lobby_;
  // 不在战斗中时为 nullptr。
  std::unique_ptr<Battle> battle_;
  // 不在联机冒险里时为 nullptr。
  std::unique_ptr<CoopAdventure> adventure_;
  PartyState party_;
  // 冒险里有人投了票或者做了操作，这一轮结束时要推进一下。
  bool adventure_dirty_ = false;
  bool save_enabled_ = false;
  int saved_floor_ = -1;
  void SaveCheckpoint();
  BattleSnapshot snapshot_;
  // 这场战斗的结果是否已经写进运行记录（只写一次）。
  bool result_logged_ = false;
  std::string last_error_;
  BattleObserver* local_observer_ = nullptr;
  bool updating_ = false;
  bool settle_pending_ = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_ROOM_H_
