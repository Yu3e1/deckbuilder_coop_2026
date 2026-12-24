#ifndef CLASSES_ADVENTURE_LOCAL_SAVE_FILE_H_
#define CLASSES_ADVENTURE_LOCAL_SAVE_FILE_H_

#include <string>

namespace deckbuilder {

// 两个文件保存同一份进度。先在同一目录写完并读回，再替换目标。
class LocalSaveFile {
 public:
  enum class Result { kFailed, kSaved, kBackedUp };

  explicit LocalSaveFile(const std::string& path) : path_(path) {}
  std::string Read() const;
  std::string ReadBackup() const;
  bool Exists() const;
  Result Write(const std::string& text) const;
  bool Erase() const;

 private:
  std::string path_;
};

}  // namespace deckbuilder
#endif
