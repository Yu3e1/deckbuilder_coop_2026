// 联机冒险的规则（不涉及网络）：各人各的一局、投票选路、带路人、一起打
// 战斗、有人离开、客机副本和主机保持一致。规则以 docs/design.md 3.10 为准。
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "adventure/adventure_run.h"
#include "adventure/coop_adventure.h"
#include "adventure/run_describe.h"
#include "core/content/game_content.h"
#include "test_framework.h"

namespace {

using namespace deckbuilder;  // NOLINT

using Ids = std::vector<std::string>;

constexpr std::uint32_t kSeed = 20261203;

const GameContent& Content() { return GameContent::Instance(); }

std::unique_ptr<CoopAdventure> NewParty(const Ids& characters,
                                        std::uint32_t seed = kSeed) {
  return std::unique_ptr<CoopAdventure>(
      new CoopAdventure(Content(), characters, seed, 0));
}

// 一场几个人的战斗打完后的快照：每个人剩 hps[i] 点生命，墨丸原样带回。
BattleSnapshot Finished(const CoopAdventure& party, BattlePhase phase,
                        const std::vector<int>& hps) {
  BattleSnapshot snapshot;
  snapshot.phase = phase;
  snapshot.players.resize(party.member_count());
  for (std::size_t i = 0; i < party.member_count(); ++i) {
    snapshot.players[i].hp = i < hps.size() ? hps[i] : 1;
    for (const std::string& id : party.run(i)->state().item_ids()) {
      ItemSnapshot item;
      item.id = id;
      snapshot.players[i].items.push_back(item);
    }
  }
  return snapshot;
}

// 每个人都剩现在这么多生命的胜利。
BattleSnapshot WonUnhurt(const CoopAdventure& party) {
  std::vector<int> hps;
  for (std::size_t i = 0; i < party.member_count(); ++i) {
    hps.push_back(party.run(i)->state().hp());
  }
  return Finished(party, BattlePhase::kVictory, hps);
}

// 一个人把自己手头的事办完（都选第一个能选的），回到地图上。
void FinishPersonal(CoopAdventure& party, std::size_t member) {
  int guard = 0;
  while (guard++ < 50) {
    const AdventureRun& run = *party.run(member);
    RunOp op;
    switch (run.phase()) {
      case RunPhase::kChoosingRelic:
        op.type = RunOpType::kChooseRelic;
        break;
      case RunPhase::kChoosingReward:
        op.type = RunOpType::kChooseReward;
        break;
      case RunPhase::kResting:
        op.type = RunOpType::kRestHeal;
        break;
      case RunPhase::kInEvent:
        op.type = RunOpType::kChooseEventOption;
        while (!run.CanChooseEventOption(static_cast<std::size_t>(op.index))) {
          ++op.index;
        }
        break;
      case RunPhase::kInShop:
        op.type = RunOpType::kLeaveShop;
        break;
      default:
        return;
    }
    party.ApplyOp(member, op);
  }
}

// 全队都投第一个能走的节点，定下来。返回进了哪个节点。
std::string EveryoneVotesFirst(CoopAdventure& party) {
  for (std::size_t i = 0; i < party.member_count(); ++i) {
    if (party.present(i)) {
      party.Vote(i, party.run(i)->AvailableNodeIds()[0]);
    }
  }
  return party.ResolveVotes();
}

// 往前走一步：投票进节点，是战斗就算打赢，然后每个人把自己的事办完。
void StepParty(CoopAdventure& party) {
  EveryoneVotesFirst(party);
  if (party.BattlePending()) {
    party.Compact();
    party.CreateBattle({});
    party.CompleteBattle(WonUnhurt(party));
  }
  for (std::size_t i = 0; i < party.member_count(); ++i) {
    if (party.present(i)) {
      FinishPersonal(party, i);
    }
  }
}

std::string Describe(const AdventureRun& run) { return test::DescribeRun(run); }

}  // namespace

// ---- 各人各的一局，同一张地图 ----

