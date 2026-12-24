#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>

#include "adventure/local_save_file.h"
#include "adventure/adventure_run.h"
#include "adventure/chapters.h"
#include "adventure/run_save.h"
#include "core/content/game_content.h"
#include "test_framework.h"

namespace {
using namespace deckbuilder;
using Status = LocalSaveFile::Result;

// 每个用例使用自己的测试文件，不访问游戏存档。
class Scratch {
 public:
  Scratch() : path("test-save-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count())), file(path) {}
  ~Scratch() { file.Erase(); }
  std::string path;
  LocalSaveFile file;
};

TEST(SaveFile_EmptySlotAndCleanExit) {
  Scratch slot;
  EXPECT_FALSE(slot.file.Exists());
  EXPECT_TRUE(slot.file.Erase());
  EXPECT_TRUE(slot.file.Write("first") == Status::kBackedUp);
  EXPECT_TRUE(slot.file.Exists());
  EXPECT_TRUE(slot.file.Erase());
  EXPECT_FALSE(slot.file.Exists());
  EXPECT_TRUE(slot.file.Read().empty());
  EXPECT_TRUE(slot.file.ReadBackup().empty());
}

TEST(SaveFile_BackupTracksNewestMap) {
  Scratch slot;
  EXPECT_TRUE(slot.file.Write("first") == Status::kBackedUp);
  EXPECT_TRUE(slot.file.Write("second") == Status::kBackedUp);
  EXPECT_EQ(slot.file.Read(), std::string("second"));
  EXPECT_EQ(slot.file.ReadBackup(), slot.file.Read());
}

TEST(SaveFile_BadWriteKeepsPreviousCopies) {
  Scratch slot;
  EXPECT_TRUE(slot.file.Write("previous") == Status::kBackedUp);
  EXPECT_TRUE(slot.file.Write("") == Status::kFailed);
  EXPECT_TRUE(slot.file.Write(std::string(300000, 'x')) == Status::kFailed);
  EXPECT_EQ(slot.file.Read(), std::string("previous"));
  EXPECT_EQ(slot.file.ReadBackup(), slot.file.Read());
}

TEST(SaveFile_BlockedDirectoryReportsFailure) {
  Scratch slot;
  EXPECT_TRUE(slot.file.Write("file") == Status::kBackedUp);
  LocalSaveFile invalid(slot.path + "/child");
  EXPECT_TRUE(invalid.Write("progress") == Status::kFailed);
  EXPECT_EQ(slot.file.Read(), std::string("file"));
}

TEST(SaveFile_BrokenPrimaryStillHasRestorableAdventure) {
  Scratch slot;
  const auto& game = GameContent::Instance();
  AdventureRun run(game, GenerateCampaign(2078), "inkguard", 2078, 0);
  const auto text = EncodeRunSave(run.Save());
  EXPECT_TRUE(slot.file.Write(text) == Status::kBackedUp);
  std::ofstream(slot.path, std::ios::binary | std::ios::trunc) << "truncated";
  RunSave save;
  EXPECT_FALSE(DecodeRunSave(slot.file.Read(), &save));
  EXPECT_TRUE(DecodeRunSave(slot.file.ReadBackup(), &save));
  auto restored = AdventureRun::Restore(game, GenerateCampaign(save.seed), save);
  EXPECT_TRUE(restored != nullptr);
  EXPECT_EQ(EncodeRunSave(restored->Save()), text);
}

TEST(SaveFile_MissingPrimaryDoesNotHideBackup) {
  Scratch slot;
  EXPECT_TRUE(slot.file.Write("map") == Status::kBackedUp);
  EXPECT_EQ(std::remove(slot.path.c_str()), 0);
  EXPECT_TRUE(slot.file.Exists());
  EXPECT_TRUE(slot.file.Read().empty());
  EXPECT_EQ(slot.file.ReadBackup(), std::string("map"));
  EXPECT_TRUE(slot.file.Write(slot.file.ReadBackup()) == Status::kBackedUp);
  EXPECT_EQ(slot.file.Read(), std::string("map"));
}

TEST(SaveFile_ChinesePathAndText) {
  Scratch slot;
  LocalSaveFile chinese(slot.path + "-墨渊");
  EXPECT_TRUE(chinese.Write("砚卫\n地图") == Status::kBackedUp);
  EXPECT_EQ(chinese.Read(), std::string("砚卫\n地图"));
  EXPECT_TRUE(chinese.Erase());
}

TEST(SaveFile_OldSingleFileCanUpgrade) {
  Scratch slot;
  std::ofstream(slot.path, std::ios::binary) << "old";
  EXPECT_TRUE(slot.file.Exists());
  EXPECT_EQ(slot.file.Read(), std::string("old"));
  EXPECT_TRUE(slot.file.ReadBackup().empty());
  EXPECT_TRUE(slot.file.Write("new") == Status::kBackedUp);
  EXPECT_EQ(slot.file.ReadBackup(), std::string("new"));
}
}  // namespace
