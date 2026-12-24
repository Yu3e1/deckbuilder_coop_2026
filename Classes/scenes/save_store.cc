#include "scenes/save_store.h"

#include <string>

#include "adventure/chapters.h"
#include "adventure/run_save.h"
#include "cocos2d.h"
#include "core/content/game_content.h"

namespace deckbuilder {
namespace save_store {
namespace {
std::string notice;

LocalSaveFile File(const char* name) {
  return LocalSaveFile(cocos2d::FileUtils::getInstance()->getWritablePath() + name);
}

LocalSaveFile Progress() { return File("moyuan_run.txt"); }
LocalSaveFile Records() { return File("moyuan_records.txt"); }

std::shared_ptr<AdventureRun> Restore(const std::string& text) {
  RunSave save;
  if (!DecodeRunSave(text, &save)) return nullptr;
  return AdventureRun::Restore(GameContent::Instance(),
                               GenerateCampaign(save.seed), save);
}
}  // namespace

bool HasRunFile() { return Progress().Exists(); }

std::shared_ptr<AdventureRun> LoadRun(bool* from_backup) {
  if (from_backup) *from_backup = false;
  auto run = Restore(Progress().Read());
  if (run) return run;
  run = Restore(Progress().ReadBackup());
  if (from_backup) *from_backup = run != nullptr;
  return run;
}

SaveResult SaveRun(const AdventureRun& run) {
  if (!run.CanSave()) return SaveResult::kFailed;
  const std::string text = EncodeRunSave(run.Save());
  // 开局和继续冒险都会进入地图，已经校验过的相同进度无需重复写。
  const auto file = Progress();
  if (file.Read() == text && file.ReadBackup() == text) {
    return SaveResult::kBackedUp;
  }
  return file.Write(text);
}

bool DeleteRun() {
  if (Progress().Erase()) return true;
  notice = "无法清除旧进度，请检查存档目录权限";
  return false;
}

std::string TakeNotice() {
  std::string message;
  message.swap(notice);
  return message;
}

RunRecords LoadRecords() {
  RunRecords records;
  if (!RunRecords::Decode(Records().Read(), &records)) {
    RunRecords::Decode(Records().ReadBackup(), &records);
  }
  return records;
}

SaveResult SaveRecords(const RunRecords& records) {
  const auto status = Records().Write(records.Encode());
  if (status == SaveResult::kFailed) {
    notice = "战绩未保存，请检查磁盘空间和写入权限";
  }
  return status;
}

}  // namespace save_store
}  // namespace deckbuilder