TEST(CoopRun_EveryoneHasTheirOwnRunOnTheSameMap) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  EXPECT_EQ(party->member_count(), 3u);
  EXPECT_EQ(party->present_count(), 3u);
  EXPECT_EQ(party->run(0)->state().character_id(), std::string("inkguard"));
  EXPECT_EQ(party->run(1)->state().character_id(), std::string("blightscribe"));
  // 地图是同一张：能走的节点一样。
  EXPECT_TRUE(party->run(0)->AvailableNodeIds() ==
              party->run(1)->AvailableNodeIds());
  EXPECT_TRUE(party->run(0)->AvailableNodeIds() ==
              party->run(2)->AvailableNodeIds());
  EXPECT_TRUE(party->EveryoneOnMap());
  EXPECT_FALSE(party->IsOver());
}

TEST(CoopRun_NeedsOneToFourPlayers) {
  EXPECT_THROW(NewParty({}), std::invalid_argument);
  EXPECT_THROW(NewParty({"inkguard", "inkguard", "inkguard", "inkguard",
                         "inkguard"}),
               std::invalid_argument);
  EXPECT_THROW(NewParty({"nobody"}), std::out_of_range);
}

TEST(CoopRun_SameCharacterGetsDifferentRewards) {
  // 两个人选了同一个角色：各用各的随机数，一路上拿到的奖励牌不会全一样。
  auto party = NewParty({"inkguard", "inkguard"});
  bool differed = false;
  for (int i = 0; i < 6 && !party->IsOver(); ++i) {
    EveryoneVotesFirst(*party);
    if (party->BattlePending()) {
      party->CreateBattle({});
      party->CompleteBattle(WonUnhurt(*party));
    }
    if (party->run(0)->phase() == RunPhase::kChoosingReward &&
        party->run(0)->reward_choices() != party->run(1)->reward_choices()) {
      differed = true;
    }
    FinishPersonal(*party, 0);
    FinishPersonal(*party, 1);
  }
  EXPECT_TRUE(differed);
}

// ---- 投票选路 ----

TEST(CoopRun_NodeIsEnteredOnlyWhenEveryoneHasVoted) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  const std::string start = party->run(0)->AvailableNodeIds()[0];
  EXPECT_TRUE(party->Vote(0, start));
  EXPECT_TRUE(party->Vote(1, start));
  EXPECT_EQ(party->ResolveVotes(), std::string(""));
  EXPECT_TRUE(party->EveryoneOnMap());
  EXPECT_EQ(party->View().members[0].vote, start);
  EXPECT_EQ(party->View().members[2].vote, std::string(""));

  EXPECT_TRUE(party->Vote(2, start));
  EXPECT_EQ(party->ResolveVotes(), start);
  // 全队一起进了这个节点，票清空了。
  for (std::size_t i = 0; i < 3; ++i) {
    EXPECT_EQ(party->run(i)->current_node()->id(), start);
    EXPECT_EQ(party->View().members[i].vote, std::string(""));
  }
}

TEST(CoopRun_VoteForAnUnreachableNodeIsRejected) {
  auto party = NewParty({"inkguard", "blightscribe"});
  EXPECT_FALSE(party->Vote(0, "no_such_node"));
  EXPECT_FALSE(party->Vote(5, party->run(0)->AvailableNodeIds()[0]));
  EXPECT_EQ(party->View().members[0].vote, std::string(""));
}

TEST(CoopRun_MajorityWinsAndTheGuideBreaksTies) {
  // 一直走到有岔路的地方，再看投票。
  auto party = NewParty({"inkguard", "blightscribe", "inkguard", "blightscribe"});
  int guard = 0;
  while (party->run(0)->AvailableNodeIds().size() < 2 && guard++ < 20) {
    StepParty(*party);
  }
  const Ids choices = party->run(0)->AvailableNodeIds();
  EXPECT_TRUE(choices.size() >= 2);

  // 三比一：票多的赢，不管带路人投的是哪边。
  auto majority = NewParty({"inkguard", "blightscribe", "inkguard", "blightscribe"});
  guard = 0;
  while (majority->run(0)->AvailableNodeIds().size() < 2 && guard++ < 20) {
    StepParty(*majority);
  }
  const std::size_t guide = majority->leader();
  for (std::size_t i = 0; i < 4; ++i) {
    majority->Vote(i, i == guide ? choices[0] : choices[1]);
  }
  EXPECT_EQ(majority->ResolveVotes(), choices[1]);

  // 二比二：听带路人的。
  const std::size_t leader = party->leader();
  for (std::size_t i = 0; i < 4; ++i) {
    // 带路人和他后面那个人投 choices[1]，另外两个人投 choices[0]。
    const bool with_leader = i == leader || i == (leader + 1) % 4;
    party->Vote(i, with_leader ? choices[1] : choices[0]);
  }
  EXPECT_EQ(party->ResolveVotes(), choices[1]);
}

