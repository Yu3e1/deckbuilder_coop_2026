#include "scenes/online_menu_scene.h"

#include "base/CCAsyncTaskPool.h"
#include "core/content/game_content.h"
#include "net/server_address.h"
#include "net/tcp_channel.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {
namespace {
constexpr std::size_t kPerPage = 4;

std::string ModeName(const std::string& id) {
  if (id == kAdventureEncounterId) return kAdventureEncounterName;
  for (const auto& encounter : GameContent::Instance().encounters()) {
    if (encounter.id == id) return encounter.name;
  }
  return "合作战斗";
}
}  // namespace

RecentRooms& OnlineMenuScene::History() {
  static RecentRooms rooms;
  return rooms;
}

void OnlineMenuScene::CheckServer() {
  if (Busy() || !IsServerHost(address_)) return;
  page_ = 0;
  const auto address = address_;
  try {
    auto work = browser_.Start([address] {
      return TcpChannel::Connect(address, kDefaultPort, 2800);
    }, RoomBrowser::Clock::now());
    // 和真正进房使用不同的任务队列，查目录时仍可以建房和加房。
    using Pool = cocos2d::AsyncTaskPool;
    Pool::getInstance()->enqueue(Pool::TaskType::TASK_OTHER, std::move(work));
  } catch (const std::exception&) {
    browser_.Cancel();
  }
  UpdateServerLabel();
  redraw_directory_ = true;
}

void OnlineMenuScene::UpdateServerLabel() {
  const std::string server = address_ == BuiltInServerAddress()
      ? "默认服务器" : "自选服务器  " + address_;
  server_label_->setString(server + "    " + NetworkVersion() + "    " +
                          browser_.StatusText());
  server_label_->setScale(1);
  FitLabelWidth(server_label_, 1150);
  const auto recent = History().For(address_);
  recent_button_->setVisible(!recent.empty());
  recent_label_->setString(recent.empty() ? "" : "再加入  " + recent.front());
}

void OnlineMenuScene::JoinListed(const std::string& code) {
  if (Busy() || code.empty() || !IsValidRoomCode(code)) return;
  if (directory_->isVisible()) ShowDirectory(false);
  room_code_ = code;
  paste_error_.clear();
  replace_code_ = true;
  RefreshInputs();
  // 房间在点击前可能已经关闭。只加入，绝不代替原房主另开同号房。
  Connect(true, code);
}

void OnlineMenuScene::ShowDirectory(bool visible) {
  if (Busy()) return;
  directory_->setVisible(visible);
  quick_->setVisible(!visible);
  if (!visible) {
    RefreshInputs();
    return;
  }
  control_down_ = false;
  retry_->setVisible(false);
  page_ = 0;
  if (browser_.status() != RoomBrowser::Status::kChecking) CheckServer();
  redraw_directory_ = true;
}

