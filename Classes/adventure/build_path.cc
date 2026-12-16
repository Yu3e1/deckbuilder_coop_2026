#include "adventure/build_path.h"

#include <algorithm>
#include <utility>

#include "core/card/card.h"
#include "core/character/characters.h"

namespace deckbuilder {

BuildPath::BuildPath(std::string name, std::string hint,
                     std::vector<std::string> ids)
    : name_(std::move(name)), hint_(std::move(hint)), ids_(std::move(ids)) {}

bool BuildPath::Matches(const std::string& id) const {
  // 精修版与原牌归入同一流派。
  const auto base = id.substr(0, id.find('+'));
  return std::find(ids_.begin(), ids_.end(), base) != ids_.end();
}

std::size_t BuildPath::Count(const std::vector<std::string>& deck) const {
  std::size_t count = 0;
  for (const auto& id : deck) {
    if (Matches(id)) ++count;
  }
  return count;
}

std::vector<std::string> BuildPath::Offer(
    const std::vector<std::string>& original, const CardLibrary& cards,
    std::uint32_t roll) const {
  if (ids_.empty() || original.empty() || Count(original) != 0) return original;
  const auto rarity = cards.Get(original.back()).rarity();
  std::vector<std::string> options;
  for (const auto& id : ids_) {
    if (cards.Get(id).rarity() == rarity) options.push_back(id);
  }
  if (options.empty()) return original;
  auto result = original;
  result.back() = options[roll % options.size()];
  return result;
}

const std::vector<BuildPath>& BuildPathsFor(const std::string& character_id) {
  static const BuildPath free("自由选牌", "保留原来的三张牌。可切换流派预览，再决定拿哪张。", {});
  // 位置写入存档。每条路线前五张是普通牌，后三张是稀有牌。
  if (character_id == Inkguard::kId) {
    static const std::vector<BuildPath> paths = {
        free,
        {"凝墨反击", "先叠盾，再用回震把护盾变成伤害。",
         {"guard_armor", "guard_rebound", "shield_ally",
          "bronze_wall", "clean_hands",
          "guard_mountain", "ink_hold", "amass"}},
        {"破阵强攻", "用顿笔施加纸裂，再接疾书或崩崖。",
         {"guard_iron", "press_strike", "pause_stroke",
          "guard_ridge", "swift_script",
          "guard_cliff", "through_paper", "hidden_edge"}}};
    return paths;
  }
  if (character_id == Blightscribe::kId) {
    static const std::vector<BuildPath> paths = {
        free,
        {"百毒蔓延", "先给单体叠毒，再用毒雾扩散到全场。",
         {"blight_mist", "blight_dew", "seep",
          "suffuse", "veil",
          "blight_hundred", "catalyze", "backflow"}},
        {"蚀骨追击", "先施毒，再用多段攻击和毒伤收尾。",
         {"blight_heart", "blight_fang", "venom_edge",
          "bone_rot", "swift_script",
          "blight_abyss", "deep_rot", "flare_up"}}};
    return paths;
  }
  if (character_id == SealCarver::kId) {
    static const std::vector<BuildPath> paths = {
        free,
        {"连印成字", "用补笔牌接上字帖，连续成字积累护盾。",
         {"seal_stamp", "trace_copy", "unroll",
          "return_stroke", "blank_space",
          "seal_copy", "seal_weight", "burn_boats"}},
        {"护印回击", "用印边和对印蓄盾，再用朱文反击。",
         {"seal_border", "seal_cut", "seal_mirror",
          "ink_screen", "press_strike",
          "ink_hold", "gather_force", "refill_ink"}}};
    return paths;
  }
  if (character_id == LanternKeeper::kId) {
    static const std::vector<BuildPath> paths = {
        free,
        {"长明连打", "用添油和递墨补牌，把余烬和万家灯火留到最后。",
         {"lamp_ember", "pass_ink", "blank_space",
          "linked_stroke", "return_stroke",
          "lamp_city", "lamp_oil", "burn_boats"}},
        {"蓄灯回能", "本回合用挑芯蓄能，下回合多打几张牌。",
         {"lamp_kindle", "lamp_wick", "lamp_veil",
          "press_strike", "pause_stroke",
          "gather_force", "through_paper", "hidden_edge"}}};
    return paths;
  }
  static const std::vector<BuildPath> fallback = {free};
  return fallback;
}

}  // namespace deckbuilder
