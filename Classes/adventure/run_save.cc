#include "adventure/run_save.h"

#include <utility>

#include "adventure/text_fields.h"

namespace deckbuilder {

namespace {

constexpr char kHeader[] = "moyuan-run-save 1";
// 各个数字允许的最大值。只是为了挡住被改坏的存档，正常玩远远到不了。
constexpr std::uint32_t kMaxSeedValue = 4294967295u;
constexpr int kMaxSmallNumber = 99;
constexpr int kMaxHpValue = 9999;
constexpr int kMaxGoldValue = 999999;
constexpr std::uint32_t kMaxRngDraws = 1000000;

}  // namespace

std::string EncodeRunSave(const RunSave& save) {
  std::string text = std::string(kHeader) + "\n";
  AppendField(text, "seed", save.seed);
  AppendField(text, "character", save.character_id);
  AppendField(text, "difficulty", static_cast<std::uint32_t>(save.difficulty));
  AppendField(text, "chapter", static_cast<std::uint32_t>(save.chapter_index));
  AppendField(text, "path", save.path);
  AppendField(text, "hp", static_cast<std::uint32_t>(save.hp));
  AppendField(text, "max_hp", static_cast<std::uint32_t>(save.max_hp));
  AppendField(text, "gold", static_cast<std::uint32_t>(save.gold));
  AppendField(text, "deck", save.deck_ids);
  AppendField(text, "relics", save.relic_ids);
  AppendField(text, "items", save.item_ids);
  AppendField(text, "rng_draws", save.rng_draws);
  AppendField(text, "seen_events", save.seen_event_ids);
  AppendField(text, "battles_won",
              static_cast<std::uint32_t>(save.battles_won));
  if (save.build_index != 0) {
    AppendField(text, "build", static_cast<std::uint32_t>(save.build_index));
  }
  return text;
}

bool DecodeRunSave(const std::string& text, RunSave* save) {
  TextFields fields;
  if (!fields.Parse(text, kHeader)) {
    return false;
  }
  RunSave loaded;
  int chapter = 0;
  int build = 0;
  if (fields.Has("build") && !fields.GetInt("build", 2, &build)) return false;
  loaded.build_index = static_cast<std::size_t>(build);
  if (!fields.GetNumber("seed", kMaxSeedValue, &loaded.seed) ||
      !fields.GetString("character", &loaded.character_id) ||
      !fields.GetInt("difficulty", kMaxSmallNumber, &loaded.difficulty) ||
      !fields.GetInt("chapter", kMaxSmallNumber, &chapter) ||
      !fields.GetList("path", &loaded.path) ||
      !fields.GetInt("hp", kMaxHpValue, &loaded.hp) ||
      !fields.GetInt("max_hp", kMaxHpValue, &loaded.max_hp) ||
      !fields.GetInt("gold", kMaxGoldValue, &loaded.gold) ||
      !fields.GetList("deck", &loaded.deck_ids) ||
      !fields.GetList("relics", &loaded.relic_ids) ||
      !fields.GetList("items", &loaded.item_ids) ||
      !fields.GetNumber("rng_draws", kMaxRngDraws, &loaded.rng_draws) ||
      !fields.GetList("seen_events", &loaded.seen_event_ids) ||
      !fields.GetInt("battles_won", kMaxGoldValue, &loaded.battles_won)) {
    return false;
  }
  loaded.chapter_index = static_cast<std::size_t>(chapter);
  *save = std::move(loaded);
  return true;
}

}  // namespace deckbuilder
