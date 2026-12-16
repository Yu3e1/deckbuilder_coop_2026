#include "net/room.h"

#include "adventure/chapters.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <random>
#include <stdexcept>

namespace deckbuilder {

Room::Room(BattleFactory factory, Options options)
    : factory_(std::move(factory)), options_(std::move(options)) {
  lobby_.encounter_id = options_.encounter_id;
  if (options_.local_host) {
    lobby_.slots[0].connected = true;
  }
}

Room::~Room() { DropAdventure(); }

void Room::DropAdventure() {
  if (adventure_ != nullptr && options_.local_host) {
    adventure_->run(0)->set_op_listener(nullptr);
  }
  adventure_.reset();
  party_ = PartyState();
  adventure_dirty_ = false;
}

int Room::remote_count() const {
  int count = 0;
  for (const std::unique_ptr<MessageChannel>& seat : seats_) {
    if (seat != nullptr) {
      ++count;
    }
  }
  return count;
}

std::shared_ptr<AdventureRun> Room::local_run() const {
  if (!options_.local_host || adventure_ == nullptr) {
    return nullptr;
  }
  return adventure_->run(0);
}

bool Room::Join(std::unique_ptr<MessageChannel> channel) {
  if (playing()) {
    Log("拒绝了一个连接：房间正在战斗中");
    channel->Send(Message::Refused(in_adventure()
                                       ? "这个房间正在冒险途中，中途进不去"
                                       : "这个房间正在战斗中，等他们打完再进"));
    channel->Close();
    return false;
  }
  // 不打仗的时候有人的位置总是排在前面，所以第一个空位就是该坐的位置。
  int seat = -1;
  for (int i = 0; i < kMaxPlayers; ++i) {
    if (!lobby_.slots[static_cast<std::size_t>(i)].connected) {
      seat = i;
      break;
    }
  }
  if (seat < 0) {
    Log("拒绝了一个连接：房间已满");
    channel->Send(Message::Refused("房间已满，最多 " +
                                   std::to_string(kMaxPlayers) + " 人"));
    channel->Close();
    return false;
  }
  seats_[seat] = std::move(channel);
  lobby_.slots[static_cast<std::size_t>(seat)] = LobbySlot();
  lobby_.slots[static_cast<std::size_t>(seat)].connected = true;
  lobby_.notice.clear();
  // 多了一个人，已经点了准备的人要重新确认：不然新来的人还没看清楚，
  // 别人就可能带着他开战了。
  ClearReady();
  seats_[seat]->Send(
      Message::Welcome(seat, !options_.local_host, options_.room_code));
  Log("有玩家加入，坐在 " + SeatName(seat));
  BroadcastLobby();
  return true;
}

void Room::Update() {
  updating_ = true;
  for (int seat = 0; seat < kMaxPlayers; ++seat) {
    if (seats_[seat] == nullptr) {
      continue;
    }
    // 先处理收到的消息，再判断是否断开：对方断开前发的消息不能丢。
    const std::vector<Message> messages = seats_[seat]->Receive();
    for (const Message& message : messages) {
      HandleMessage(seat, message);
    }
    if (!seats_[seat]->is_open()) {
      OnSeatGone(seat);
    }
  }
  updating_ = false;
  // 这一轮里位置有变动（有人离开、打完回房间）：等所有人的消息都按原来的
  // 位置处理完了，再统一往前挪。
  if (settle_pending_) {
    settle_pending_ = false;
    SettleSeats();
  }
  AdvanceAdventure();
  StartBattleIfReady();
}

void Room::SelectCharacter(const std::string& character_id) {
  if (options_.local_host) {
    ChooseCharacter(0, character_id);
  }
}

void Room::SetReady(bool ready) {
  if (options_.local_host) {
    ChooseReady(0, ready);
  }
}

void Room::SelectEncounter(const std::string& encounter_id) {
  if (options_.local_host) {
    ChooseEncounter(0, encounter_id);
  }
}

void Room::Submit(const Command& command) {
  if (options_.local_host && in_battle()) {
    Execute(0, command);
    AdvanceAdventure();
  }
}

void Room::ReturnToLobby() {
  if (options_.local_host && playing()) {
    EndBattle();
  }
}

void Room::VoteNode(const std::string& node_id) {
  if (options_.local_host && in_adventure() && adventure_->Vote(0, node_id)) {
    adventure_dirty_ = true;
    AdvanceAdventure();
  }
}

void Room::HandleMessage(int seat, const Message& message) {
  switch (message.type) {
    case MessageType::kSelectCharacter:
      ChooseCharacter(seat, message.character_id);
      break;
    case MessageType::kSetReady:
      ChooseReady(seat, message.ready);
      break;
    case MessageType::kSelectEncounter:
      ChooseEncounter(seat, message.encounter_id);
      break;
    case MessageType::kCommand:
      if (in_battle()) {
        Execute(seat, message.command);
      }
      break;
    case MessageType::kReturnToLobby:
      // 房主开的房间里由房主决定。服务器上的房间谁都可以，但只有打完了
      // 才行：不能一个人中途把大家的战斗取消掉。
      // 冒险里要等这一局结束（通关或全队倒下）。
      if (!options_.local_host &&
          (in_adventure() ? adventure_->IsOver()
                          : in_battle() && battle_->IsOver())) {
        Log(SeatName(seat) + " 选择返回房间");
        EndBattle();
      }
      break;
    case MessageType::kAdventureVote:
      if (in_adventure() &&
          adventure_->Vote(static_cast<std::size_t>(seat), message.node_id)) {
        adventure_dirty_ = true;
      }
      break;
    case MessageType::kAdventureOp:
      if (in_adventure()) {
        if (adventure_->ApplyOp(static_cast<std::size_t>(seat), message.op)) {
          adventure_dirty_ = true;
        } else {
          // 正常情况下不会发生：客户端只会发在自己副本上已经做成的操作。
          Log(SeatName(seat) + " 发来的冒险操作对不上，已忽略");
        }
      }
      break;
    default:
      break;  // 其余类型只应该由主机发出，收到就忽略。
  }
}

void Room::ChooseCharacter(int seat, const std::string& character_id) {
  if (playing()) {
    return;
  }
  LobbySlot& slot = lobby_.slots[static_cast<std::size_t>(seat)];
  slot.character_id = character_id;
  slot.ready = false;  // 换角色后需要重新准备
  Log(SeatName(seat) + " 选了角色 " + character_id);
  BroadcastLobby();
}

void Room::ChooseReady(int seat, bool ready) {
  if (playing()) {
    return;
  }
  LobbySlot& slot = lobby_.slots[static_cast<std::size_t>(seat)];
  // 没选角色不能准备。
  slot.ready = ready && !slot.character_id.empty();
  BroadcastLobby();
}

void Room::ChooseEncounter(int seat, const std::string& encounter_id) {
  // 房主开的房间只有房主能换；服务器上的房间谁都能换。
  const bool allowed_seat = IsLocalSeat(seat) || !options_.local_host;
  if (playing() || !allowed_seat || !IsAllowedEncounter(encounter_id) ||
      encounter_id == lobby_.encounter_id) {
    return;
  }
  lobby_.encounter_id = encounter_id;
  // 对手变了，每个人都要重新确认。
  ClearReady();
  Log(SeatName(seat) + " 把对手换成了 " + encounter_id);
  BroadcastLobby();
}

void Room::Execute(int seat, const Command& command) {
  // 玩家编号以命令从哪个位置来为准，不相信消息里自己填的：
  // 这样一名玩家不可能替另一名玩家出牌。
  Command theirs = command;
  theirs.player = seat;
  const int before = battle_->log().last_sequence();
  const CommandResult result = battle_->Execute(theirs);
  if (!result.ok()) {
    // 被拒绝的命令没有改变任何状态，只需要告诉发命令的人。
    if (IsLocalSeat(seat)) {
      if (local_observer_ != nullptr) {
        local_observer_->OnCommandRejected(result.reason);
      }
    } else {
      seats_[seat]->Send(Message::CommandRejected(result.reason));
    }
    return;
  }
  Publish(before, MessageType::kStateUpdate);
}

void Room::OnSeatGone(int seat) {
  seats_[seat].reset();
  lobby_.slots[static_cast<std::size_t>(seat)] = LobbySlot();
  if (in_adventure()) {
    Log(SeatName(seat) + " 离开了冒险");
    // 缩编后原座位和个人种子已不同，保留原队伍最后的完整存档。
    save_enabled_ = false;
    if (player_count() == 0) {
      // 人都走了，这一局没有人走了。
      battle_.reset();
      DropAdventure();
      lobby_.notice.clear();
      return;
    }
    // 正打着的话他的角色倒下，其余的人接着打；之后他不再投票和参战。
    // 位置等这一轮处理完、并且不在打仗的时候再往前补。
    if (adventure_->battle_running() && battle_ != nullptr) {
      const int before = battle_->log().last_sequence();
      battle_->Forfeit(seat);
      if (battle_->log().last_sequence() != before) {
        Publish(before, MessageType::kStateUpdate);
      }
    }
    adventure_->Leave(static_cast<std::size_t>(seat));
    adventure_dirty_ = true;
    return;
  }
  if (!in_battle()) {
    Log(SeatName(seat) + " 离开了房间");
    ClearReady();
    lobby_.notice = "有玩家离开了房间。";
    SettleSeats();
    return;
  }
  Log(SeatName(seat) + " 断开了连接");
  if (player_count() == 0) {
    // 人都走了，这场战斗没有人打了。
    battle_.reset();
    lobby_.notice.clear();
    return;
  }
  // 他的角色倒下，其余的人接着打。位置先空着，回到房间时再往前挪：
  // 战斗中位置号就是玩家编号，不能变。
  const int before = battle_->log().last_sequence();
  battle_->Forfeit(seat);
  if (battle_->log().last_sequence() != before) {
    Publish(before, MessageType::kStateUpdate);
  }
}

void Room::CompactSeats() {
  int next = options_.local_host ? 1 : 0;
  for (int seat = next; seat < kMaxPlayers; ++seat) {
    if (seats_[seat] == nullptr) {
      continue;
    }
    if (seat != next) {
      seats_[next] = std::move(seats_[seat]);
      lobby_.slots[static_cast<std::size_t>(next)] =
          lobby_.slots[static_cast<std::size_t>(seat)];
      lobby_.slots[static_cast<std::size_t>(seat)] = LobbySlot();
      // 告诉他换到了几号位：位置号也是他在战斗里的玩家编号。
      seats_[next]->Send(
          Message::Welcome(next, !options_.local_host, options_.room_code));
    }
    ++next;
  }
}

void Room::SettleSeats() {
  if (updating_) {
    settle_pending_ = true;
    return;
  }
  CompactSeats();
  if (player_count() <= 1) {
    lobby_.notice.clear();  // 只剩一个人或者没人了，不需要提示谁走了
  }
  BroadcastLobby();
}

void Room::StartBattleIfReady() {
  if (playing() || !lobby_.EveryoneReady()) {
    return;
  }
  std::vector<std::string> character_ids;
  for (const LobbySlot& slot : lobby_.slots) {
    if (slot.connected) {
      character_ids.push_back(slot.character_id);
    }
  }
  const bool adventure = lobby_.encounter_id == kAdventureEncounterId;
  std::unique_ptr<Battle> battle;
  try {
    if (adventure) {
      StartAdventure(character_ids);
      return;
    }
    battle = factory_(character_ids, lobby_.encounter_id);
    if (battle == nullptr) {
      throw std::runtime_error("battle factory returned nothing");
    }
  } catch (const std::exception& error) {
    // 开战失败（例如有人发来了不存在的角色）：取消准备，留在房间。
    last_error_ = error.what();
    lobby_.notice = "无法开始战斗：" + last_error_;
    ClearReady();
    Log(lobby_.notice);
    BroadcastLobby();
    return;
  }
  last_error_.clear();
  lobby_.notice.clear();
  battle_ = std::move(battle);
  result_logged_ = false;
  std::string who;
  for (const std::string& id : character_ids) {
    who += (who.empty() ? "" : "、") + id;
  }
  Log("战斗开始：" + who + "，对手 " + lobby_.encounter_id);
  battle_->Start();
  Publish(0, MessageType::kBattleStart);
}

void Room::StartAdventure(const std::vector<std::string>& character_ids) {
  const std::uint32_t seed = options_.adventure_seed != 0
                                 ? options_.adventure_seed
                                 : std::random_device()();
  const int difficulty = 0;
  std::vector<RunSave> saves;
  if (options_.load) saves = options_.load();
  if (!saves.empty()) {
    std::vector<std::string> saved_ids;
    for (const auto& save : saves) saved_ids.push_back(save.character_id);
    if (saved_ids != character_ids)
      throw std::runtime_error("请按上次的座位顺序选择原角色");
    adventure_ = CoopAdventure::Restore(GameContent::Instance(), saves);
    if (!adventure_) throw std::runtime_error("队伍存档不匹配");
    Log("已恢复全队地图进度");
  } else {
    adventure_.reset(new CoopAdventure(GameContent::Instance(), character_ids,
                                       seed, difficulty));
  }
  save_enabled_ = static_cast<bool>(options_.save);
  saved_floor_ = -1;
  last_error_.clear();
  lobby_.notice.clear();
  adventure_dirty_ = false;
  if (options_.local_host) {
    // 房主的界面直接在 0 号位的这一局上操作，不经过网络；这里只要知道
    // 「有变化了」，好把新的队伍状态发给大家。
    adventure_->run(0)->set_op_listener(
        [this](const RunOp&) { adventure_dirty_ = true; });
  }
  std::string who;
  for (const std::string& id : character_ids) {
    who += (who.empty() ? "" : "、") + id;
  }
  Log("联机冒险开始：" + who);
  auto start = Message::AdventureStart(adventure_->seed(), adventure_->difficulty(),
                                       character_ids);
  if (saves.empty()) {
    Broadcast(start);
  } else {
    for (std::size_t i = 0; i < saves.size(); ++i) {
      start.text = EncodeRunSave(saves[i]);
      seats_[i]->Send(start);
    }
  }
  BroadcastParty();
}

void Room::AdvanceAdventure() {
  if (!in_adventure()) {
    return;
  }
  bool changed = adventure_dirty_;
  adventure_dirty_ = false;
  // 战斗打完了：把结果写回每个人的那一局。打完的这场战斗先留着（界面还
  // 停在结算画面上），下一场开始时才换掉。
  if (adventure_->battle_running() && battle_ != nullptr &&
      battle_->IsOver()) {
    adventure_->CompleteBattle(battle_->Snapshot());
    changed = true;
  }
  if (!adventure_->battle_running()) {
    // 不在打仗：先把离开的人留下的位置补上，冒险里的位置和房间里的位置
    // 一起往前挪，保持一一对应。
    if (adventure_->present_count() != adventure_->member_count()) {
      adventure_->Compact();
      CompactSeats();
      changed = true;
    }
    const std::string node_id = adventure_->ResolveVotes();
    if (!node_id.empty()) {
      changed = true;
      Log("全队进入节点 " + node_id);
      Broadcast(Message::AdventureEnter(node_id));
      if (adventure_->BattlePending()) {
        std::vector<std::string> seat_names;
        for (std::size_t i = 0; i < adventure_->member_count(); ++i) {
          seat_names.push_back(SeatName(static_cast<int>(i)));
        }
        battle_ = adventure_->CreateBattle(seat_names);
        result_logged_ = false;
        battle_->Start();
        Publish(0, MessageType::kBattleStart);
      }
    }
  }
  if (changed) {
    BroadcastParty();
  }
}

void Room::BroadcastParty() {
  SaveCheckpoint();
  party_ = adventure_->View();
  Broadcast(Message::AdventureState(party_));
}

void Room::EndBattle() {
  if (in_adventure()) {
    Log("冒险结束，回到房间");
  }
  DropAdventure();
  battle_.reset();
  ClearReady();
  // 战斗中离开的人留下的空位这时补上；客户端收到房间状态后回到房间界面。
  SettleSeats();
}

void Room::Publish(int after_sequence, MessageType type) {
  snapshot_ = battle_->Snapshot();
  const std::vector<BattleEvent> events =
      battle_->log().EventsAfter(after_sequence);
  // 先发给连进来的人，再通知本机界面：每个人收到的是同一批事件和同一份
  // 快照。
  if (type == MessageType::kBattleStart) {
    Broadcast(Message::BattleStart(events, snapshot_));
  } else {
    Broadcast(Message::StateUpdate(events, snapshot_));
  }
  if (options_.local_host && local_observer_ != nullptr) {
    for (const BattleEvent& event : events) {
      local_observer_->OnBattleEvent(event);
    }
    local_observer_->OnSnapshot(snapshot_);
  }
  if (battle_->IsOver() && !result_logged_) {
    result_logged_ = true;
    Log(snapshot_.phase == BattlePhase::kVictory ? "战斗结束：胜利"
                                                 : "战斗结束：失败");
  }
}

void Room::Broadcast(const Message& message) {
  for (const std::unique_ptr<MessageChannel>& seat : seats_) {
    if (seat != nullptr) {
      seat->Send(message);
    }
  }
}

void Room::BroadcastLobby() { Broadcast(Message::Lobby(lobby_)); }

void Room::ClearReady() {
  for (LobbySlot& slot : lobby_.slots) {
    slot.ready = false;
  }
}

bool Room::IsAllowedEncounter(const std::string& encounter_id) const {
  return options_.encounter_ids.empty() ||
         std::find(options_.encounter_ids.begin(),
                   options_.encounter_ids.end(),
                   encounter_id) != options_.encounter_ids.end();
}

std::string Room::SeatName(int seat) const {
  if (IsLocalSeat(seat)) {
    return "房主";
  }
  return std::to_string(seat + 1) + " 号位";
}

void Room::Log(const std::string& line) const {
  if (logger_) {
    logger_(line);
  }
}

void Room::SaveCheckpoint() {
  if (!save_enabled_) return;
  if (adventure_->IsOver()) {
    if (!options_.save({})) Log("无法清除已结束的存档");
    save_enabled_ = false;
    return;
  }
  if (!adventure_->EveryoneOnMap()) return;
  const auto& run = *adventure_->run(0);
  const int floor = static_cast<int>(run.chapter_index() * chapters::kFloors +
                                     run.path().size());
  if (floor == saved_floor_) return;
  std::vector<RunSave> saves;
  for (std::size_t i = 0; i < adventure_->member_count(); ++i)
    saves.push_back(adventure_->run(i)->Save());
  if (options_.save(saves)) {
    saved_floor_ = floor;
    Log("全队进度已保存，完成 " + std::to_string(floor) + " 层");
  } else {
    Log("保存失败，请检查存档目录");
  }
}

}  // namespace deckbuilder
