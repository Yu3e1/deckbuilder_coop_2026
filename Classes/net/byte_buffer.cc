#include "net/byte_buffer.h"

namespace deckbuilder {

namespace {
// 单个字符串的长度上限。牌面文字远小于这个值。
constexpr std::int32_t kMaxStringLength = 64 * 1024;
}  // namespace

void ByteWriter::WriteU8(std::uint8_t value) {
  bytes_.push_back(static_cast<char>(value));
}

void ByteWriter::WriteI32(std::int32_t value) {
  // 先转成无符号数再移位，负数也有确定的结果。
  const std::uint32_t bits = static_cast<std::uint32_t>(value);
  WriteU8(static_cast<std::uint8_t>((bits >> 24) & 0xFF));
  WriteU8(static_cast<std::uint8_t>((bits >> 16) & 0xFF));
  WriteU8(static_cast<std::uint8_t>((bits >> 8) & 0xFF));
  WriteU8(static_cast<std::uint8_t>(bits & 0xFF));
}

void ByteWriter::WriteBool(bool value) { WriteU8(value ? 1 : 0); }

void ByteWriter::WriteString(const std::string& value) {
  WriteI32(static_cast<std::int32_t>(value.size()));
  bytes_.append(value);
}

void ByteWriter::WriteCount(std::size_t count) {
  WriteI32(static_cast<std::int32_t>(count));
}

ByteReader::ByteReader(const std::string& bytes)
    : data_(bytes.data()), size_(bytes.size()) {}

void ByteReader::Require(std::size_t count) const {
  if (size_ - position_ < count) {
    throw DecodeError("message is truncated");
  }
}

std::uint8_t ByteReader::ReadU8() {
  Require(1);
  return static_cast<std::uint8_t>(data_[position_++]);
}

std::int32_t ByteReader::ReadI32() {
  Require(4);
  std::uint32_t bits = 0;
  for (int i = 0; i < 4; ++i) {
    bits = (bits << 8) | static_cast<std::uint8_t>(data_[position_++]);
  }
  return static_cast<std::int32_t>(bits);
}

bool ByteReader::ReadBool() {
  const std::uint8_t value = ReadU8();
  if (value > 1) {
    throw DecodeError("invalid bool value");
  }
  return value == 1;
}

std::string ByteReader::ReadString() {
  const std::int32_t length = ReadI32();
  if (length < 0 || length > kMaxStringLength) {
    throw DecodeError("invalid string length");
  }
  const std::size_t size = static_cast<std::size_t>(length);
  Require(size);
  std::string value(data_ + position_, size);
  position_ += size;
  return value;
}

std::size_t ByteReader::ReadCount(std::size_t limit) {
  const std::int32_t count = ReadI32();
  if (count < 0 || static_cast<std::size_t>(count) > limit) {
    throw DecodeError("invalid element count");
  }
  return static_cast<std::size_t>(count);
}

}  // namespace deckbuilder
