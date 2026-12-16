#include "adventure/adventure_run.h"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "core/card/card_definitions.h"

namespace deckbuilder {

constexpr std::size_t AdventureRun::kRewardChoices;
constexpr std::size_t AdventureRun::kShopCommonCards;
constexpr std::size_t AdventureRun::kShopRareCards;
constexpr std::size_t AdventureRun::kShopRelics;
constexpr int AdventureRun::kCommonCardPrice;
constexpr int AdventureRun::kRareCardPrice;
constexpr int AdventureRun::kRelicPrice;
constexpr int AdventureRun::kRemovalPrice;
constexpr int AdventureRun::kChapterHealPercent;
constexpr std::size_t AdventureRun::kShopItems;
constexpr int AdventureRun::kItemPrice;
constexpr char AdventureRun::kStartingItemId[];
constexpr int AdventureRun::kBattleItemPercent;

namespace {

// 把各章地图整理成一个指针列表，顺便检查参数。
std::vector<const AdventureMap*> ListChapters(
    const std::vector<std::unique_ptr<AdventureMap>>& owned,
    const AdventureMap* single_map) {
  std::vector<const AdventureMap*> chapters;
  if (single_map != nullptr) {
    chapters.push_back(single_map);
    return chapters;
  }
  for (const std::unique_ptr<AdventureMap>& map : owned) {
    if (map == nullptr) {
      throw std::invalid_argument("AdventureRun: null chapter");
    }
    chapters.push_back(map.get());
  }
  if (chapters.empty()) {
    throw std::invalid_argument("AdventureRun: needs at least one chapter");
  }
  return chapters;
}

std::string GoldText(int amount) { return std::to_string(amount) + " 墨锭"; }

}  // namespace

AdventureRun::AdventureRun(const GameContent& content, const AdventureMap& map,
                           const std::string& character_id, std::uint32_t seed)
    : AdventureRun(content, {}, &map, character_id, seed, 0) {}

AdventureRun::AdventureRun(const GameContent& content,
                           std::vector<std::unique_ptr<AdventureMap>> chapters,
                           const std::string& character_id, std::uint32_t seed,
                           int difficulty)
    : AdventureRun(content, std::move(chapters), nullptr, character_id, seed,
                   difficulty) {}

AdventureRun::AdventureRun(
    const GameContent& content,
    std::vector<std::unique_ptr<AdventureMap>> owned_chapters,
    const AdventureMap* single_map, const std::string& character_id,
    std::uint32_t seed, int difficulty)
    : content_(content),
      owned_chapters_(std::move(owned_chapters)),
      chapters_(ListChapters(owned_chapters_, single_map)),
      state_(content, character_id),
      reward_pool_(content.RewardPoolFor(character_id)),
      seed_(seed),
      rng_(seed),
      difficulty_(ClampDifficulty(difficulty)),
      rules_(RulesFor(difficulty_)) {
  for (const std::string& relic_id : map().starting_relic_ids()) {
    state_.AddRelic(relic_id);
  }
  state_.AddItem(kStartingItemId);
  for (int i = 0; i < rules_.starting_blot_pages; ++i) {
    state_.AddCard(kBlotPageId);
  }
}

// ---- 存档 ----

RunSave AdventureRun::Save() const {
  if (!CanSave()) {
    throw std::logic_error("AdventureRun: can only save on the map");
  }
  RunSave save;
  save.seed = seed_;
  save.character_id = state_.character_id();
  save.difficulty = difficulty_;
  save.chapter_index = chapter_index_;
  save.path = path_;
  save.hp = state_.hp();
  save.max_hp = state_.max_hp();
  save.gold = state_.gold();
  save.deck_ids = state_.deck_ids();
  save.relic_ids = state_.relic_ids();
  save.item_ids = state_.item_ids();
  save.rng_draws = rng_draws_;
  save.seen_event_ids = seen_event_ids_;
  save.battles_won = battles_won_;
  save.build_index = build_index_;
  return save;
}

std::unique_ptr<AdventureRun> AdventureRun::Restore(
    const GameContent& content,
    std::vector<std::unique_ptr<AdventureMap>> chapters, const RunSave& save) {
  try {
    std::unique_ptr<AdventureRun> run(
        new AdventureRun(content, std::move(chapters), nullptr,
                         save.character_id, save.seed, save.difficulty));
    if (!run->ApplySave(save)) {
      return nullptr;
    }
    return run;
  } catch (const std::exception&) {
    // 角色、牌、遗物、墨丸、奇遇里有不认识的 id，或者数值不合理。
    return nullptr;
  }
}

bool AdventureRun::ApplySave(const RunSave& save) {
  if (save.build_index >= build_paths().size() ||
      save.difficulty != difficulty_ ||
      save.chapter_index >= chapters_.size() || save.battles_won < 0) {
    return false;
  }
  // 走过的路必须真的是这张地图上的一条路：从起点出发，每一步都连得上，
  // 而且还没走到头（走到头就该换章或通关了，不会停在地图上）。
  const AdventureMap& chapter = *chapters_[save.chapter_index];
  const MapNode* last = nullptr;
  for (const std::string& node_id : save.path) {
    if (!chapter.Contains(node_id)) {
      return false;
    }
    if (last == nullptr) {
      if (node_id != chapter.start_id()) {
        return false;
      }
    } else if (std::find(last->next_ids().begin(), last->next_ids().end(),
                         node_id) == last->next_ids().end()) {
      return false;
    }
    last = &chapter.Get(node_id);
  }
  if (last != nullptr && last->next_ids().empty()) {
    return false;
  }
  for (const std::string& event_id : save.seen_event_ids) {
    FindEvent(event_id);  // 不存在时抛出，由 Restore 接住。
  }

  state_ = RunState(content_, save);  // 数值不对时抛出。
  chapter_index_ = save.chapter_index;
  path_ = save.path;
  current_ = last;
  seen_event_ids_ = save.seen_event_ids;
  battles_won_ = save.battles_won;
  build_index_ = save.build_index;
  rng_.seed(seed_);
  rng_.discard(save.rng_draws);
  rng_draws_ = save.rng_draws;
  phase_ = RunPhase::kChoosingNode;
  last_message_ = "接着上次的进度";
  return true;
}

bool AdventureRun::HasVisited(const std::string& node_id) const {
  return std::find(path_.begin(), path_.end(), node_id) != path_.end();
}

std::vector<std::string> AdventureRun::AvailableNodeIds() const {
  if (phase_ != RunPhase::kChoosingNode) {
    return {};
  }
  if (current_ == nullptr) {
    return {map().start_id()};
  }
  return current_->next_ids();
}

bool AdventureRun::CanEnter(const std::string& node_id) const {
  const std::vector<std::string> available = AvailableNodeIds();
  return std::find(available.begin(), available.end(), node_id) !=
         available.end();
}

bool AdventureRun::EnterNode(const std::string& node_id) {
  if (!CanEnter(node_id)) {
    return false;
  }
  current_ = &map().Get(node_id);
  path_.push_back(node_id);
  last_message_.clear();
  switch (current_->Interaction()) {
    case NodeInteraction::kBattle:
      phase_ = RunPhase::kInBattle;
      break;
    case NodeInteraction::kRest:
      phase_ = RunPhase::kResting;
      break;
    case NodeInteraction::kEvent:
      event_ = &PickEvent();
      phase_ = RunPhase::kInEvent;
      break;
    case NodeInteraction::kShop:
      shop_ = GenerateShop();
      phase_ = RunPhase::kInShop;
      break;
    case NodeInteraction::kInstant:
      FinishCurrentNode();  // 宝箱：进入就算完成。
      break;
  }
  return true;
}

// ---- 战斗 ----

std::unique_ptr<Battle> AdventureRun::CreateBattle() {
  if (phase_ != RunPhase::kInBattle) {
    throw std::logic_error("AdventureRun: no battle to create");
  }
  // 每场战斗从这一局的随机数里取一个种子：整局的种子相同，
  // 每场战斗的洗牌也相同。
  const std::uint32_t battle_seed = NextRandom();
  return content_.CreateBattle({state_.ToPlayerSetup()}, current_->EnemyIds(),
                               battle_seed, CurrentBattleTuning());
}

BattleTuning AdventureRun::CurrentBattleTuning() const {
  if (phase_ != RunPhase::kInBattle || !current_) {
    throw std::logic_error("battle tuning requested outside combat");
  }
  BattleTuning tuning;
  tuning.enemy_hp_percent = rules_.enemy_hp_percent;
  if (current_->type() == NodeType::kElite ||
      current_->type() == NodeType::kBoss) {
    // 精英与首领逐章加压，普通战不变。
    const int bonus = 10 + 6 * static_cast<int>(chapter_index_);
    tuning.enemy_hp_percent = tuning.enemy_hp_percent * (100 + bonus) / 100;
    tuning.enemy_strength = rules_.elite_strength;
    if (chapter_index_ == 2 && current_->type() == NodeType::kBoss) {
      ++tuning.enemy_strength;
    }
  }
  return tuning;
}

bool AdventureRun::CompleteBattle(const BattleSnapshot& final_snapshot,
                                  std::size_t player_index) {
  if (phase_ != RunPhase::kInBattle ||
      player_index >= final_snapshot.players.size()) {
    return false;
  }
  const PlayerSnapshot& me = final_snapshot.players[player_index];
  if (final_snapshot.phase == BattlePhase::kDefeat) {
    state_.set_hp(0);
    phase_ = RunPhase::kDefeat;
    last_message_ = "在「" + current_->name() + "」倒下了";
    return true;
  }
  if (final_snapshot.phase != BattlePhase::kVictory) {
    return false;  // 战斗还没打完。
  }

  // 生命跨战斗保留；护盾、中毒等战斗内的状态不保留。
  // 单人战斗胜利时玩家一定活着；联机冒险里队友打赢了、自己已经倒下的人
  // 留 1 点生命站起来。至少留 1 点也是为了守住「活着的一局生命大于 0」，
  // 否则下一场战斗会把 0 当成满血（见 PlayerSetup::hp）。
  state_.set_hp(std::max(1, me.hp));
  // 墨丸用掉就没有了：把战斗结束时还剩的那几颗写回来。
  std::vector<std::string> items_left;
  for (const ItemSnapshot& item : me.items) {
    if (content_.items().Contains(item.id)) {
      items_left.push_back(item.id);
    }
  }
  state_.set_item_ids(std::move(items_left));
  ++battles_won_;
  FinishCurrentNode();
  return true;
}

void AdventureRun::FinishCurrentNode() {
  last_message_ = current_->Complete(state_, content_);
  int gold = current_->GoldReward();
  if (current_->HasBattle()) {
    gold = gold * rules_.battle_gold_percent / 100;
  }
  if (gold > 0) {
    state_.AddGold(gold);
    AppendMessage("获得 " + GoldText(gold));
  }
  if (current_->next_ids().empty() && IsLastChapter()) {
    phase_ = RunPhase::kVictory;  // 打败最终首领，不再给奖励。
    return;
  }
  if (current_->HasBattle()) {
    MaybeDropItem();
  }
  const std::size_t wanted = current_->RelicChoiceCount();
  if (wanted > 0) {
    std::vector<std::string> offered = PickDistinct(UnownedRelicIds(), wanted);
    if (offered.size() >= 2) {
      relic_choices_ = std::move(offered);
      phase_ = RunPhase::kChoosingRelic;
      return;
    }
    // 只有一个就直接给。一个都没有（遗物池空了）时什么也不给；
    // AdventureMap 的检查保证正式地图不会走到这种情况。
    if (!offered.empty()) {
      GrantRelic(offered.front());
    }
  }
  ContinueAfterRelics();
}

void AdventureRun::ContinueAfterRelics() {
  if (current_->HasBattle()) {
    original_rewards_ = PickRewardCards(current_->RareCardPercent());
    RefreshRewards();
    phase_ = RunPhase::kChoosingReward;
  } else {
    ReturnToMap();
  }
}

void AdventureRun::ReturnToMap() {
  if (current_ != nullptr && current_->next_ids().empty() && !IsLastChapter()) {
    // 刚打完这一章的首领：换成下一章的地图，从它的起点重新开始选路。
    ++chapter_index_;
    current_ = nullptr;
    path_.clear();
    for (const std::string& relic_id : map().starting_relic_ids()) {
      state_.AddRelic(relic_id);
    }
    const int healed =
        state_.Heal(state_.max_hp() * rules_.chapter_heal_percent / 100);
    AppendMessage("进入「" + map().name() + "」" +
                  (healed > 0 ? "，回复 " + std::to_string(healed) + " 点生命"
                              : std::string()));
  }
  phase_ = RunPhase::kChoosingNode;
}

// ---- 墨丸 ----

std::uint32_t AdventureRun::NodeRoll(std::uint32_t salt) const {
  // 把几个数搅在一起的整数散列（乘一个大奇数再异或移位，重复几遍）。
  std::uint32_t x = seed_;
  x ^= 0x9E3779B9u * static_cast<std::uint32_t>(chapter_index_ + 1);
  x ^= 0x85EBCA6Bu * static_cast<std::uint32_t>(path_.size() + 1);
  x ^= 0xC2B2AE35u * (salt + 1);
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

void AdventureRun::MaybeDropItem() {
  const bool always = current_->type() == NodeType::kElite ||
                      current_->type() == NodeType::kBoss;
  if (!always && static_cast<int>(NodeRoll(0) % 100) >= kBattleItemPercent) {
    return;
  }
  const std::vector<std::string>& ids = content_.item_ids();
  if (ids.empty()) {
    return;
  }
  GrantItem(ids[NodeRoll(1) % ids.size()]);
}

void AdventureRun::GrantItem(const std::string& item_id) {
  const Card& item = content_.items().Get(item_id);
  if (state_.AddItem(item_id)) {
    AppendMessage("捡到墨丸【" + item.name() + "】：" + item.Description());
  } else {
    AppendMessage("墨丸已经带满，【" + item.name() + "】没有拿");
  }
}

// ---- 遗物和奖励牌 ----

void AdventureRun::GrantRelic(const std::string& relic_id) {
  if (!state_.AddRelic(relic_id)) {
    return;
  }
  const std::unique_ptr<Relic> relic = content_.CreateRelic(relic_id);
  AppendMessage("获得遗物【" + relic->name() + "】：" + relic->description());
}

void AdventureRun::AppendMessage(const std::string& line) {
  if (!last_message_.empty()) {
    last_message_ += "\n";
  }
  last_message_ += line;
}

std::vector<std::string> AdventureRun::UnownedRelicIds() const {
  std::vector<std::string> unowned;
  for (const std::string& relic_id : map().relic_pool_ids()) {
    if (!state_.HasRelic(relic_id) &&
        content_.CreateRelic(relic_id)->CanEquip(state_.character_id())) {
      unowned.push_back(relic_id);
    }
  }
  return unowned;
}

bool AdventureRun::ChooseRelic(std::size_t index) {
  if (phase_ != RunPhase::kChoosingRelic || index >= relic_choices_.size()) {
    return false;
  }
  const std::string relic_id = relic_choices_[index];
  relic_choices_.clear();
  last_message_.clear();
  GrantRelic(relic_id);
  ContinueAfterRelics();
  return Done(RunOpType::kChooseRelic, index);
}

void AdventureRun::RefreshRewards() {
  // 0、1 和 10 起的编号用于墨丸，流派另用 100 起的编号。
  const auto roll = NodeRoll(100 + static_cast<std::uint32_t>(build_index_));
  reward_choices_ = build_path().Offer(original_rewards_, content_.cards(), roll);
}

bool AdventureRun::SelectBuildPath(std::size_t index) {
  if (phase_ != RunPhase::kChoosingReward || index >= build_paths().size()) {
    return false;
  }
  if (index == build_index_) return true;
  build_index_ = index;
  RefreshRewards();
  return Done(RunOpType::kSelectBuildPath, index);
}

bool AdventureRun::ChooseReward(std::size_t index) {
  if (phase_ != RunPhase::kChoosingReward || index >= reward_choices_.size()) {
    return false;
  }
  const std::string card_id = reward_choices_[index];
  state_.AddCard(card_id);
  last_message_ = "【" + content_.cards().Get(card_id).name() + "】加入了牌组";
  original_rewards_.clear();
  reward_choices_.clear();
  ReturnToMap();
  return Done(RunOpType::kChooseReward, index);
}

bool AdventureRun::SkipReward() {
  if (phase_ != RunPhase::kChoosingReward) {
    return false;
  }
  last_message_ = "没有拿牌";
  original_rewards_.clear();
  reward_choices_.clear();
  ReturnToMap();
  return Done(RunOpType::kSkipReward);
}

std::vector<std::string> AdventureRun::RewardCardsOf(CardRarity rarity) const {
  std::vector<std::string> cards;
  for (const std::string& card_id : reward_pool_) {
    if (content_.cards().Get(card_id).rarity() == rarity) {
      cards.push_back(card_id);
    }
  }
  return cards;
}

std::vector<std::string> AdventureRun::PickRewardCards(int rare_percent) {
  std::vector<std::string> common = RewardCardsOf(CardRarity::kCommon);
  std::vector<std::string> rare = RewardCardsOf(CardRarity::kRare);
  std::vector<std::string> picked;
  for (std::size_t i = 0; i < kRewardChoices; ++i) {
    // 先决定这一张是不是稀有牌，再从对应的牌里挑一张没出现过的。
    // 想要的那一档已经挑完时，改从另一档挑。
    const bool want_rare = static_cast<int>(RandomBelow(100)) < rare_percent;
    std::vector<std::string>* pool = want_rare ? &rare : &common;
    if (pool->empty()) {
      pool = want_rare ? &common : &rare;
    }
    if (pool->empty()) {
      break;
    }
    const std::size_t pick = RandomBelow(pool->size());
    picked.push_back((*pool)[pick]);
    pool->erase(pool->begin() + static_cast<std::ptrdiff_t>(pick));
  }
  return picked;
}

// ---- 休整 ----

std::vector<std::size_t> AdventureRun::UpgradableCardIndices() const {
  std::vector<std::size_t> indices;
  for (std::size_t i = 0; i < state_.deck_ids().size(); ++i) {
    if (state_.CanUpgradeCardAt(content_, i)) {
      indices.push_back(i);
    }
  }
  return indices;
}

bool AdventureRun::RestHeal() {
  if (phase_ != RunPhase::kResting) {
    return false;
  }
  FinishCurrentNode();  // 休整节点的 Complete() 就是回复生命。
  return Done(RunOpType::kRestHeal);
}

bool AdventureRun::RestUpgrade(std::size_t deck_index) {
  if (phase_ != RunPhase::kResting ||
      !state_.CanUpgradeCardAt(content_, deck_index)) {
    return false;
  }
  const CardLibrary& cards = content_.cards();
  const std::string before = cards.Get(state_.deck_ids()[deck_index]).name();
  state_.UpgradeCardAt(content_, deck_index);
  const std::string after = cards.Get(state_.deck_ids()[deck_index]).name();
  last_message_ = "休整：【" + before + "】精修为【" + after + "】";
  ReturnToMap();
  return Done(RunOpType::kRestUpgrade, deck_index);
}

// ---- 奇遇 ----

const AdventureEvent& AdventureRun::PickEvent() {
  const std::string& fixed_id = current_->EventId();
  if (!fixed_id.empty()) {
    return FindEvent(fixed_id);
  }
  // 优先挑这一局还没遇到过的；全都遇到过了就允许重复。
  std::vector<const AdventureEvent*> candidates;
  for (const auto& event : AllEvents()) {
    if (std::find(seen_event_ids_.begin(), seen_event_ids_.end(),
                  event->id()) == seen_event_ids_.end()) {
      candidates.push_back(event.get());
    }
  }
  if (candidates.empty()) {
    for (const auto& event : AllEvents()) {
      candidates.push_back(event.get());
    }
  }
  const AdventureEvent& picked = *candidates[RandomBelow(candidates.size())];
  seen_event_ids_.push_back(picked.id());
  return picked;
}

bool AdventureRun::CanChooseEventOption(std::size_t index) const {
  return phase_ == RunPhase::kInEvent && event_ != nullptr &&
         index < event_->options().size() &&
         event_->options()[index].CanChoose(state_);
}

bool AdventureRun::ChooseEventOption(std::size_t index) {
  if (!CanChooseEventOption(index)) {
    return false;
  }
  const EventOption& option = event_->options()[index];
  last_message_ = event_->title() + " · " + option.label();
  // 各项结果通过 EventContext 的方法改状态，并各自在后面追加一行说明。
  option.Apply(*this);
  event_ = nullptr;
  ReturnToMap();
  return Done(RunOpType::kChooseEventOption, index);
}

void AdventureRun::GainGold(int amount) {
  if (amount <= 0) {
    return;
  }
  state_.AddGold(amount);
  AppendMessage("获得 " + GoldText(amount));
}

void AdventureRun::PayGold(int amount) {
  const int paid = std::max(0, std::min(amount, state_.gold()));
  state_.SpendGold(paid);
  AppendMessage("付出 " + GoldText(paid));
}

void AdventureRun::LoseHp(int amount) {
  const int lost = state_.LoseHp(amount);
  AppendMessage("失去 " + std::to_string(lost) + " 点生命");
}

void AdventureRun::Heal(int amount) {
  const int healed = state_.Heal(amount);
  AppendMessage(healed > 0 ? "回复 " + std::to_string(healed) + " 点生命"
                           : "生命已满，没有回复");
}

void AdventureRun::GainMaxHp(int amount) {
  if (amount <= 0) {
    return;
  }
  state_.IncreaseMaxHp(amount);
  AppendMessage("生命上限加 " + std::to_string(amount));
}

void AdventureRun::AddCard(const std::string& card_id) {
  const std::string name = content_.cards().Get(card_id).name();
  state_.AddCard(card_id);
  AppendMessage("【" + name + "】加入了牌组");
}

void AdventureRun::AddRandomCard(CardRarity rarity) {
  const std::vector<std::string> pool = RewardCardsOf(rarity);
  if (pool.empty()) {
    AppendMessage("没有找到合适的牌");
    return;
  }
  AddCard(pool[RandomBelow(pool.size())]);
}

void AdventureRun::GainRandomRelic() {
  const std::vector<std::string> pool = UnownedRelicIds();
  if (pool.empty()) {
    AppendMessage("里面是空的，遗物已经被拿完了");
    return;
  }
  GrantRelic(pool[RandomBelow(pool.size())]);
}

void AdventureRun::UpgradeRandomCard() {
  const std::vector<std::size_t> indices = UpgradableCardIndices();
  if (indices.empty()) {
    AppendMessage("牌组里没有可以精修的牌");
    return;
  }
  const std::size_t index = indices[RandomBelow(indices.size())];
  const CardLibrary& cards = content_.cards();
  const std::string before = cards.Get(state_.deck_ids()[index]).name();
  state_.UpgradeCardAt(content_, index);
  AppendMessage("【" + before + "】精修为【" +
                cards.Get(state_.deck_ids()[index]).name() + "】");
}

void AdventureRun::RemoveRandomStarterCard() {
  std::vector<std::size_t> indices;
  for (std::size_t i = 0; i < state_.deck_ids().size(); ++i) {
    if (content_.cards().Get(state_.deck_ids()[i]).rarity() ==
        CardRarity::kStarter) {
      indices.push_back(i);
    }
  }
  if (indices.empty() || state_.deck_ids().size() <= 1) {
    AppendMessage("牌组里没有可以拿掉的初始牌");
    return;
  }
  const std::size_t index = indices[RandomBelow(indices.size())];
  const std::string name = content_.cards().Get(state_.deck_ids()[index]).name();
  state_.RemoveCardAt(index);
  AppendMessage("【" + name + "】被拿出了牌组");
}

bool AdventureRun::Chance(int percent) {
  return static_cast<int>(RandomBelow(100)) < percent;
}

void AdventureRun::Note(const std::string& text) { AppendMessage(text); }

// ---- 墨坊 ----

ShopStock AdventureRun::GenerateShop() {
  ShopStock stock;
  const auto add_cards = [this, &stock](CardRarity rarity, std::size_t count,
                                        int price) {
    for (const std::string& card_id :
         PickDistinct(RewardCardsOf(rarity), count)) {
      ShopItem item;
      item.id = card_id;
      item.price = price;
      stock.cards.push_back(item);
    }
  };
  add_cards(CardRarity::kCommon, kShopCommonCards, kCommonCardPrice);
  add_cards(CardRarity::kRare, kShopRareCards, kRareCardPrice);
  for (const std::string& relic_id :
       PickDistinct(UnownedRelicIds(), kShopRelics)) {
    ShopItem item;
    item.id = relic_id;
    item.price = kRelicPrice;
    stock.relics.push_back(item);
  }
  // 墨丸：从全部墨丸里挑几种不一样的（用节点的独立随机数，见 NodeRoll）。
  std::vector<std::string> pills = content_.item_ids();
  for (std::size_t i = 0; i < kShopItems && !pills.empty(); ++i) {
    const std::size_t pick =
        NodeRoll(static_cast<std::uint32_t>(10 + i)) % pills.size();
    ShopItem item;
    item.id = pills[pick];
    item.price = kItemPrice;
    stock.items.push_back(item);
    pills.erase(pills.begin() + static_cast<std::ptrdiff_t>(pick));
  }
  stock.removal_price = kRemovalPrice;
  return stock;
}

bool AdventureRun::BuyItem(std::size_t index) {
  // 先把条件都检查完再扣墨锭：被拒绝时状态不能有任何变化。
  if (phase_ != RunPhase::kInShop || index >= shop_.items.size()) {
    return false;
  }
  ShopItem& item = shop_.items[index];
  if (item.sold || state_.ItemsFull() || state_.gold() < item.price) {
    return false;
  }
  state_.SpendGold(item.price);
  state_.AddItem(item.id);
  item.sold = true;
  last_message_ = "买下了墨丸【" + content_.items().Get(item.id).name() + "】";
  return Done(RunOpType::kBuyItem, index);
}

bool AdventureRun::BuyCard(std::size_t index) {
  if (phase_ != RunPhase::kInShop || index >= shop_.cards.size()) {
    return false;
  }
  ShopItem& item = shop_.cards[index];
  if (item.sold || !state_.SpendGold(item.price)) {
    return false;
  }
  item.sold = true;
  state_.AddCard(item.id);
  last_message_ = "买下了【" + content_.cards().Get(item.id).name() + "】";
  return Done(RunOpType::kBuyCard, index);
}

bool AdventureRun::BuyRelic(std::size_t index) {
  if (phase_ != RunPhase::kInShop || index >= shop_.relics.size()) {
    return false;
  }
  ShopItem& item = shop_.relics[index];
  if (item.sold || !state_.SpendGold(item.price)) {
    return false;
  }
  item.sold = true;
  last_message_.clear();
  GrantRelic(item.id);
  return Done(RunOpType::kBuyRelic, index);
}

bool AdventureRun::BuyRemoval(std::size_t deck_index) {
  // 先把所有条件检查完再扣墨锭：被拒绝时状态不能有任何变化。
  if (phase_ != RunPhase::kInShop || shop_.removal_used ||
      deck_index >= state_.deck_ids().size() || state_.deck_ids().size() <= 1 ||
      state_.gold() < shop_.removal_price) {
    return false;
  }
  const std::string name =
      content_.cards().Get(state_.deck_ids()[deck_index]).name();
  state_.SpendGold(shop_.removal_price);
  state_.RemoveCardAt(deck_index);
  shop_.removal_used = true;
  last_message_ = "【" + name + "】被拿出了牌组";
  return Done(RunOpType::kBuyRemoval, deck_index);
}

bool AdventureRun::LeaveShop() {
  if (phase_ != RunPhase::kInShop) {
    return false;
  }
  shop_ = ShopStock();
  last_message_ = "离开了墨坊";
  ReturnToMap();
  return Done(RunOpType::kLeaveShop);
}

// ---- 联机冒险用 ----

bool AdventureRun::Apply(const RunOp& op) {
  if (op.index < 0) {
    return false;
  }
  const std::size_t index = static_cast<std::size_t>(op.index);
  switch (op.type) {
    case RunOpType::kChooseRelic:
      return ChooseRelic(index);
    case RunOpType::kSelectBuildPath:
      return SelectBuildPath(index);
    case RunOpType::kChooseReward:
      return ChooseReward(index);
    case RunOpType::kSkipReward:
      return SkipReward();
    case RunOpType::kRestHeal:
      return RestHeal();
    case RunOpType::kRestUpgrade:
      return RestUpgrade(index);
    case RunOpType::kChooseEventOption:
      return ChooseEventOption(index);
    case RunOpType::kBuyCard:
      return BuyCard(index);
    case RunOpType::kBuyRelic:
      return BuyRelic(index);
    case RunOpType::kBuyItem:
      return BuyItem(index);
    case RunOpType::kBuyRemoval:
      return BuyRemoval(index);
    case RunOpType::kLeaveShop:
      return LeaveShop();
  }
  return false;
}

bool AdventureRun::Done(RunOpType type, std::size_t index) {
  if (op_listener_) {
    RunOp op;
    op.type = type;
    op.index = static_cast<int>(index);
    // 先拷一份再调用：回调里对方可能把 listener 换掉。
    const OpListener listener = op_listener_;
    listener(op);
  }
  return true;
}

// ---- 随机 ----

std::size_t AdventureRun::RandomBelow(std::size_t bound) {
  // 直接取模，不用 std::uniform_int_distribution：后者的结果随标准库实现
  // 不同，而这里要保证同一个种子在任何编译器下都给出同样的一局。
  return static_cast<std::size_t>(NextRandom() % bound);
}

std::uint32_t AdventureRun::NextRandom() {
  ++rng_draws_;
  return static_cast<std::uint32_t>(rng_());
}

std::vector<std::string> AdventureRun::PickDistinct(
    std::vector<std::string> pool, std::size_t count) {
  // 洗牌算法只做前几步：第 i 步从还没选过的里面随机挑一个换到第 i 位。
  count = std::min(count, pool.size());
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t pick = i + RandomBelow(pool.size() - i);
    std::swap(pool[i], pool[pick]);
  }
  pool.resize(count);
  return pool;
}

}  // namespace deckbuilder
