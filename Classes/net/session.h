// 联机会话：从进入房间到战斗结束的整个流程。
#ifndef CLASSES_NET_SESSION_H_
#define CLASSES_NET_SESSION_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "adventure/adventure_run.h"
#include "adventure/coop_adventure.h"
#include "core/battle/battle.h"
#include "core/battle/battle_controller.h"
#include "net/channel.h"
#include "net/greeter.h"
#include "net/message.h"
#include "net/net_battle_controller.h"
#include "net/room.h"

namespace deckbuilder {

enum class SessionState {
  kWaitingForGuest,  // 房主：房间已创建，还没有别人加入
  kConnecting,       // 客机：已连上，等待主机发来房间状态
  kLobby,            // 房间里不止一个人，选角色和准备
  // 战斗中（战斗结束后仍停在这里，直到返回房间）。联机冒险从开始到回房间
  // 也都算这个状态，要区分就看 in_adventure()。
  kInBattle,
  kDisconnected,  // 连接已断开，界面应提示并返回主菜单
};

// 房主一侧的会话。界面每帧调用一次 Update()，其余方法对应界面上的按钮。
//
// 流程：等别人加入 → 房间（每个人选角色、准备）→ 至少两个人、并且在场的
// 人都准备好后自动开始战斗。房间的规则都在 Room 里，本类只负责门口的握手
// 和把房主本人的操作转给房间；房主是房间的 0 号位。
class HostSession {
 public:
  // 根据每个人选择的角色 id（房主在最前面）和房间里选中的对手 id 创建
  // 一场战斗。由调用方提供，这样联机模块不需要知道有哪些角色和敌人。
  // 可以抛出异常（例如角色 id 不存在），此时不会开始战斗。
  using BattleFactory = Room::BattleFactory;

  // encounter_id：一开始选中的对手，原样交给 factory。
  // adventure_seed：联机冒险用的种子，0 表示每一局现取随机的（测试里填
  // 固定值）。
  HostSession(std::unique_ptr<ChannelListener> listener, BattleFactory factory,
              std::string encounter_id = "", std::uint32_t adventure_seed = 0);

  // 房主自己的操作。只在房间阶段有效。
  void SelectCharacter(const std::string& character_id);
  void SetReady(bool ready);
  // 换对手。每个人的准备状态都会取消：对手变了，要重新确认。
  void SelectEncounter(const std::string& encounter_id);

  // 接受连接、处理客机消息、检查是否可以开始战斗。不会阻塞。
  void Update();

  // 战斗结束后回到房间：每个人的准备状态清空，可以再打一场。
  // 联机冒险里是结束这一局，带大家回房间。
  void ReturnToLobby();

  // ---- 联机冒险 ----
  bool in_adventure() const { return room_.in_adventure(); }
  // 房主自己的那一局；不在冒险里时为 nullptr。
  std::shared_ptr<AdventureRun> adventure_run() const {
    return room_.local_run();
  }
  const PartyState& party() const { return room_.party(); }
  // 投票走哪个节点。
  void VoteNode(const std::string& node_id);

  SessionState state() const;
  const LobbyState& lobby() const { return room_.lobby(); }
  // 最近一次开战失败的原因，没有时为空。
  const std::string& last_error() const { return room_.last_error(); }

  // 战斗界面在进入战斗前设置，战斗开始的事件才不会漏掉。
  void set_battle_observer(BattleObserver* observer);
  // 战斗开始前、返回房间后为 nullptr。
  HostBattleController* battle_controller() { return controller_.get(); }

  // 握手完成前最多同时等这么多条连接。
  static constexpr std::size_t kMaxPendingConnections = 4;

 private:
  // 房间进了或出了战斗之后，让 controller_ 跟上。
  void SyncController();

  Greeter greeter_;
  Room room_;
  std::unique_ptr<HostBattleController> controller_;
};

// 客机一侧的会话。连的是房主的游戏还是独立服务器，用的都是这个类：
// 对方在 kWelcome 里说明自己是哪一种、本机坐几号位。
class ClientSession {
 public:
  // host 是已经连上的通道。构造时立刻发送 kHello。
  // room_code：想进的房间号。连独立服务器时用：空着表示新开一间；
  // 填了就进这一间（还没有这一间就开出来）。连房主的游戏时没有用处。
  // join_only：只进已经开着的房间，房间号对不上就被拒绝，不新开。
  explicit ClientSession(std::unique_ptr<MessageChannel> host,
                         const std::string& room_code = "",
                         bool join_only = false);
  ~ClientSession();

  ClientSession(const ClientSession&) = delete;
  ClientSession& operator=(const ClientSession&) = delete;

  void SelectCharacter(const std::string& character_id);
  void SetReady(bool ready);
  // 下面两个请求只有独立服务器会采纳；房主开的房间里由房主决定。
  void SelectEncounter(const std::string& encounter_id);
  void RequestReturnToLobby();

  void Update();

  SessionState state() const { return state_; }
  int reconnect_seconds() const { return host_->reconnect_seconds(); }
  int response_ms() const { return host_->response_ms(); }
  bool waiting_for_reply() const { return host_->waiting_for_reply(); }
  // 主机发来的最新房间状态。slots[seat()] 是自己。
  const LobbyState& lobby() const { return lobby_; }
  // 自己坐几号位，也是战斗中的玩家编号。收到 kWelcome 之前是 1。
  // 在房间里时可能变：前面的人离开，后面的人会往前挪。
  int seat() const { return seat_; }
  // 连的是不是独立服务器。
  bool dedicated() const { return dedicated_; }
  // 所在房间的房间号。房主开的房间没有，为空。
  const std::string& room_code() const { return room_code_; }
  // 主机不让进时给的原因（房间满了、正在战斗、版本不同）。没有时为空。
  const std::string& refusal() const { return refusal_; }

  void set_battle_observer(BattleObserver* observer);
  // 战斗开始前、返回房间后为 nullptr。
  ClientBattleController* battle_controller() { return controller_.get(); }

  // ---- 联机冒险 ----
  // 主机开了一局联机冒险，还没回房间。
  bool in_adventure() const { return run_ != nullptr; }
  // 自己那一局的副本：界面在它上面操作，每做成一步自动发给主机。
  // 进节点和战斗结果由主机通知，本类收到后写进副本。
  std::shared_ptr<AdventureRun> adventure_run() const { return run_; }
  // 主机发来的最新队伍状态。members[seat()] 是自己。
  const PartyState& party() const { return party_; }
  // 投票走哪个节点。
  void VoteNode(const std::string& node_id);

 private:
  void HandleHostMessage(const Message& message);
  void StartAdventure(const Message& message);
  // 放下自己那一局的副本。界面可能还拿着它，先把通知主机的回调摘掉。
  void DropAdventure();

  std::unique_ptr<MessageChannel> host_;
  LobbyState lobby_;
  int seat_ = 1;
  bool dedicated_ = false;
  std::string room_code_;
  std::string refusal_;
  SessionState state_ = SessionState::kConnecting;
  BattleObserver* battle_observer_ = nullptr;
  std::unique_ptr<ClientBattleController> controller_;
  std::shared_ptr<AdventureRun> run_;
  PartyState party_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_SESSION_H_
