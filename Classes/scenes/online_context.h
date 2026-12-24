// 联机时在几个场景之间传递的东西。
#ifndef CLASSES_SCENES_ONLINE_CONTEXT_H_
#define CLASSES_SCENES_ONLINE_CONTEXT_H_

#include <memory>
#include <string>

#include "net/online_session.h"

namespace deckbuilder {

// 房间界面和战斗界面来回切换时，把这个结构体整个传给下一个场景。
// 里面都是 shared_ptr 和字符串，按值拷贝即可；最后一个持有它的场景销毁时，
// 会话析构，网络连接自动关闭。
struct OnlineContext {
  std::shared_ptr<OnlineSession> session;
  // 房主：显示在房间界面顶部的一行，例如「把这个地址告诉队友：192.168.1.5」。
  std::string address_text;
  // 加入的一方：连的是哪个地址。对面是房主还是独立服务器要握手后才知道，
  // 所以顶部那行字由房间界面自己拼。
  std::string remote_address;
  // 从「在线联机」进入，地址可由玩家在连接前指定。
  bool internet = false;
  // 已确认由公开入口建房，或已从目录看到该房间。
  bool public_room = false;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_ONLINE_CONTEXT_H_