TEST(CoopRun_GuideRotatesEveryNode) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  EXPECT_EQ(party->leader(), 0u);
  StepParty(*party);
  EXPECT_EQ(party->leader(), 1u);
  StepParty(*party);
  EXPECT_EQ(party->leader(), 2u);
  StepParty(*party);
  EXPECT_EQ(party->leader(), 0u);
  EXPECT_EQ(party->View().leader, 0);
}

TEST(CoopRun_VoteCanBeChangedBeforeItIsSettled) {
  auto party = NewParty({"inkguard", "blightscribe"});
  int guard = 0;
  while (party->run(0)->AvailableNodeIds().size() < 2 && guard++ < 20) {
    StepParty(*party);
  }
  const Ids choices = party->run(0)->AvailableNodeIds();
  EXPECT_TRUE(choices.size() >= 2);
  party->Vote(0, choices[0]);
  party->Vote(0, choices[1]);
  EXPECT_EQ(party->View().members[0].vote, choices[1]);
  party->Vote(1, choices[1]);
  EXPECT_EQ(party->ResolveVotes(), choices[1]);
}

// ---- 一起打战斗 ----

TEST(CoopRun_BattleHasEveryoneAndScalesTheEnemies) {
  auto solo = NewParty({"inkguard"});
  auto trio = NewParty({"inkguard", "blightscribe", "inkguard"});
  EveryoneVotesFirst(*solo);
  EveryoneVotesFirst(*trio);
  EXPECT_TRUE(solo->BattlePending());
  EXPECT_TRUE(trio->BattlePending());

  std::unique_ptr<Battle> one = solo->CreateBattle({});
  std::unique_ptr<Battle> three =
      trio->CreateBattle({"1 号位", "2 号位", "3 号位"});
  EXPECT_TRUE(solo->battle_running());
  EXPECT_FALSE(trio->BattlePending());
  one->Start();
  three->Start();
  const BattleSnapshot small_fight = one->Snapshot();
  const BattleSnapshot big_fight = three->Snapshot();
  EXPECT_EQ(big_fight.players.size(), 3u);
  // 三个人：敌人生命是一个人时的两倍（1.4 的表）。
  EXPECT_EQ(big_fight.enemies[0].max_hp, small_fight.enemies[0].max_hp * 2);
  // 两个人选了同一个角色：名字后面带位置。
  EXPECT_EQ(big_fight.players[0].name, std::string("砚卫（1 号位）"));
  EXPECT_EQ(big_fight.players[1].name, std::string("蚀师"));
  EXPECT_EQ(big_fight.players[2].name, std::string("砚卫（3 号位）"));
  // 各人带各人的生命。
  EXPECT_EQ(big_fight.players[1].max_hp, trio->run(1)->state().max_hp());
}