void OnlineMenuScene::DrawDirectory() {
  using namespace cocos2d;
  using Status = RoomBrowser::Status;
  redraw_directory_ = false;
  directory_->removeAllChildren();
  const auto status = browser_.status();
  const auto& rows = browser_.rows();
  const Color3B dim(197, 185, 164);
  const Color3B brown(78, 66, 56);
  const Color3B jade(61, 108, 85);

  auto* title = MakeLabel("房间列表", 42, theme::kPaper);
  title->setPosition(60, 635);
  directory_->addChild(title);
  auto* service = MakeLabel(server_label_->getString(), 18, dim);
  service->setPosition(62, 594);
  FitLabelWidth(service, 1140);
  directory_->addChild(service);
  if (status != Status::kChecking) {
    auto* refresh = MakeButton("刷新列表", Size(170, 48), brown, [this] {
      if (browser_.status() != Status::kChecking) CheckServer();
    });
    refresh->setPosition(Vec2(1050, 619));
    directory_->addChild(refresh);
  }

  auto* board = MakePanel(Size(760, 420), theme::kBoard);
  board->setPosition(Vec2(60, 150));
  directory_->addChild(board);
  auto* caption = MakeLabel("公开房间", 28, theme::kPaper);
  caption->setPosition(28, 358);
  board->addChild(caption);
  if (status == Status::kOnline) {
    auto* create = MakeButton("公开建房", Size(158, 48), jade, [this] {
      if (Busy() || browser_.status() != Status::kOnline) return;
      ShowDirectory(false);
      Connect(false, "", true);
    });
    create->setPosition(Vec2(576, 350));
    board->addChild(create);
    auto* note = MakeLabel("同服玩家均可查看和加入", 17, dim);
    note->setPosition(195, 367);
    board->addChild(note);
  }

  if (rows.empty()) {
    std::string line = "暂时没有可加入的公开房";
    std::string help = "可以公开建房等人，也可以返回创建好友房。";
    if (status == Status::kLegacy) {
      line = "当前服务器只支持房号邀请";
      help = "返回后创建房间，或输入朋友的四位房号。";
    } else if (status == Status::kChecking) {
      line = "正在查找可加入的房间";
      help = "按返回可以直接建房或输房号。";
    } else if (status == Status::kMismatch) {
      line = "服务器和游戏版本不匹配";
      help = "请使用与服务器相同协议的游戏版本。";
    } else if (status != Status::kOnline) {
      line = "暂时收不到服务器回应";
      help = "可以刷新重试，或返回后在更多设置里检查地址。";
    }
    auto* label = MakeLabel(line, 25, theme::kGold);
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    label->setPosition(380, 211);
    board->addChild(label);
    auto* tip = MakeLabel(help, 19, dim);
    tip->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    tip->setPosition(380, 161);
    board->addChild(tip);
  }
  const std::size_t pages = (rows.size() + kPerPage - 1) / kPerPage;
  if (page_ >= pages) page_ = 0;
  for (std::size_t i = 0; i < kPerPage && page_ * kPerPage + i < rows.size(); ++i) {
    const auto& row = rows[page_ * kPerPage + i];
    const float y = 278.0f - static_cast<float>(i) * 66;
    const auto code = row.code;
    auto* number = MakeLabel(code, 27, theme::kGold);
    number->setPosition(32, y + 10);
    board->addChild(number);
    auto* mode = MakeLabel(ModeName(row.encounter), 20, theme::kPaper);
    FitLabelWidth(mode, 295);
    mode->setPosition(160, y + 15);
    board->addChild(mode);
    auto* count = MakeLabel(std::to_string(row.players) + " / 4 人", 19, dim);
    count->setPosition(470, y + 15);
    board->addChild(count);
    auto* join = MakeButton("加入", Size(150, 48), jade, [this, code] {
      if (browser_.status() == Status::kOnline && !redraw_directory_) JoinListed(code);
    });
    join->setPosition(Vec2(580, y));
    board->addChild(join);
  }
  if (pages > 1) {
    auto* page = MakeLabel("第 " + std::to_string(page_ + 1) + " / " +
                           std::to_string(pages) + " 页", 18, dim);
    page->setPosition(32, 28);
    board->addChild(page);
    for (int i = 0; i < 2; ++i) {
      if ((!i && !page_) || (i && page_ + 1 == pages)) continue;
      auto* button = MakeButton(i ? "下一页" : "上一页", Size(120, 42), brown, [this, i] {
        if (redraw_directory_) return;
        page_ = i ? page_ + 1 : page_ - 1;
        redraw_directory_ = true;
      });
      button->setPosition(Vec2(477.0f + 132.0f * i, 16));
      board->addChild(button);
    }
  }

  auto* panel = MakePanel(Size(370, 420), theme::kBoard);
  panel->setPosition(Vec2(850, 150));
  directory_->addChild(panel);
  auto* recent = MakeLabel("最近加入", 28, theme::kPaper);
  recent->setPosition(26, 358);
  panel->addChild(recent);
  const auto codes = History().For(address_);
  auto* desc = MakeLabel(codes.empty() ? "还没有加入过这里的房间。" : "点房号尝试再加入，空房会关闭。",
                         18, dim);
  desc->setPosition(26, 309);
  panel->addChild(desc);
  for (std::size_t i = 0; i < codes.size(); ++i) {
    const auto code = codes[i];
    auto* recent_join = MakeButton("再加入  " + code, Size(318, 52), Color3B(55, 83, 107),
                                  [this, code] { JoinListed(code); });
    recent_join->setPosition(Vec2(26, 230.0f - 67.0f * i));
    panel->addChild(recent_join);
  }
  if (!codes.empty()) {
    auto* clear = MakeButton("清空记录", Size(140, 42), brown, [this] {
      History().Forget(address_, "");
      UpdateServerLabel();
      redraw_directory_ = true;
    });
    clear->setPosition(Vec2(204, 24));
    panel->addChild(clear);
  }
  error_label_->setColor(theme::kGold);
  error_label_->setString("只和朋友玩？点「返回」创建好友房。最近记录仅在本次游戏保留。");
}

}  // namespace deckbuilder
