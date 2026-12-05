#include "scenes/save_store.h"

#include <string>
#include <utility>

#include "adventure/chapters.h"
#include "adventure/run_save.h"
#include "cocos2d.h"
#include "core/content/game_content.h"

namespace deckbuilder {
namespace save_store {

namespace {

// 两个文件都放在引擎给的「可写目录」里（Windows 上是
// C:\Users\用户名\AppData\Local\程序名\）。
std::string PathOf(const char* file_name) {
  return cocos2d::FileUtils::getInstance()->getWritablePath() + file_name;
}

std::string RunPath() { return PathOf("moyuan_run.txt"); }
std::string RecordsPath() { return PathOf("moyuan_records.txt"); }

// 文件不存在时返回空字符串。
std::string ReadFile(const std::string& path) {
  cocos2d::FileUtils* files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist(path)) {
    return "";
  }
  return files->getStringFromFile(path);
}

}  // namespace

std::shared_ptr<AdventureRun> LoadRun() {
  RunSave save;
  if (!DecodeRunSave(ReadFile(RunPath()), &save)) {
    return nullptr;
  }
  std::unique_ptr<AdventureRun> run = AdventureRun::Restore(
      GameContent::Instance(), GenerateCampaign(save.seed), save);
  return std::shared_ptr<AdventureRun>(std::move(run));
}

bool HasRun() { return LoadRun() != nullptr; }

void SaveRun(const AdventureRun& run) {
  if (!run.CanSave()) {
    return;
  }
  cocos2d::FileUtils::getInstance()->writeStringToFile(
      EncodeRunSave(run.Save()), RunPath());
}

void DeleteRun() {
  cocos2d::FileUtils* files = cocos2d::FileUtils::getInstance();
  if (files->isFileExist(RunPath())) {
    files->removeFile(RunPath());
  }
}

RunRecords LoadRecords() {
  RunRecords records;
  RunRecords::Decode(ReadFile(RecordsPath()), &records);
  return records;
}

void SaveRecords(const RunRecords& records) {
  cocos2d::FileUtils::getInstance()->writeStringToFile(records.Encode(),
                                                       RecordsPath());
}

}  // namespace save_store
}  // namespace deckbuilder