TEST(CoopRun_VictoryGivesEveryoneTheirOwnResultAndRevivesTheFallen) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  EveryoneVotesFirst(*party);
  party->CreateBattle({});
  // 还没打完的快照不收。
  BattleSnapshot unfinished = WonUnhurt(*party);
  unfinished.phase = BattlePhase::kPlayerTurn;
  EXPECT_FALSE(party->CompleteBattle(unfinished));
  EXPECT_TRUE(party->battle_running());

  EXPECT_TRUE(party->CompleteBattle(
      Finished(*party, BattlePhase::kVictory, {40, 0, 12})));
  EXPECT_FALSE(party->battle_running());
  EXPECT_EQ(party->run(0)->state().hp(), 40);
  // 倒下的队友打赢后留 1 点生命站起来。
  EXPECT_EQ(party->run(1)->state().hp(), 1);
  EXPECT_EQ(party->run(2)->state().hp(), 12);
  for (std::size_t i = 0; i < 3; ++i) {
    EXPECT_EQ(party->run(i)->battles_won(), 1);
    EXPECT_FALSE(party->run(i)->IsOver());
  }
  // 同一份结果不能交两次。
  EXPECT_FALSE(party->CompleteBattle(
      Finished(*party, BattlePhase::kVictory, {40, 0, 12})));
}

TEST(CoopRun_EveryoneFinishesTheirOwnRewardsBeforeTheNextVote) {
  auto party = NewParty({"inkguard", "blightscribe"});
  EveryoneVotesFirst(*party);
  party->CreateBattle({});
  party->CompleteBattle(WonUnhurt(*party));
  EXPECT_EQ(party->run(0)->phase(), RunPhase::kChoosingReward);
  EXPECT_EQ(party->run(1)->phase(), RunPhase::kChoosingReward);

  // 0 号位选了牌回到地图，1 号位还在选：定不下来。
  const std::size_t deck_before = party->run(0)->state().deck_ids().size();
  RunOp take;
  take.type = RunOpType::kChooseReward;
  take.index = 1;
  EXPECT_TRUE(party->ApplyOp(0, take));
  EXPECT_EQ(party->run(0)->state().deck_ids().size(), deck_before + 1);
  EXPECT_EQ(party->run(1)->phase(), RunPhase::kChoosingReward);
  EXPECT_FALSE(party->EveryoneOnMap());
  EXPECT_TRUE(party->Vote(0, party->run(0)->AvailableNodeIds()[0]));
  // 还在选牌的人投不了票。
  EXPECT_FALSE(party->Vote(1, party->run(0)->AvailableNodeIds()[0]));
  EXPECT_EQ(party->ResolveVotes(), std::string(""));

  // 不合法的操作（下标越界、不在那个阶段）被拒绝，状态不变。
  RunOp bad;
  bad.type = RunOpType::kChooseReward;
  bad.index = 99;
  EXPECT_FALSE(party->ApplyOp(1, bad));
  bad.index = -1;
  EXPECT_FALSE(party->ApplyOp(1, bad));
  bad.type = RunOpType::kLeaveShop;
  bad.index = 0;
  EXPECT_FALSE(party->ApplyOp(1, bad));
  EXPECT_EQ(party->run(1)->phase(), RunPhase::kChoosingReward);

  RunOp skip;
  skip.type = RunOpType::kSkipReward;
  EXPECT_TRUE(party->ApplyOp(1, skip));
  EXPECT_TRUE(party->EveryoneOnMap());
  EXPECT_TRUE(party->Vote(1, party->run(1)->AvailableNodeIds()[0]));
  EXPECT_FALSE(party->ResolveVotes().empty());
}

TEST(CoopRun_DefeatEndsTheRunForEveryone) {
  auto party = NewParty({"inkguard", "blightscribe"});
  EveryoneVotesFirst(*party);
  party->CreateBattle({});
  EXPECT_TRUE(
      party->CompleteBattle(Finished(*party, BattlePhase::kDefeat, {0, 0})));
  EXPECT_TRUE(party->IsOver());
  EXPECT_FALSE(party->won());
  EXPECT_EQ(party->run(0)->phase(), RunPhase::kDefeat);
  EXPECT_EQ(party->run(1)->phase(), RunPhase::kDefeat);
}

TEST(CoopRun_WholeRunCanBeWonTogether) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard", "blightscribe"});
  int guard = 0;
  while (!party->IsOver() && guard++ < 200) {
    StepParty(*party);
  }
  EXPECT_TRUE(party->IsOver());
  EXPECT_TRUE(party->won());
  for (std::size_t i = 0; i < 4; ++i) {
    EXPECT_EQ(party->run(i)->phase(), RunPhase::kVictory);
    // 每个人都走完了两章，一路上各自攒了牌和遗物。
    EXPECT_EQ(party->run(i)->chapter_index(), 2u);
    EXPECT_TRUE(party->run(i)->state().deck_ids().size() > 10u);
  }
}

