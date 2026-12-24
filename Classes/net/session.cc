#include "net/session.h"

#include <exception>
#include <utility>
#include <vector>

#include "core/content/game_content.h"
#include "adventure/chapters.h"

namespace deckbuilder {

constexpr std::size_t HostSession::kMaxPendingConnections;

namespace {

Room::Options HostRoomOptions(std::string encounter_id,
                              std::uint32_t adventure_seed) {
  Room::Options options;
  options.local_host = true;
  options.encounter_id = std::move(encounter_id);
  options.adventure_seed = adventure_seed;
  return options;
}

}  // namespace

// ---------------- HostSession ----------------

HostSession::HostSession(std::unique_ptr<ChannelListener> listener,
                         BattleFactory factory, std::string encounter_id,
                         std::uint32_t adventure_seed)
    : greeter_(std::move(listener), kMaxPendingConnections),
      room_(std::move(factory),
            HostRoomOptions(std::move(encounter_id), adventure_seed)) {}

void HostSession::SelectCharacter(const std::string& character_id) {
  room_.SelectCharacter(character_id);
}

void HostSession::SetReady(bool ready) { room_.SetReady(ready); }

void HostSession::SelectEncounter(const std::string& encounter_id) {
  room_.SelectEncounter(encounter_id);
}

void HostSession::Update() {
  // 房主的游戏只有一个房间，对方填没填房间号都进这一间。
  for (Greeter::Arrival& arrival : greeter_.Poll()) {
    room_.Join(std::move(arrival.channel));
  }
  room_.Update();
  SyncController();
}

void HostSession::ReturnToLobby() {
  room_.ReturnToLobby();
  SyncController();
}

void HostSession::VoteNode(const std::string& node_id) {
  room_.VoteNode(node_id);
  SyncController();
}

SessionState HostSession::state() const {
  if (room_.in_battle() || room_.in_adventure()) {
    return SessionState::kInBattle;
  }
  return room_.remote_count() > 0 ? SessionState::kLobby
                                  : SessionState::kWaitingForGuest;
}

void HostSession::set_battle_observer(BattleObserver* observer) {
  room_.set_local_observer(observer);
}

void HostSession::SyncController() {
  if (!room_.in_battle()) {
    controller_.reset();
  } else if (controller_ == nullptr) {
    controller_.reset(new HostBattleController(&room_));
  }
}

// ---------------- ClientSession ----------------

ClientSession::ClientSession(std::unique_ptr<MessageChannel> host,
                             const std::string& room_code, bool join_only)
    : host_(std::move(host)) {
  host_->Send(Message::Hello(room_code, join_only));
}

ClientSession::~ClientSession() { DropAdventure(); }

void ClientSession::DropAdventure() {
  if (run_ != nullptr) {
    run_->set_op_listener(nullptr);
  }
  run_.reset();
  party_ = PartyState();
}

void ClientSession::SelectCharacter(const std::string& character_id) {
  if (state_ == SessionState::kLobby) {
    host_->Send(Message::SelectCharacter(character_id));
  }
}

void ClientSession::SetReady(bool ready) {
  if (state_ == SessionState::kLobby) {
    host_->Send(Message::SetReady(ready));
  }
}

void ClientSession::SelectEncounter(const std::string& encounter_id) {
  if (state_ == SessionState::kLobby) {
    host_->Send(Message::SelectEncounter(encounter_id));
  }
}

void ClientSession::RequestReturnToLobby() {
  if (state_ == SessionState::kInBattle) {
    host_->Send(Message::ReturnToLobby());
  }
}

void ClientSession::VoteNode(const std::string& node_id) {
  if (in_adventure()) {
    host_->Send(Message::AdventureVote(node_id));
  }
}

void ClientSession::StartAdventure(const Message& message) {
  const std::size_t me = static_cast<std::size_t>(seat_);
  if (me >= message.character_ids.size()) {
    return;  // 主机说的人数和我的位置对不上，这条消息不可信
  }
  DropAdventure();
  try {
    if (message.text.empty()) {
      run_ = CoopAdventure::MakeMemberRun(GameContent::Instance(),
                                          message.character_ids[me],
                                          message.seed, me, message.difficulty);
    } else {
      RunSave save;
      if (!DecodeRunSave(message.text, &save) ||
          save.character_id != message.character_ids[me] ||
          save.difficulty != message.difficulty) {
        host_->Close();
        return;
      }
      run_ = AdventureRun::Restore(GameContent::Instance(),
                                   GenerateCampaign(message.seed), save);
      if (!run_) {
        host_->Close();
        return;
      }
    }
  } catch (const std::exception&) {
    return;  // 不认识的角色：两边的游戏内容不一样，没法一起走
  }
  // 我在副本上每做成一件自己的事，就告诉主机照做一遍。
  MessageChannel* host = host_.get();
  run_->set_op_listener(
      [host](const RunOp& op) { host->Send(Message::AdventureOp(op)); });
  party_ = PartyState();
  controller_.reset();
  state_ = SessionState::kInBattle;
}

void ClientSession::Update() {
  if (state_ == SessionState::kDisconnected) {
    return;
  }
  const std::vector<Message> messages = host_->Receive();
  for (const Message& message : messages) {
    HandleHostMessage(message);
  }
  if (!host_->is_open()) {
    if (host_->reconnect_expired() && refusal_.empty()) {
      refusal_ = "重连超时。请等队友返回房间后重新加入";
    }
    state_ = SessionState::kDisconnected;
  }
}

void ClientSession::HandleHostMessage(const Message& message) {
  switch (message.type) {
    case MessageType::kWelcome:
      seat_ = message.seat;
      dedicated_ = message.dedicated;
      room_code_ = message.room_code;
      break;
    case MessageType::kRefused:
      // 主机不让进，说完原因就会断开。这里先记下原因，界面拿去显示。
      refusal_ = message.text;
      host_->Close();
      break;
    case MessageType::kLobbyState:
      lobby_ = message.lobby;
      // 战斗中收到房间状态，说明主机让大家回到了房间。冒险也到此为止。
      controller_.reset();
      DropAdventure();
      state_ = SessionState::kLobby;
      break;
    case MessageType::kAdventureStart:
      StartAdventure(message);
      break;
    case MessageType::kAdventureState:
      if (in_adventure()) {
        party_ = message.party;
      }
      break;
    case MessageType::kAdventureEnter:
      if (in_adventure()) {
        run_->EnterNode(message.node_id);
      }
      break;
    case MessageType::kBattleStart:
      controller_.reset(new ClientBattleController(host_.get(), seat_));
      controller_->set_observer(battle_observer_);
      state_ = SessionState::kInBattle;
      controller_->HandleMessage(message);
      break;
    case MessageType::kStateUpdate:
    case MessageType::kCommandRejected:
      if (controller_ != nullptr) {
        controller_->HandleMessage(message);
      }
      // 冒险里的战斗打完了：把结果写进自己那一局的副本（主机那边也在
      // 这时候写）。位置号就是我在战斗里的玩家编号。
      if (in_adventure() && message.type == MessageType::kStateUpdate &&
          run_->phase() == RunPhase::kInBattle &&
          (message.snapshot.phase == BattlePhase::kVictory ||
           message.snapshot.phase == BattlePhase::kDefeat)) {
        run_->CompleteBattle(message.snapshot,
                             static_cast<std::size_t>(seat_));
      }
      break;
    default:
      break;  // 其余类型只应该由客机发出，收到就忽略。
  }
}

void ClientSession::set_battle_observer(BattleObserver* observer) {
  battle_observer_ = observer;
  if (controller_ != nullptr) {
    controller_->set_observer(observer);
  }
}

}  // namespace deckbuilder
