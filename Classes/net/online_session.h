// 联机会话的统一封装：界面不用区分自己是房主、客机，还是连着独立服务器。
#ifndef CLASSES_NET_ONLINE_SESSION_H_
#define CLASSES_NET_ONLINE_SESSION_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/battle/battle_controller.h"
#include "net/channel.h"
#include "net/session.h"

namespace deckbuilder {

// HostSession 和 ClientSession 的方法几乎一样，但没有共同的基类
// （两者内部流程差别很大）。本类把它们包成同一个接口，房间界面和战斗界面
// 各写一份代码就够了。
//
// 另外解决一个时序问题：战斗开始的事件在 Update() 里产生，这时战斗界面
// 还没创建。本类自己订阅战斗通知（私有继承 BattleObserver），界面没接上时
// 先把通知存起来，AttachBattleView 时按原顺序补发，日志不会缺开场那几条。
//
// 房间界面和战斗界面先后使用同一个会话，所以用 std::shared_ptr 持有；
// 最后一个界面销毁时会话析构，套接字随之关闭（RAII）。
class OnlineSession : private BattleObserver {
 public:
  // 创建房间。listener 一般是 TcpListener；encounter_id 是一开始选中的对手。
  // adventure_seed：联机冒险用的种子，0 表示每一局现取随机的。
  static std::shared_ptr<OnlineSession> CreateHost(
      std::unique_ptr<ChannelListener> listener,
      HostSession::BattleFactory factory, const std::string& encounter_id,
      std::uint32_t adventure_seed = 0);
  // 加入房间或连接独立服务器（握手完全一样，对方会说明自己是哪一种）。
  // host 是已经连上的通道，一般来自 TcpChannel::Connect。
  // room_code：想进独立服务器上的哪个房间，空着表示新开一间。
  // join_only：只进已经开着的房间，房间号对不上就被拒绝，不新开。
  static std::shared_ptr<OnlineSession> CreateGuest(
      std::unique_ptr<MessageChannel> host, const std::string& room_code = "",
      bool join_only = false);

  ~OnlineSession() override;

  // 场景在主线程上创建、持有和释放会话。最小化时仍要处理联机消息。
  static bool HasActiveSession();

  OnlineSession(const OnlineSession&) = delete;
  OnlineSession& operator=(const OnlineSession&) = delete;

  bool is_host() const { return host_ != nullptr; }
  // 连的是不是独立服务器。握手完成前是 false。
  bool is_dedicated() const;
  int reconnect_seconds() const {
    return client_ ? client_->reconnect_seconds() : 0;
  }
  int response_ms() const { return client_ ? client_->response_ms() : -1; }
  bool waiting_for_reply() const { return client_ && client_->waiting_for_reply(); }
  // 自己在房间里的位置，也是战斗中的玩家编号。房主是 0；其余由主机分配，
  // 在房间里时可能变（前面的人离开，后面的人往前挪）。
  int local_slot() const;
  // 所在房间的房间号。只有独立服务器上的房间有，否则为空。
  const std::string& room_code() const;
  // 主机不让进时给的原因（房间满了、正在战斗、版本不同），没有时为空。
  const std::string& refusal() const;
  // 本机能不能换对手、能不能在战斗结束后带大家回房间：
  // 房主可以；独立服务器上每个人都可以；连着房主的客机不行。
  bool can_choose_encounter() const { return is_host() || is_dedicated(); }
  bool can_return_to_lobby() const { return is_host() || is_dedicated(); }

  // 界面每帧调用一次：收发消息、推进流程。不会阻塞。
  void Update();

  void SelectCharacter(const std::string& character_id);
  void SetReady(bool ready);
  // 换对手。can_choose_encounter() 为 false 时调用无效。
  void SelectEncounter(const std::string& encounter_id);
  // 战斗结束后让大家回到房间。can_return_to_lobby() 为 false 时调用无效。
  void ReturnToLobby();

  SessionState state() const;
  const LobbyState& lobby() const;
  // 最近一次开战失败的原因（只有房主知道），没有时为空。
  const std::string& last_error() const;

  // 战斗开始前、返回房间后为 nullptr。不要长期保存这个指针。
  BattleController* battle_controller();

  // ---- 联机冒险 ----
  // 正在一局联机冒险里（从开始到回房间）。这期间 state() 一直是 kInBattle。
  bool in_adventure() const;
  // 本机玩家的那一局。界面像单人冒险一样在它上面操作（选奖励、休整、
  // 买东西……），只有选路改成 VoteNode；进节点和战斗结果会自己写进来，
  // 界面看 phase() 变了就换画面。不在冒险里时为 nullptr。
  std::shared_ptr<AdventureRun> adventure_run() const;
  // 队伍里每个人的状态。members[local_slot()] 是自己。
  const PartyState& party() const;
  // 投票走哪个节点。
  void VoteNode(const std::string& node_id);
  // 有一场新的战斗已经开始，而战斗界面还没接上来（AttachBattleView）。
  // 冒险里地图界面看到它就该换到战斗界面了。
  bool has_unseen_battle() const { return unseen_battle_; }

  // 战斗界面接上来：先补发还没送出的事件和最新快照，之后实时转发。
  // view 的生命周期由界面管理，界面销毁前要调用 DetachBattleView。
  void AttachBattleView(BattleObserver* view);
  void DetachBattleView();

 private:
  OnlineSession();

  // BattleObserver：来自底层会话的战斗通知。
  void OnBattleEvent(const BattleEvent& event) override;
  void OnSnapshot(const BattleSnapshot& snapshot) override;
  void OnCommandRejected(RejectReason reason) override;

  // 两者有且只有一个非空。
  std::unique_ptr<HostSession> host_;
  std::unique_ptr<ClientSession> client_;

  BattleObserver* view_ = nullptr;
  // 界面没接上时积压的通知。
  std::vector<BattleEvent> pending_events_;
  BattleSnapshot pending_snapshot_;
  bool has_pending_snapshot_ = false;
  bool unseen_battle_ = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_ONLINE_SESSION_H_
