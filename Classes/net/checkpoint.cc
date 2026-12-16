#include "net/checkpoint.h"

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include "net/byte_buffer.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace deckbuilder {
namespace {
constexpr int kFormat = 1;
std::vector<RunSave> Load(const std::string& path) {
  errno = 0;
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file && errno == ENOENT) return {};
  const auto length = file.tellg();
  if (!file || length < 8 || length > 300000)
    throw std::runtime_error("队伍存档无法读取");
  std::string bytes(static_cast<std::size_t>(length), '\0');
  file.seekg(0);
  if (!file.read(&bytes[0], bytes.size())) throw DecodeError("存档读取不完整");
  ByteReader in(bytes);
  if (in.ReadI32() != kFormat) throw DecodeError("存档版本不匹配");
  std::vector<RunSave> saves(in.ReadCount(kMaxPlayers));
  if (saves.size() < 2) throw DecodeError("存档人数错误");
  for (auto& save : saves) {
    if (!DecodeRunSave(in.ReadString(), &save)) throw DecodeError("个人进度损坏");
  }
  if (!in.AtEnd()) throw DecodeError("存档尾部异常");
  return saves;
}

bool Store(const std::string& path, const std::vector<RunSave>& saves) {
  if (saves.empty()) return std::remove(path.c_str()) == 0 || errno == ENOENT;
  if (saves.size() < 2 || saves.size() > kMaxPlayers) return false;
  ByteWriter out;
  out.WriteI32(kFormat);
  out.WriteCount(saves.size());
  for (const auto& save : saves) {
    auto text = EncodeRunSave(save);
    if (text.size() > 65536) return false;
    out.WriteString(text);
  }
  const std::string temp = path + ".tmp";
  std::ofstream file(temp, std::ios::binary | std::ios::trunc);
  file.write(out.bytes().data(), out.bytes().size());
  file.close();
  if (!file) return false;
#ifdef _WIN32
  return MoveFileExA(temp.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return std::rename(temp.c_str(), path.c_str()) == 0;
#endif
}
}  // namespace

Room::Options CheckpointFile(const std::string& path) {
  Room::Options options;
  options.load = [path]() { return Load(path); };
  options.save = [path](const std::vector<RunSave>& saves) {
    return Store(path, saves);
  };
  return options;
}
}  // namespace deckbuilder
