#ifndef CLASSES_NET_CHECKPOINT_H_
#define CLASSES_NET_CHECKPOINT_H_

#include "net/room.h"

namespace deckbuilder {
// 文件由服务器管理员指定，客户端不能指定路径。
Room::Options CheckpointFile(const std::string& path);
}  // namespace deckbuilder
#endif
