// 存档和战绩在硬盘上的读写。规则都在 adventure/ 里（run_save、
// run_records），这里只管把文字放进文件、从文件里拿出来。
#ifndef CLASSES_SCENES_SAVE_STORE_H_
#define CLASSES_SCENES_SAVE_STORE_H_

#include <memory>

#include "adventure/adventure_run.h"
#include "adventure/run_records.h"

namespace deckbuilder {
namespace save_store {

// 有没有一局存着的冒险（文件在，而且读得出来）。
bool HasRun();
// 读出存着的那一局。没有，或者文件坏了、对不上现在的游戏内容时返回空
// 指针。
std::shared_ptr<AdventureRun> LoadRun();
// 把这一局存下来，盖掉原来存的。run 现在不能存档（不在地图上）时什么
// 都不做。
void SaveRun(const AdventureRun& run);
// 删掉存着的那一局（打完了，或者放弃了）。
void DeleteRun();

// 读战绩。没有文件或者文件坏了时返回一份空的。
RunRecords LoadRecords();
void SaveRecords(const RunRecords& records);

}  // namespace save_store
}  // namespace deckbuilder

#endif  // CLASSES_SCENES_SAVE_STORE_H_
