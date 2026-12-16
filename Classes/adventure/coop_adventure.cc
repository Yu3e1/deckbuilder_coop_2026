#include "adventure/coop_adventure.h"

#include <map>
#include <stdexcept>
#include <utility>

#include "adventure/chapters.h"
#include "adventure/map_node.h"

namespace deckbuilder {

const char kAdventureEncounterId[] = "adventure";
const char kAdventureEncounterName[] = "冒险：三章卷轴";

namespace {

// 每个人那一局的随机数种子：全队的种子和位置号搅在一起。0 号位用的就是
// 全队的种子本身。
std::uint32_t MemberSeed(std::uint32_t seed, std::size_t member_index) {
  return seed ^ (static_cast<std::uint32_t>(member_index) * 0x9E3779B9u);
}

}  // namespace

CoopAdventure::CoopAdventure(const GameContent& content,
                             const std::vector<std::string>& character_ids,
                             std::uint32_t seed, int difficulty)
    : content_(content),
      seed_(seed),
      difficulty_(ClampDifficulty(difficulty)),
      battle_rng_(seed ^ 0x5F3759DFu) {
  if (character_ids.empty() ||
      character_ids.size() > static_cast<std::size_t>(kMaxPlayers)) {
    throw std::invalid_argument("CoopAdventure: needs 1 to 4 players");
  }
  for (std::size_t i = 0; i < character_ids.size(); ++i) {
    Member member;
    member.run =
        MakeMemberRun(content, character_ids[i], seed, i, difficulty_);
    members_.push_back(std::move(member));
  }
}

std::shared_ptr<AdventureRun> CoopAdventure::MakeMemberRun(
    const GameContent& content, const std::string& character_id,
    std::uint32_t seed, std::size_t member_index, int difficulty) {
  // 地图用全队的种子生成，所以每个人拿到的是同一张；随机数用各自的种子。
  return std::make_shared<AdventureRun>(content, GenerateCampaign(seed),
                                        character_id,
                                        MemberSeed(seed, member_index),
                                        difficulty);
}

bool CoopAdventure::present(std::size_t member) const {
  return member < members_.size() && members_[member].present;
}

std::size_t CoopAdventure::present_count() const {
  std::size_t count = 0;
  for (const Member& member : members_) {
    if (member.present) {
      ++count;
    }
  }
  return count;
}

const CoopAdventure::Member* CoopAdventure::FirstPresent() const {
  for (const Member& member : members_) {
    if (member.present) {
      return &member;
    }
  }
  return nullptr;
}

// ---- 选路 ----

bool CoopAdventure::EveryoneOnMap() const {
  for (const Member& member : members_) {
    if (member.present && member.run->phase() != RunPhase::kChoosingNode) {
      return false;
    }
  }
  return present_count() > 0;
}

bool CoopAdventure::Vote(std::size_t member, const std::string& node_id) {
  if (!present(member) || battle_running_ ||
      !members_[member].run->CanEnter(node_id)) {
    return false;
  }
  members_[member].vote = node_id;
  return true;
}

std::size_t CoopAdventure::leader() const {
  const std::size_t count = present_count();
  if (count == 0) {
    return 0;
  }
  // 在场的人里按顺序数第几个。
  std::size_t wanted = static_cast<std::size_t>(nodes_entered_) % count;
  for (std::size_t i = 0; i < members_.size(); ++i) {
    if (!members_[i].present) {
      continue;
    }
    if (wanted == 0) {
      return i;
    }
    --wanted;
  }
  return 0;
}

std::string CoopAdventure::ResolveVotes() {
  if (battle_running_ || !EveryoneOnMap()) {
    return "";
  }
  // 数票。用有序的 map，平票又轮不到带路人定的时候结果也是确定的。
  std::map<std::string, int> tally;
  for (const Member& member : members_) {
    if (!member.present) {
      continue;
    }
    // 票是进这一步之前投的也算数，但节点得现在还走得到（换了一章以后，
    // 上一章投的票就不算了）。
    if (member.vote.empty() || !member.run->CanEnter(member.vote)) {
      return "";
    }
    ++tally[member.vote];
  }
  int best = 0;
  for (const auto& entry : tally) {
    if (entry.second > best) {
      best = entry.second;
    }
  }
  std::string chosen;
  const std::string& leader_vote = members_[leader()].vote;
  if (tally[leader_vote] == best) {
    chosen = leader_vote;  // 带路人投的就在票最多的里面：听他的
  } else {
    for (const auto& entry : tally) {
      if (entry.second == best) {
        chosen = entry.first;
        break;
      }
    }
  }
  for (Member& member : members_) {
    member.vote.clear();
    if (member.present) {
      member.run->EnterNode(chosen);
    }
  }
  ++nodes_entered_;
  return chosen;
}

// ---- 各人自己的操作 ----

bool CoopAdventure::ApplyOp(std::size_t member, const RunOp& op) {
  if (!present(member)) {
    return false;
  }
  return members_[member].run->Apply(op);
}

// ---- 战斗 ----

bool CoopAdventure::BattlePending() const {
  if (battle_running_ || present_count() == 0) {
    return false;
  }
  for (const Member& member : members_) {
    if (member.present && member.run->phase() != RunPhase::kInBattle) {
      return false;
    }
  }
  return true;
}

std::unique_ptr<Battle> CoopAdventure::CreateBattle(
    const std::vector<std::string>& seat_names) {
  if (!BattlePending()) {
    throw std::logic_error("CoopAdventure: no battle to create");
  }
  for (const Member& member : members_) {
    if (!member.present) {
      throw std::logic_error("CoopAdventure: compact before a battle");
    }
  }
  std::vector<PlayerSetup> players;
  for (std::size_t i = 0; i < members_.size(); ++i) {
    PlayerSetup setup = members_[i].run->state().ToPlayerSetup();
    // 还有别人选了同一个角色：名字后面带上位置的称呼。
    bool same_character = false;
    for (std::size_t j = 0; j < members_.size(); ++j) {
      same_character = same_character ||
                       (j != i && members_[j].run->state().character_id() ==
                                      setup.character_id);
    }
    if (same_character && i < seat_names.size()) {
      setup.display_name = members_[i].run->state().character_name() + "（" +
                           seat_names[i] + "）";
    }
    players.push_back(std::move(setup));
  }
  // 节点、难度对每个人都一样，看第一个人的就行。
  const AdventureRun& first = *members_.front().run;
  const MapNode* node = first.current_node();
  const BattleTuning tuning = first.CurrentBattleTuning();
  const std::uint32_t battle_seed = battle_rng_();
  battle_running_ = true;
  // 敌人按人数加码是 GameContent::CreateBattle 里做的，和练习战一样。
  return content_.CreateBattle(players, node->EnemyIds(), battle_seed, tuning);
}

bool CoopAdventure::CompleteBattle(const BattleSnapshot& final_snapshot) {
  if (!battle_running_ || (final_snapshot.phase != BattlePhase::kVictory &&
                           final_snapshot.phase != BattlePhase::kDefeat)) {
    return false;
  }
  for (std::size_t i = 0; i < members_.size(); ++i) {
    if (members_[i].present) {
      members_[i].run->CompleteBattle(final_snapshot, i);
    }
  }
  battle_running_ = false;
  return true;
}

// ---- 有人离开 ----

void CoopAdventure::Leave(std::size_t member) {
  if (member < members_.size()) {
    members_[member].present = false;
    members_[member].vote.clear();
  }
}

void CoopAdventure::Compact() {
  if (battle_running_) {
    throw std::logic_error("CoopAdventure: cannot compact during a battle");
  }
  std::vector<Member> kept;
  for (Member& member : members_) {
    if (member.present) {
      kept.push_back(std::move(member));
    }
  }
  members_.swap(kept);
}

// ---- 结局 ----

bool CoopAdventure::IsOver() const {
  const Member* first = FirstPresent();
  return first == nullptr || first->run->IsOver();
}

bool CoopAdventure::won() const {
  const Member* first = FirstPresent();
  return first != nullptr && first->run->phase() == RunPhase::kVictory;
}

PartyState CoopAdventure::View() const {
  PartyState party;
  party.leader = static_cast<int>(leader());
  for (const Member& member : members_) {
    PartyMember view;
    view.present = member.present;
    const RunState& state = member.run->state();
    view.character_id = state.character_id();
    view.name = state.character_name();
    view.hp = state.hp();
    view.max_hp = state.max_hp();
    view.gold = state.gold();
    view.phase = member.run->phase();
    view.vote = member.vote;
    party.members.push_back(std::move(view));
  }
  return party;
}

std::unique_ptr<CoopAdventure> CoopAdventure::Restore(
    const GameContent& content, const std::vector<RunSave>& saves) {
  if (saves.size() < 2 || saves.size() > kMaxPlayers) return nullptr;
  const RunSave& first = saves.front();
  std::vector<std::string> ids;
  for (std::size_t i = 0; i < saves.size(); ++i) {
    const auto& save = saves[i];
    if (save.seed != MemberSeed(first.seed, i) ||
        save.difficulty != first.difficulty ||
        save.chapter_index != first.chapter_index || save.path != first.path ||
        save.battles_won != first.battles_won || save.battles_won < 0 ||
        save.battles_won > static_cast<int>(ChapterDefinitions().size()) * chapters::kFloors ||
        save.rng_draws > 1000000) return nullptr;
    ids.push_back(save.character_id);
  }
  std::unique_ptr<CoopAdventure> party(
      new CoopAdventure(content, ids, first.seed, first.difficulty));
  for (std::size_t i = 0; i < saves.size(); ++i) {
    auto run = AdventureRun::Restore(content, GenerateCampaign(first.seed), saves[i]);
    if (!run) return nullptr;
    party->members_[i].run = std::move(run);
  }
  party->nodes_entered_ = static_cast<int>(
      first.chapter_index * chapters::kFloors + first.path.size());
  party->battle_rng_.discard(first.battles_won);
  return party;
}

}  // namespace deckbuilder
