#include "net/online_session.h"

#include <utility>

namespace deckbuilder {
namespace {
int active_sessions = 0;
}  // namespace

OnlineSession::OnlineSession() { ++active_sessions; }

bool OnlineSession::HasActiveSession() { return active_sessions > 0; }

std::shared_ptr<OnlineSession> OnlineSession::CreateHost(
    std::unique_ptr<ChannelListener> listener,
    HostSession::BattleFactory factory, const std::string& encounter_id,
    std::uint32_t adventure_seed) {
  // 构造函数是私有的，不能用 std::make_shared。
  std::shared_ptr<OnlineSession> session(new OnlineSession());
  session->host_.reset(
      new HostSession(std::move(listener), std::move(factory), encounter_id,
                      adventure_seed));
  session->host_->set_battle_observer(session.get());
  return session;
}

std::shared_ptr<OnlineSession> OnlineSession::CreateGuest(
    std::unique_ptr<MessageChannel> host, const std::string& room_code,
    bool join_only) {
  std::shared_ptr<OnlineSession> session(new OnlineSession());
  session->client_.reset(
      new ClientSession(std::move(host), room_code, join_only));
  session->client_->set_battle_observer(session.get());
  return session;
}

OnlineSession::~OnlineSession() {
  --active_sessions;
  // 成员按声明的逆序析构，底层会话比本对象的其余成员先销毁之前，
  // 先取消订阅，避免析构过程中还有通知回调进来。
  if (host_ != nullptr) {
    host_->set_battle_observer(nullptr);
  }
  if (client_ != nullptr) {
    client_->set_battle_observer(nullptr);
  }
}

bool OnlineSession::is_dedicated() const {
  return client_ != nullptr && client_->dedicated();
}

int OnlineSession::local_slot() const {
  return is_host() ? 0 : client_->seat();
}

const std::string& OnlineSession::room_code() const {
  static const std::string kNoCode;
  return is_host() ? kNoCode : client_->room_code();
}

const std::string& OnlineSession::refusal() const {
  static const std::string kNoRefusal;
  return is_host() ? kNoRefusal : client_->refusal();
}

void OnlineSession::Update() {
  if (is_host()) {
    host_->Update();
  } else {
    client_->Update();
  }
  if (state() != SessionState::kInBattle) {
    // 不在战斗中：积压的通知属于已经结束的那场战斗，不再需要。
    pending_events_.clear();
    has_pending_snapshot_ = false;
    unseen_battle_ = false;
  }
}

bool OnlineSession::in_adventure() const {
  return is_host() ? host_->in_adventure() : client_->in_adventure();
}

std::shared_ptr<AdventureRun> OnlineSession::adventure_run() const {
  return is_host() ? host_->adventure_run() : client_->adventure_run();
}

const PartyState& OnlineSession::party() const {
  return is_host() ? host_->party() : client_->party();
}

void OnlineSession::VoteNode(const std::string& node_id) {
  if (is_host()) {
    host_->VoteNode(node_id);
  } else {
    client_->VoteNode(node_id);
  }
}

void OnlineSession::SelectCharacter(const std::string& character_id) {
  if (is_host()) {
    host_->SelectCharacter(character_id);
  } else {
    client_->SelectCharacter(character_id);
  }
}

void OnlineSession::SetReady(bool ready) {
  if (is_host()) {
    host_->SetReady(ready);
  } else {
    client_->SetReady(ready);
  }
}

void OnlineSession::SelectEncounter(const std::string& encounter_id) {
  if (is_host()) {
    host_->SelectEncounter(encounter_id);
  } else if (is_dedicated()) {
    client_->SelectEncounter(encounter_id);
  }
}

void OnlineSession::ReturnToLobby() {
  if (is_host()) {
    host_->ReturnToLobby();
  } else if (is_dedicated()) {
    client_->RequestReturnToLobby();
  }
}

SessionState OnlineSession::state() const {
  return is_host() ? host_->state() : client_->state();
}

const LobbyState& OnlineSession::lobby() const {
  return is_host() ? host_->lobby() : client_->lobby();
}

const std::string& OnlineSession::last_error() const {
  static const std::string kNoError;
  return is_host() ? host_->last_error() : kNoError;
}

BattleController* OnlineSession::battle_controller() {
  if (is_host()) {
    return host_->battle_controller();
  }
  return client_->battle_controller();
}

void OnlineSession::AttachBattleView(BattleObserver* view) {
  view_ = view;
  if (view_ == nullptr) {
    return;
  }
  unseen_battle_ = false;
  // 先把积压的内容搬出来再回调：回调里界面可能再次调用本对象。
  std::vector<BattleEvent> events;
  events.swap(pending_events_);
  const bool has_snapshot = has_pending_snapshot_;
  has_pending_snapshot_ = false;
  for (const BattleEvent& event : events) {
    view_->OnBattleEvent(event);
  }
  if (has_snapshot) {
    view_->OnSnapshot(pending_snapshot_);
  }
}

void OnlineSession::DetachBattleView() { view_ = nullptr; }

void OnlineSession::OnBattleEvent(const BattleEvent& event) {
  if (event.type == EventType::kBattleStart && view_ == nullptr) {
    unseen_battle_ = true;
  }
  if (view_ != nullptr) {
    view_->OnBattleEvent(event);
    return;
  }
  if (event.type == EventType::kBattleStart) {
    // 新的一场战斗开始：上一场没送出的通知作废。
    pending_events_.clear();
    has_pending_snapshot_ = false;
  }
  pending_events_.push_back(event);
}

void OnlineSession::OnSnapshot(const BattleSnapshot& snapshot) {
  if (view_ != nullptr) {
    view_->OnSnapshot(snapshot);
    return;
  }
  // 只需要最新的一份。
  pending_snapshot_ = snapshot;
  has_pending_snapshot_ = true;
}

void OnlineSession::OnCommandRejected(RejectReason reason) {
  // 拒绝提示只对当时在看的界面有意义，没有界面时直接丢弃。
  if (view_ != nullptr) {
    view_->OnCommandRejected(reason);
  }
}

}  // namespace deckbuilder
