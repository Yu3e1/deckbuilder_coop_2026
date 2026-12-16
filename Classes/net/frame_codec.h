// 分帧：TCP 是字节流，没有「一条消息」的边界，要自己划分。
#ifndef CLASSES_NET_FRAME_CODEC_H_
#define CLASSES_NET_FRAME_CODEC_H_

#include <cstddef>
#include <string>

namespace deckbuilder {

// 单条消息的长度上限。一份快照通常只有几 KB。
constexpr std::size_t kMaxFrameSize = 1024 * 1024;

// 一帧 = 4 字节长度（高位在前）+ 消息正文。
// 正文超过 kMaxFrameSize 时抛出 std::length_error。
std::string MakeFrame(const std::string& payload);

// 把收到的零散字节重新拼成一条条完整的消息。
// 一次 recv 可能只收到半条消息，也可能一次收到好几条，
// 所以先全部 Append 进来，再用 Next 逐条取出。
class FrameAssembler {
 public:
  void Append(const char* data, std::size_t size);

  // 取出下一条完整消息的正文。还没收全时返回 false。
  // 长度字段超过 kMaxFrameSize 时抛出 DecodeError（对方发来的不是我们的协议）。
  bool Next(std::string* payload);

 private:
  std::size_t offset_ = 0;
  std::string buffer_;
};

}  // namespace deckbuilder

#endif  // CLASSES_NET_FRAME_CODEC_H_
