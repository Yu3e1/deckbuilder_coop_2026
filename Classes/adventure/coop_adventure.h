// 联机冒险：几名玩家同走一张卷轴。
#ifndef CLASSES_ADVENTURE_COOP_ADVENTURE_H_
#define CLASSES_ADVENTURE_COOP_ADVENTURE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "adventure/adventure_run.h"
#include "core/battle/battle.h"
#include "core/battle/battle_snapshot.h"
#include "core/content/game_content.h"

namespace deckbuilder {

// 联机房间里把对手选成它，开的就不是一场练习战，而是一局联机冒险。
extern const char kAdventureEncounterId[];
// 房间界面上它的名字。
extern const char kAdventureEncounterName[];

// 队伍里一个人现在的样子，给界面看的（谁还在选牌、谁投了哪条路）。
struct PartyMember {
  bool present = false;  // 还在队伍里（没有掉线或退出）
  std::string character_id;
  std::string name;  // 角色的名字
  int hp = 0;
  int max_hp = 0;
  int gold = 0;
  RunPhase phase = RunPhase::kChoosingNode;
  std::string vote;  // 这一步想走的节点 id，还没投时为空
};

struct PartyState {
  std::vector<PartyMember> members;  // 下标是位置号
  int leader = 0;                    // 这一步的带路人是几号位
};

// 一局联机冒险的全部规则（只在主机上运行）：
//
//   - 每名玩家各有一局自己的 AdventureRun：生命、牌组、墨锭、遗物、墨丸
//     各人各的，战后选牌、挑遗物、休整、奇遇、墨坊也是各选各的。
//   - 地图是同一张（同一个种子生成），走哪条路全队一起定：每人投一票，
//     票多的那条路赢；平票时听这一步的「带路人」的。带路人每进一个节点
//     换下一个人，轮流当。
//   - 战斗是全队打同一场（Battle 本来就支持几名玩家）。打赢了，倒下的队友
//     留 1 点生命站起来接着走；全队都倒下，这一局就结束了。
//   - 有人掉线或退出：他不再参加投票和后面的战斗，其余的人接着走。
//
// 每个人的那一局用「全队的种子 + 自己的位置」做随机数种子，所以同一个
// 角色的两个人拿到的奖励牌也不一样。客机上有自己那一局的副本（同样用
// MakeMemberRun 建出来），玩家的操作先在副本上做，再发给主机在这里照做
// 一遍：两边种子相同、操作相同，结果也就相同。
//
// 本类不依赖联机模块，也不运行战斗：它只负责搭好一场 Battle 交出去，
// 再接收最终快照，和 AdventureRun 的做法一样。
class CoopAdventure {
 public:
  // character_ids：按位置顺序，每人选的角色，1 到 kMaxPlayers 个，否则抛出
  // std::invalid_argument；角色 id 不存在时抛出 std::out_of_range。
  CoopAdventure(const GameContent& content,
                const std::vector<std::string>& character_ids,
                std::uint32_t seed, int difficulty);

  CoopAdventure(const CoopAdventure&) = delete;
  CoopAdventure& operator=(const CoopAdventure&) = delete;

  // 建出第 member_index 个人的那一局。主机和客机都用它，保证两边建出来
  // 的一模一样。
  static std::shared_ptr<AdventureRun> MakeMemberRun(
      const GameContent& content, const std::string& character_id,
      std::uint32_t seed, std::size_t member_index, int difficulty);

  std::uint32_t seed() const { return seed_; }
  int difficulty() const { return difficulty_; }
  // 队伍里的位置数，包括已经离开、还没清掉的人。
  std::size_t member_count() const { return members_.size(); }
  bool present(std::size_t member) const;
  std::size_t present_count() const;
  // 第 member 个人的那一局。用 shared_ptr 是因为房主自己的界面也要拿着
  // 0 号位的这一局（见 Room）。
  const std::shared_ptr<AdventureRun>& run(std::size_t member) const {
    return members_[member].run;
  }

  // ---- 选路 ----

  // 在场的人是不是都停在地图上（各自的事都办完了）。
  bool EveryoneOnMap() const;
  // 全队回到地图后才能建立检查点。读档需要相同的角色和座位顺序。
  static std::unique_ptr<CoopAdventure> Restore(
      const GameContent& content, const std::vector<RunSave>& saves);
  // 第 member 个人投票走 node_id。他不在场、不在地图上，或者这个节点
  // 现在走不到时返回 false。可以改票：再投一次就换成新的。
  bool Vote(std::size_t member, const std::string& node_id);
  // 这一步的带路人。队伍里没人时返回 0。
  std::size_t leader() const;
  // 在场的人都在地图上、都投了票，就定下来：全队进入得票最多的节点
  // （平票听带路人的），清空投票，返回这个节点的 id。还定不下来时返回
  // 空字符串，什么都不变。
  std::string ResolveVotes();

  // ---- 各人自己的操作 ----

  // 第 member 个人做了一件只影响他自己的事。不合法时返回 false，状态不变。
  bool ApplyOp(std::size_t member, const RunOp& op);

  // ---- 战斗 ----

  // 全队刚进了一个战斗节点，这场战斗还没搭起来。
  bool BattlePending() const;
  // 搭起这场战斗（还没有 Start）。战斗里的玩家编号就是位置号，所以调用
  // 之前要先 Compact()，把离开的人清掉。seat_names：有人选了同一个角色
  // 时名字后面带的称呼，按位置顺序。不在 BattlePending() 时抛出
  // std::logic_error。
  std::unique_ptr<Battle> CreateBattle(
      const std::vector<std::string>& seat_names);
  // 战斗打完了：把结果写回每个人的那一局。战斗还没打完，或者现在没有
  // 在打的战斗时返回 false。
  bool CompleteBattle(const BattleSnapshot& final_snapshot);
  // 有一场搭好了、还没交回结果的战斗。
  bool battle_running() const { return battle_running_; }

  // ---- 有人离开 ----

  // 第 member 个人掉线或退出了。位置先留着（战斗里的编号不能变），
  // Compact() 时才清掉。
  void Leave(std::size_t member);
  // 把离开的人清掉，后面的人往前补。战斗进行中不能调用（抛出
  // std::logic_error）。
  void Compact();

  // ---- 结局 ----

  // 这一局结束了：通关、全队倒下，或者人都走光了。
  bool IsOver() const;
  bool won() const;

  // 给界面看的队伍状态。
  PartyState View() const;

 private:
  struct Member {
    std::shared_ptr<AdventureRun> run;
    bool present = true;
    std::string vote;
  };

  // 第一个还在场的人；没有时返回 nullptr。
  const Member* FirstPresent() const;

  const GameContent& content_;
  std::uint32_t seed_;
  int difficulty_;
  std::vector<Member> members_;
  // 每场战斗的洗牌种子从这里取。
  std::mt19937 battle_rng_;
  // 全队一共进过几个节点：带路人按它轮换。
  int nodes_entered_ = 0;
  bool battle_running_ = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_COOP_ADVENTURE_H_
