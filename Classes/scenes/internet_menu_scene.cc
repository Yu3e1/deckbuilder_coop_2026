#include "scenes/internet_menu_scene.h"

#include "net/message.h"
#include "net/server_address.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"
#include "ui/unit_art.h"

namespace deckbuilder {

bool InternetMenuScene::init() {
  return InitMenu(true);
}

// 默认只需要建房和输号。地址、端口与指定存档房收在更多设置里。
void OnlineMenuScene::BuildQuickMenu() {
  using namespace cocos2d;
  quick_ = Node::create();
  addChild(quick_);
  const Color3B dim(197, 185, 164);
  const Color3B secondary(73, 63, 54);
  auto* title = MakeLabel("在线联机", 42, theme::kPaper);
  title->setPosition(60, 635);
  quick_->addChild(title);
  auto* subtitle = MakeLabel("2 至 4 人", 20, theme::kGold);
  subtitle->setPosition(262, 646);
  quick_->addChild(subtitle);
  server_label_ = MakeLabel("", 18, dim);
  server_label_->setPosition(62, 594);
  quick_->addChild(server_label_);
  auto* settings = MakeButton("更多设置", Size(178, 48), secondary,
                              [this] { ShowQuickMenu(false); });
  settings->setPosition(Vec2(1042, 619));
  quick_->addChild(settings);

  auto* list = MakeButton("房间列表", Size(178, 48), Color3B(51, 89, 87),
                           [this] { ShowDirectory(true); });
  list->setPosition(Vec2(844, 619));
  quick_->addChild(list);
  auto* recent = MakeButton("", Size(230, 48), secondary, [this] {
    const auto rooms = History().For(address_);
    if (!rooms.empty()) JoinListed(rooms.front());
  });
  recent->setPosition(Vec2(594, 619));
  recent_label_ = MakeLabel("", 21, theme::kPaper);
  recent_label_->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  recent_label_->setPosition(115, 24);
  recent->addChild(recent_label_);
  recent_button_ = recent;
  quick_->addChild(recent);
  directory_ = Node::create();
  directory_->setVisible(false);
  addChild(directory_, 2);

  auto* host = MakePanel(Size(540, 420), theme::kBoard);
  host->setPosition(Vec2(60, 150));
  quick_->addChild(host);
  auto* host_title = MakeLabel("邀请朋友", 34, theme::kPaper);
  host_title->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  host_title->setPosition(270, 360);
  host->addChild(host_title);

  // 只让头像轻轻落下。按钮和输入框在首帧就可以点。
  const char* names[] = {"砚卫", "蚀师", "刻印师", "执灯人"};
  for (int i = 0; i < 4; ++i) {
    auto* icon = MakeUnitIcon(names[i], 92, Color3B(178, 143, 87));
    const float x = 62.0f + 108.0f * i;
    const float y = (i == 1 || i == 2) ? 213.0f : 202.0f;
    icon->setPosition(x, y + 9);
    icon->setCascadeOpacityEnabled(true);
    icon->setOpacity(0);
    icon->runAction(Sequence::create(DelayTime::create(i * 0.035f),
        Spawn::create(FadeIn::create(0.16f),
          EaseSineOut::create(MoveTo::create(0.16f, Vec2(x, y))), nullptr),
        nullptr));
    host->addChild(icon);
  }

  auto* help = MakeLabel("好友房不公开。建好后点「复制邀请」。", 22, dim);
  help->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  help->setPosition(270, 148);
  host->addChild(help);
  auto* create = MakeButton("创建房间", Size(362, 66), Color3B(62, 112, 86), [this] {
    if (!Busy()) Connect(false, "");
  });
  create->setPosition(Vec2(89, 38));
  host->addChild(create);

  auto* join = MakePanel(Size(580, 420), theme::kBoard);
  join->setPosition(Vec2(640, 150));
  quick_->addChild(join);
  auto* join_title = MakeLabel("输入房间号", 30, theme::kPaper);
  join_title->setPosition(26, 361);
  join->addChild(join_title);

  for (int i = 0; i < kRoomCodeLength; ++i) {
    Node* rim = nullptr;
    auto* box = MakeInputBox(Size(66, 66), &rim);
    box->setPosition(Vec2(24.0f + 78.0f * i, 269));
    join->addChild(box);
    rims_.push_back(rim);
    auto* digit = MakeLabel("0", 40, theme::kPaper);
    digit->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    digit->setPosition(33, 33);
    digit->setString("");
    digits_.push_back(digit);
    box->addChild(digit);
  }
  auto* paste = MakeButton("粘贴邀请", Size(214, 54), secondary, [this] { PasteDigits(); });
  paste->setPosition(Vec2(340, 275));
  join->addChild(paste);
  BuildKeypad(quick_, true);
  auto* tip = MakeLabel("Ctrl+V 粘贴邀请\n回车加入 · Esc 返回", 19, dim);
  tip->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  tip->setPosition(447, 179);
  join->addChild(tip);
  auto* enter = MakeButton("加入房间", Size(214, 66), Color3B(52, 82, 120),
                           [this] { JoinRoom(); });
  enter->setPosition(Vec2(340, 30));
  join->addChild(enter);
}

void OnlineMenuScene::RefreshDigits() {
  using namespace cocos2d;
  UpdateServerLabel();
  for (std::size_t i = 0; i < digits_.size(); ++i) {
    const bool filled = i < room_code_.size();
    const std::string value = filled ? room_code_.substr(i, 1) : "";
    rims_[i]->setVisible(i == room_code_.size() || room_code_.size() == digits_.size());
    auto* label = digits_[i];
    if (label->getString() == value) continue;
    label->setString(value);
    label->stopAllActions();
    if (filled) {
      label->setScale(0.88f);
      label->runAction(EaseSineOut::create(ScaleTo::create(0.11f, 1.0f)));
    }
  }
  error_label_->setColor(theme::kGold);
  if (address_ == "127.0.0.1") {
    error_label_->setString("当前只连接本机。和异地朋友玩，请在更多设置中恢复内置地址。");
  } else if (room_code_.size() == digits_.size()) {
    error_label_->setString("房号已填好，按回车加入。按退格可修改末位。");
  } else {
    const auto missing = digits_.size() - room_code_.size();
    error_label_->setString(room_code_.empty() ? "已有邀请？点「粘贴邀请」，核对房号后按回车。"
                                               : "还差 " + std::to_string(missing) + " 位房号");
  }
}

}  // namespace deckbuilder