// ---- 有人离开 ----

TEST(CoopRun_TheRestGoOnWhenSomeoneLeaves) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  const std::string start = party->run(0)->AvailableNodeIds()[0];
  party->Vote(0, start);
  party->Vote(2, start);
  EXPECT_EQ(party->ResolveVotes(), std::string(""));
  // 1 号位一直没投票，然后掉线了：剩下两个人的票就够了。
  party->Leave(1);
  EXPECT_FALSE(party->present(1));
  EXPECT_EQ(party->present_count(), 2u);
  EXPECT_EQ(party->ResolveVotes(), start);
  EXPECT_TRUE(party->BattlePending());

  // 开打之前把走了的人清掉，后面的人往前补，战斗里只有两个人。
  party->Compact();
  EXPECT_EQ(party->member_count(), 2u);
  std::unique_ptr<Battle> battle = party->CreateBattle({});
  battle->Start();
  EXPECT_EQ(battle->Snapshot().players.size(), 2u);
}

TEST(CoopRun_LeavingDuringABattleKeepsTheSeatsUntilItEnds) {
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  EveryoneVotesFirst(*party);
  party->CreateBattle({});
  party->Leave(0);
  // 战斗里的玩家编号不能变：位置先留着，这时候不能清。
  EXPECT_EQ(party->member_count(), 3u);
  EXPECT_THROW(party->Compact(), std::logic_error);
  EXPECT_TRUE(party->CompleteBattle(
      Finished(*party, BattlePhase::kVictory, {0, 30, 20})));
  // 留下的两个人拿到各自的结果。
  EXPECT_EQ(party->run(1)->state().hp(), 30);
  EXPECT_EQ(party->run(2)->state().hp(), 20);
  party->Compact();
  EXPECT_EQ(party->member_count(), 2u);
  EXPECT_EQ(party->run(0)->state().hp(), 30);
  // 带路人只在留下的人里轮。
  EXPECT_TRUE(party->leader() < 2u);
}

TEST(CoopRun_RunIsOverWhenEveryoneHasLeft) {
  auto party = NewParty({"inkguard", "blightscribe"});
  party->Leave(0);
  EXPECT_FALSE(party->IsOver());
  party->Leave(1);
  EXPECT_TRUE(party->IsOver());
  EXPECT_FALSE(party->won());
  EXPECT_EQ(party->ResolveVotes(), std::string(""));
  EXPECT_FALSE(party->BattlePending());
}

// ---- 客机的副本 ----

