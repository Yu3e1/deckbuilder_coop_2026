// 联机房间：二到四名玩家各自选角色、点准备，在场的人都准备好后自动进入
// 战斗。
#ifndef CLASSES_SCENES_LOBBY_SCENE_H_
#define CLASSES_SCENES_LOBBY_SCENE_H_

#include <array>
#include <string>

#include "cocos2d.h"
#include "scenes/online_context.h"
#include "ui/connection_notice.h"

namespace deckbuilder {

// 房主、客机、连着独立服务器的玩家用同一个界面：只通过 OnlineSession
// 操作，能不能换对手之类的差别也是问它（can_choose_encounter）。
class LobbyScene : public cocos2d::Scene {
 public:
  static LobbyScene* Create(const OnlineContext& context);

  void update(float delta) override;

 private:
  LobbyScene() = default;

  bool InitWithContext(const OnlineContext& context);
  // 按房间的最新状态重画四个位置、选项和按钮。
  void Refresh();
  // 把当前要显示的内容拼成一个字符串，用来判断画面是否需要重画。
  std::string StateSignature() const;
  std::string StatusText() const;
  void Leave();

  OnlineContext context_;
  ConnectionNotice connection_notice_;
  std::string drawn_signature_;
  LobbyState drawn_lobby_;
  int drawn_seat_ = -1;
  std::array<std::string, kMaxPlayers> last_characters_;
  // 已经开始切换到别的场景，之后不再处理。
  bool leaving_ = false;

  // 由场景节点树持有。
  cocos2d::Node* dynamic_layer_ = nullptr;
};

}  // namespace deckbuilder

#endif  // CLASSES_SCENES_LOBBY_SCENE_H_
