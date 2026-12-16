#include "net/frame_codec.h"

#include <cstdint>
#include <stdexcept>

#include "net/byte_buffer.h"

namespace deckbuilder {

namespace {
constexpr std::size_t kHeaderSize = 4;
}  // namespace

std::string MakeFrame(const std::string& payload) {
  if (payload.size() > kMaxFrameSize) {
    throw std::length_error("message is too large to send");
  }
  ByteWriter header;
  header.WriteI32(static_cast<std::int32_t>(payload.size()));
  return header.bytes() + payload;
}

void FrameAssembler::Append(const char* data, std::size_t size) {
  buffer_.append(data, size);
}

bool FrameAssembler::Next(std::string* payload) {
  if (buffer_.size() - offset_ < kHeaderSize) {
    return false;
  }
  const std::string header = buffer_.substr(offset_, kHeaderSize);
  ByteReader reader(header);
  const std::int32_t length = reader.ReadI32();
  if (length < 0 || static_cast<std::size_t>(length) > kMaxFrameSize) {
    throw DecodeError("invalid frame length");
  }
  const std::size_t size = static_cast<std::size_t>(length);
  if (buffer_.size() - offset_ < kHeaderSize + size) {
    return false;  // 正文还没收全，等下一次 Append。
  }
  payload->assign(buffer_, offset_ + kHeaderSize, size);
  offset_ += kHeaderSize + size;
  // 一批连到的帧共用缓冲区，避免逐帧搬动后面的数据。
  if (offset_ == buffer_.size() ||
      (offset_ >= 4096 && offset_ >= buffer_.size() / 2)) {
    buffer_.erase(0, offset_);
    offset_ = 0;
  }
  return true;
}

}  // namespace deckbuilder