TEST(CoopRun_ClientReplicaStaysIdenticalToTheHostCopy) {
  // 主机上有全队每个人的一局；1 号位的客机上有他自己那一局的副本。
  // 玩家在副本上操作，副本把每一步告诉主机（op_listener），主机照做。
  auto party = NewParty({"inkguard", "blightscribe", "inkguard"});
  const std::size_t me = 1;
  std::shared_ptr<AdventureRun> replica =
      CoopAdventure::MakeMemberRun(Content(), "blightscribe", kSeed, me, 0);
  int ops_sent = 0;
  replica->set_op_listener([&party, &ops_sent, me](const RunOp& op) {
    ++ops_sent;
    EXPECT_TRUE(party->ApplyOp(me, op));
  });
  EXPECT_EQ(Describe(*replica), Describe(*party->run(me)));

  int guard = 0;
  while (!party->IsOver() && guard++ < 200) {
    // 我在副本上看到的能走的节点和主机上一样，投第一个。
    for (std::size_t i = 0; i < party->member_count(); ++i) {
      party->Vote(i, replica->AvailableNodeIds()[0]);
    }
    const std::string entered = party->ResolveVotes();
    EXPECT_FALSE(entered.empty());
    EXPECT_TRUE(replica->EnterNode(entered));  // 主机通知：全队进了这个节点
    if (party->BattlePending()) {
      party->CreateBattle({});
      const BattleSnapshot result = WonUnhurt(*party);
      party->CompleteBattle(result);
      EXPECT_TRUE(replica->CompleteBattle(result, me));  // 客机收到的同一份
    }
    EXPECT_EQ(Describe(*replica), Describe(*party->run(me)));
    // 我自己的事在副本上做，每一步都自动转给主机。
    int inner = 0;
    while (!replica->IsOver() && replica->phase() != RunPhase::kChoosingNode &&
           inner++ < 50) {
      switch (replica->phase()) {
        case RunPhase::kChoosingRelic:
          replica->ChooseRelic(1);
          break;
        case RunPhase::kChoosingReward:
          replica->ChooseReward(2);
          break;
        case RunPhase::kResting:
          if (!replica->UpgradableCardIndices().empty()) {
            replica->RestUpgrade(replica->UpgradableCardIndices()[0]);
          } else {
            replica->RestHeal();
          }
          break;
        case RunPhase::kInEvent: {
          std::size_t option = 0;
          while (!replica->CanChooseEventOption(option)) {
            ++option;
          }
          replica->ChooseEventOption(option);
          break;
        }
        case RunPhase::kInShop:
          // 买得起就买第一张牌，再离开；买不起的那一下不会发给主机。
          replica->BuyCard(0);
          replica->LeaveShop();
          break;
        default:
          break;
      }
      EXPECT_EQ(Describe(*replica), Describe(*party->run(me)));
    }
    FinishPersonal(*party, 0);
    FinishPersonal(*party, 2);
  }
  EXPECT_TRUE(party->won());
  EXPECT_EQ(replica->phase(), RunPhase::kVictory);
  EXPECT_TRUE(ops_sent > 10);
  EXPECT_EQ(Describe(*replica), Describe(*party->run(me)));
}

TEST(CoopRun_FailedOperationsAreNotReported) {
  std::shared_ptr<AdventureRun> run =
      CoopAdventure::MakeMemberRun(Content(), "inkguard", kSeed, 0, 0);
  std::vector<RunOp> seen;
  run->set_op_listener([&seen](const RunOp& op) { seen.push_back(op); });
  // 还在地图上：这些操作都不成立，不会通知。
  EXPECT_FALSE(run->ChooseReward(0));
  EXPECT_FALSE(run->RestHeal());
  EXPECT_FALSE(run->LeaveShop());
  EXPECT_TRUE(seen.empty());
  // 选路和战斗结果是全队的事，也不走这条通知。
  run->EnterNode(run->AvailableNodeIds()[0]);
  EXPECT_TRUE(seen.empty());
  BattleSnapshot won;
  won.phase = BattlePhase::kVictory;
  won.players.resize(1);
  won.players[0].hp = 50;
  EXPECT_TRUE(run->CompleteBattle(won));
  EXPECT_TRUE(seen.empty());
  EXPECT_EQ(run->phase(), RunPhase::kChoosingReward);
  EXPECT_TRUE(run->ChooseReward(2));
  EXPECT_EQ(seen.size(), 1u);
  EXPECT_TRUE(seen[0].type == RunOpType::kChooseReward);
  EXPECT_EQ(seen[0].index, 2);
}

TEST(CoopRun_CompleteBattleReadsTheRightPlayer) {
  std::shared_ptr<AdventureRun> run =
      CoopAdventure::MakeMemberRun(Content(), "inkguard", kSeed, 2, 0);
  run->EnterNode(run->AvailableNodeIds()[0]);
  BattleSnapshot won;
  won.phase = BattlePhase::kVictory;
  won.players.resize(3);
  won.players[0].hp = 11;
  won.players[1].hp = 22;
  won.players[2].hp = 33;
  // 快照里没有这名玩家：不收。
  EXPECT_FALSE(run->CompleteBattle(won, 3));
  EXPECT_EQ(run->phase(), RunPhase::kInBattle);
  EXPECT_TRUE(run->CompleteBattle(won, 2));
  EXPECT_EQ(run->state().hp(), 33);
}
