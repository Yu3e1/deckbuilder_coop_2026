// 二进制读写工具：把整数、字符串按固定格式写成字节，再原样读回来。
#ifndef CLASSES_NET_BYTE_BUFFER_H_
#define CLASSES_NET_BYTE_BUFFER_H_

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace deckbuilder {

// 收到的数据不符合格式（被截断、数值越界等）时抛出。
// 网络层在最外面统一捕获并断开连接，坏数据不会让游戏崩溃。
class DecodeError : public std::runtime_error {
 public:
  explicit DecodeError(const std::string& what) : std::runtime_error(what) {}
};

// 格式约定：
//   U8     1 字节
//   I32    4 字节，高位在前（与机器的字节序无关）
//   Bool   1 字节，0 或 1
//   String I32 长度 + 原始字节（UTF-8）
class ByteWriter {
 public:
  void WriteU8(std::uint8_t value);
  void WriteI32(std::int32_t value);
  void WriteBool(bool value);
  void WriteString(const std::string& value);
  // 写入元素个数，后面跟着那么多个元素。
  void WriteCount(std::size_t count);

  const std::string& bytes() const { return bytes_; }

 private:
  std::string bytes_;
};

// 每个 Read 在数据不够时都抛出 DecodeError，不会读到缓冲区外面。
// 只保存指向数据的指针，所以 bytes 必须比 ByteReader 活得久。
class ByteReader {
 public:
  explicit ByteReader(const std::string& bytes);

  std::uint8_t ReadU8();
  std::int32_t ReadI32();
  bool ReadBool();
  std::string ReadString();
  // 读取元素个数。超过 limit 时抛出：防止坏数据让我们按一个巨大的数字分配内存。
  std::size_t ReadCount(std::size_t limit);

  bool AtEnd() const { return position_ == size_; }

 private:
  // 确认后面至少还有 count 字节。
  void Require(std::size_t count) const;

  const char* data_;
  std::size_t size_;
  std::size_t position_ = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_BYTE_BUFFER_H_
