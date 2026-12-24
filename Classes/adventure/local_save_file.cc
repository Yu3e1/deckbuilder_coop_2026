#include "adventure/local_save_file.h"

#include <cerrno>
#include <cstdio>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace deckbuilder {
namespace {
constexpr std::size_t kMaxBytes = 256 * 1024;

#ifdef _WIN32
// 引擎给出 UTF-8 路径。Windows 下用宽字符文件接口，支持中文解压目录。
std::wstring Wide(const std::string& path) {
  const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                         path.c_str(), -1, nullptr, 0);
  if (length <= 1) return {};
  std::wstring result(length, L'\0');
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1,
                      &result[0], length);
  result.pop_back();
  return result;
}

FILE* Open(const std::string& path, bool writing) {
  const std::wstring wide = Wide(path);
  if (wide.empty()) return nullptr;
#ifdef _MSC_VER
  FILE* file = nullptr;
  if (_wfopen_s(&file, wide.c_str(), writing ? L"wb" : L"rb") != 0) {
    return nullptr;
  }
  return file;
#else
  return _wfopen(wide.c_str(), writing ? L"wb" : L"rb");
#endif
}
bool Remove(const std::string& path) {
  return _wremove(Wide(path).c_str()) == 0 || errno == ENOENT;
}
bool Replace(const std::string& from, const std::string& to) {
  return MoveFileExW(Wide(from).c_str(), Wide(to).c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
#else
FILE* Open(const std::string& path, bool writing) {
  return std::fopen(path.c_str(), writing ? "wb" : "rb");
}
bool Remove(const std::string& path) {
  return unlink(path.c_str()) == 0 || errno == ENOENT;
}
bool Replace(const std::string& from, const std::string& to) {
  return std::rename(from.c_str(), to.c_str()) == 0;
}
#endif

bool Present(const std::string& path) {
  FILE* file = Open(path, false);
  if (!file) return errno != ENOENT;
  std::fclose(file);
  return true;
}

std::string ReadText(const std::string& path) {
  FILE* file = Open(path, false);
  if (!file) return {};
  std::string text;
  char buffer[4096];
  while (const std::size_t count = std::fread(buffer, 1, sizeof(buffer), file)) {
    if (text.size() + count > kMaxBytes) {
      text.clear();
      break;
    }
    text.append(buffer, count);
  }
  if (std::ferror(file)) text.clear();
  std::fclose(file);
  return text;
}

bool SaveCopy(const std::string& path, const std::string& text) {
  // 同机开两个窗口时，不能共用尚未写完的临时文件。
#ifdef _WIN32
  const auto pid = GetCurrentProcessId();
#else
  const auto pid = getpid();
#endif
  const std::string temp = path + "." + std::to_string(pid) + ".tmp";
  FILE* file = Open(temp, true);
  if (!file) return false;
  const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  const bool closed = std::fclose(file) == 0;
  if (written && closed && ReadText(temp) == text && Replace(temp, path)) {
    return true;
  }
  Remove(temp);
  return false;
}
}  // namespace

std::string LocalSaveFile::Read() const { return ReadText(path_); }

std::string LocalSaveFile::ReadBackup() const { return ReadText(path_ + ".bak"); }

bool LocalSaveFile::Exists() const {
  return Present(path_) || Present(path_ + ".bak");
}

LocalSaveFile::Result LocalSaveFile::Write(const std::string& text) const {
  if (text.empty() || text.size() > kMaxBytes || !SaveCopy(path_, text)) {
    return Result::kFailed;
  }
  const std::string backup = path_ + ".bak";
  if (SaveCopy(backup, text)) return Result::kBackedUp;
  // 避免以后误读上一局遗留的备份。
  Remove(backup);
  return Result::kSaved;
}

bool LocalSaveFile::Erase() const {
  // 正常结束的冒险不应该再从备份恢复。
  return Remove(path_ + ".bak") && Remove(path_);
}
}  // namespace deckbuilder
