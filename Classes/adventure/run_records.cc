#include "adventure/run_records.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "adventure/difficulty.h"
#include "adventure/text_fields.h"

namespace deckbuilder {

namespace {

constexpr char kHeader[] = "moyuan-records 1";
constexpr int kMaxCount = 999999;

}  // namespace

int RunRecords::total_runs() const {
  int total = 0;
  for (const CharacterRecord& record : characters_) {
    total += record.runs;
  }
  return total;
}

int RunRecords::total_wins() const {
  int total = 0;
  for (const CharacterRecord& record : characters_) {
    total += record.wins;
  }
  return total;
}

CharacterRecord RunRecords::RecordFor(const std::string& character_id) const {
  for (const CharacterRecord& record : characters_) {
    if (record.character_id == character_id) {
      return record;
    }
  }
  CharacterRecord empty;
  empty.character_id = character_id;
  return empty;
}

bool RunRecords::Record(const RunOutcome& outcome) {
  CharacterRecord* record = nullptr;
  for (CharacterRecord& existing : characters_) {
    if (existing.character_id == outcome.character_id) {
      record = &existing;
    }
  }
  if (record == nullptr) {
    CharacterRecord fresh;
    fresh.character_id = outcome.character_id;
    characters_.push_back(fresh);
    record = &characters_.back();
  }
  const int difficulty = ClampDifficulty(outcome.difficulty);
  ++record->runs;
  record->most_battles_won =
      std::max(record->most_battles_won, outcome.battles_won);
  if (!outcome.won) {
    return false;
  }
  ++record->wins;
  record->best_difficulty = std::max(record->best_difficulty, difficulty);
  // 通关的是现在能选的最高一级，才解锁下一级。
  if (difficulty == unlocked_difficulty_ &&
      unlocked_difficulty_ < kMaxDifficulty) {
    ++unlocked_difficulty_;
    return true;
  }
  return false;
}

std::string RunRecords::Encode() const {
  std::string text = std::string(kHeader) + "\n";
  AppendField(text, "unlocked",
              static_cast<std::uint32_t>(unlocked_difficulty_));
  std::vector<std::string> ids;
  for (const CharacterRecord& record : characters_) {
    ids.push_back(record.character_id);
  }
  AppendField(text, "characters", ids);
  for (const CharacterRecord& record : characters_) {
    const std::string prefix = record.character_id + ".";
    AppendField(text, prefix + "runs", static_cast<std::uint32_t>(record.runs));
    AppendField(text, prefix + "wins", static_cast<std::uint32_t>(record.wins));
    // 最好难度存成「加 1」的数：0 表示还没通关过。
    AppendField(text, prefix + "best",
                static_cast<std::uint32_t>(record.best_difficulty + 1));
    AppendField(text, prefix + "battles",
                static_cast<std::uint32_t>(record.most_battles_won));
  }
  return text;
}

bool RunRecords::Decode(const std::string& text, RunRecords* records) {
  TextFields fields;
  if (!fields.Parse(text, kHeader)) {
    return false;
  }
  RunRecords loaded;
  std::vector<std::string> ids;
  if (!fields.GetInt("unlocked", kMaxDifficulty,
                     &loaded.unlocked_difficulty_) ||
      !fields.GetList("characters", &ids)) {
    return false;
  }
  for (const std::string& id : ids) {
    CharacterRecord record;
    record.character_id = id;
    int best_plus_one = 0;
    const std::string prefix = id + ".";
    if (!fields.GetInt(prefix + "runs", kMaxCount, &record.runs) ||
        !fields.GetInt(prefix + "wins", kMaxCount, &record.wins) ||
        !fields.GetInt(prefix + "best", kMaxDifficulty + 1, &best_plus_one) ||
        !fields.GetInt(prefix + "battles", kMaxCount,
                       &record.most_battles_won) ||
        record.wins > record.runs) {
      return false;
    }
    record.best_difficulty = best_plus_one - 1;
    for (const CharacterRecord& earlier : loaded.characters_) {
      if (earlier.character_id == id) {
        return false;  // 同一个角色写了两遍。
      }
    }
    loaded.characters_.push_back(record);
  }
  *records = std::move(loaded);
  return true;
}

}  // namespace deckbuilder
