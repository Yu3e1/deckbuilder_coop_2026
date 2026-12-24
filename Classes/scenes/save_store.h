// 存档和战绩在硬盘上的读写。规则都在 adventure/ 里（run_save、
// run_records），这里只管把文字放进文件、从文件里拿出来。
#ifndef CLASSES_SCENES_SAVE_STORE_H_
#define CLASSES_SCENES_SAVE_STORE_H_

#include <memory>
#include <string>

#include "adventure/adventure_run.h"
#include "adventure/run_records.h"
#include "adventure/local_save_file.h"

namespace deckbuilder {
namespace save_store {

using SaveResult = LocalSaveFile::Result;

// 即使旧文件无法读取，也先征求玩家的覆盖确认。
bool HasRunFile();
std::shared_ptr<AdventureRun> LoadRun(bool* from_backup = nullptr);
SaveResult SaveRun(const AdventureRun& run);
bool DeleteRun();
// 结算或退出时无法写入战绩、清除进度，回到主菜单后提示一次。
std::string TakeNotice();

RunRecords LoadRecords();
SaveResult SaveRecords(const RunRecords& records);

}  // namespace save_store
}  // namespace deckbuilder

#endif  // CLASSES_SCENES_SAVE_STORE_H_
