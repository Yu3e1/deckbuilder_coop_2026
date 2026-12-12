// 联机测试的工具：内存通道、测试用的战斗工厂、记录通知的观察者。
#ifndef TESTS_NET_NET_TEST_SUPPORT_H_
#define TESTS_NET_NET_TEST_SUPPORT_H_

#include <deque>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "net/channel.h"
#include "net/session.h"
#include "test_support.h"

namespace test {

// 一对内存通道共用的状态。
struct LoopbackLink {
  std::deque<std::string> to_first;
  std::deque<std::string> to_second;
  bool open = true;
};

// 不经过网络的通道：一端 Send 的消息，另一端 Receive 时取到。
// 中间仍然经过 EncodeMessage / DecodeMessage，所以编解码也被一起测到。
class LoopbackChannel : public MessageChannel {
 public:
  LoopbackChannel(std::shared_ptr<LoopbackLink> link, bool is_first)
      : link_(std::move(link)), is_first_(is_first) {}
  // 和真实的套接字一样：这一端销毁，连接就断了（对面会看到 is_open 为假）。
  ~LoopbackChannel() override { link_->open = false; }

  void Send(const Message& message) override {
    if (!link_->open) {
      return;
    }
    (is_first_ ? link_->to_second : link_->to_first)
        .push_back(EncodeMessage(message));
  }

  std::vector<Message> Receive() override {
    std::vector<Message> messages;
    std::deque<std::string>& inbox =
        is_first_ ? link_->to_first : link_->to_second;
    while (!inbox.empty()) {
      messages.push_back(DecodeMessage(inbox.front()));
      inbox.pop_front();
    }
    return messages;
  }

  bool is_open() const override { return link_->open; }
  void Close() override { link_->open = false; }

 private:
  std::shared_ptr<LoopbackLink> link_;
  bool is_first_;
};

// 测试里的「房间门口」：Connect() 模拟一个客机连进来。
class LoopbackListener : public ChannelListener {
 public:
  std::unique_ptr<MessageChannel> Accept() override {
    if (pending_.empty()) {
      return nullptr;
    }
    std::unique_ptr<MessageChannel> channel = std::move(pending_.front());
    pending_.pop_front();
    return channel;
  }

  // 返回客机一端的通道，房主一端排队等待 Accept。
  std::unique_ptr<MessageChannel> Connect() {
    auto link = std::make_shared<LoopbackLink>();
    pending_.push_back(
        std::unique_ptr<MessageChannel>(new LoopbackChannel(link, true)));
    return std::unique_ptr<MessageChannel>(new LoopbackChannel(link, false));
  }

 private:
  std::deque<std::unique_ptr<MessageChannel>> pending_;
};

// 测试用的两个「角色」，只是牌组不同。未知 id 抛异常，和正式的注册表行为一致。
inline std::vector<std::string> DeckFor(const std::string& character_id) {
  if (character_id == "striker") {
    return {"strike6", "strike6", "strike6", "block5", "heavy14"};
  }
  if (character_id == "poisoner") {
    return {"poison4", "detonate", "strike6", "block5", "guard_ally7"};
  }
  throw std::out_of_range("unknown character: " + character_id);
}

// 几名玩家对一个每回合全体攻击 4 点的敌人。character_ids 按位置顺序给出，
// 最多四个。
inline std::unique_ptr<Battle> MakeCoopBattle(
    const std::vector<std::string>& character_ids, int enemy_hp = 40) {
  static const char* const kNames[] = {"房主", "客机", "三号", "四号"};
  std::vector<std::unique_ptr<PlayerCharacter>> players;
  for (std::size_t i = 0; i < character_ids.size(); ++i) {
    players.push_back(Hero(DeckFor(character_ids[i]), kNames[i % 4]));
  }
  std::vector<std::unique_ptr<Enemy>> enemies;
  enemies.push_back(Dummy(enemy_hp, AttackIntent(4, kNoTarget)));
  return std::unique_ptr<Battle>(
      new Battle(std::move(players), std::move(enemies), 11));
}

// 房主的房间和服务器上的房间用的是同一种工厂，两边的测试共用这一个。
// seen_encounter 不为空时，把开战时收到的对手 id 记在里面。
inline Room::BattleFactory CoopFactory(int enemy_hp = 40,
                                       std::string* seen_encounter = nullptr) {
  return [enemy_hp, seen_encounter](
             const std::vector<std::string>& character_ids,
             const std::string& encounter_id) {
    if (seen_encounter != nullptr) {
      *seen_encounter = encounter_id;
    }
    return MakeCoopBattle(character_ids, enemy_hp);
  };
}

// 记录界面会收到的全部通知。
class RecordingObserver : public BattleObserver {
 public:
  void OnBattleEvent(const BattleEvent& event) override {
    sequences.push_back(event.sequence);
  }
  void OnSnapshot(const BattleSnapshot& snapshot) override {
    ++snapshot_count;
    last_snapshot = snapshot;
  }
  void OnCommandRejected(RejectReason reason) override {
    rejections.push_back(reason);
  }

  // 收到的事件序号是否从 1 开始连续、没有重复和遗漏。
  bool SequencesAreContiguous() const {
    for (std::size_t i = 0; i < sequences.size(); ++i) {
      if (sequences[i] != static_cast<int>(i) + 1) {
        return false;
      }
    }
    return true;
  }

  std::vector<int> sequences;
  std::vector<RejectReason> rejections;
  int snapshot_count = 0;
  BattleSnapshot last_snapshot;
};

// 两份快照是否完全相同：编码成字节后比较，所有字段都会被比到。
inline bool SameSnapshot(const BattleSnapshot& a, const BattleSnapshot& b) {
  return EncodeMessage(Message::StateUpdate({}, a)) ==
         EncodeMessage(Message::StateUpdate({}, b));
}

// 某张牌在快照里某位玩家手牌中的下标，没有时返回 -1。
inline int HandIndexIn(const BattleSnapshot& snapshot, PlayerIndex player,
                       const std::string& card_id) {
  const auto& hand = snapshot.players[static_cast<std::size_t>(player)].hand;
  for (std::size_t i = 0; i < hand.size(); ++i) {
    if (hand[i].id == card_id) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

}  // namespace test

#endif  // TESTS_NET_NET_TEST_SUPPORT_H_
