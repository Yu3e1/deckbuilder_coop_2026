#include "ui/deck_picker.h"

#include <algorithm>
#include <new>
#include <utility>

#include "core/content/game_content.h"
#include "ui/card_view.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Size kCardSize(150.0f, 98.0f);
constexpr float kGap = 6.0f;
const cocos2d::Color3B kDisabledColor(92, 90, 88);
const cocos2d::Color3B kSelectedColor(190, 140, 40);
const cocos2d::Color3B kPagerColor(84, 76, 66);
const cocos2d::Color3B kDimText(172, 164, 150);

}  // namespace

constexpr std::size_t DeckPicker::kColumns;
constexpr std::size_t DeckPicker::kRows;
constexpr float DeckPicker::kGridWidth;
constexpr float DeckPicker::kGridHeight;
constexpr std::size_t DeckPicker::kNoSelection;

DeckPicker* DeckPicker::Create(const std::vector<std::string>& card_ids,
                               const std::vector<bool>& selectable,
                               PickCallback on_pick,
                               const std::vector<bool>& highlighted) {
  auto* picker = new (std::nothrow) DeckPicker();
  if (picker == nullptr) return nullptr;
  picker->highlighted_ = highlighted;
  if (picker->Init(card_ids, selectable, std::move(on_pick))) {
    picker->autorelease();
    return picker;
  }
  delete picker;
  return nullptr;
}

bool DeckPicker::Init(const std::vector<std::string>& card_ids,
                      const std::vector<bool>& selectable,
                      PickCallback on_pick) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  card_ids_ = card_ids;
  selectable_ = selectable;
  selectable_.resize(card_ids_.size(), true);
  on_pick_ = std::move(on_pick);
  Rebuild();
  scheduleUpdate();
  return true;
}

std::size_t DeckPicker::PageCount() const {
  const std::size_t per_page = kColumns * kRows;
  return std::max<std::size_t>(1, (card_ids_.size() + per_page - 1) / per_page);
}

void DeckPicker::SetSelected(std::size_t deck_index) {
  selected_ = deck_index;
  Rebuild();
}

void DeckPicker::update(float /*delta*/) {
  if (has_pending_page_) {
    has_pending_page_ = false;
    page_ = pending_page_;
    Rebuild();
  }
  if (has_pending_pick_) {
    has_pending_pick_ = false;
    // 回调里可能把本节点从场景里拿掉。先把要用的东西拷到局部变量，
    // 并且多持有一次引用，保证回调返回之前本对象不会被销毁。
    const PickCallback callback = on_pick_;
    const std::size_t index = pending_pick_;
    retain();
    if (callback) {
      callback(index);
    }
    release();
  }
}

void DeckPicker::Rebuild() {
  removeAllChildren();
  const CardLibrary& cards = GameContent::Instance().cards();
  const std::size_t per_page = kColumns * kRows;
  const std::size_t first = page_ * per_page;
  const std::size_t last = std::min(card_ids_.size(), first + per_page);

  for (std::size_t i = first; i < last; ++i) {
    const Card& card = cards.Get(card_ids_[i]);
    const bool can_pick = on_pick_ != nullptr && selectable_[i];
    // 只能看的网格全部按原色画；可以选的网格里，选不了的牌画成灰色。
    cocos2d::Color3B color = CardColor(FaceOf(card));
    if (on_pick_ != nullptr && !selectable_[i]) {
      color = kDisabledColor;
    }
    if (i == selected_) {
      color = kSelectedColor;
    }
    cocos2d::ui::Layout* panel = MakeSmallCard(card, kCardSize, color);
    if (i < highlighted_.size() && highlighted_[i]) {
      auto* rim = MakeRoundedBox({kCardSize.width + 4, kCardSize.height + 4},
                                 9.0f, {0, 0, 0, 0}, 1.0f,
                                 {0.95f, 0.80f, 0.46f, 1.0f});
      rim->setPosition(-2.0f, -2.0f);
      panel->addChild(rim);
    }
    const std::size_t column = (i - first) % kColumns;
    const std::size_t row = (i - first) / kColumns;
    // 第 0 行在最上面。
    panel->setPosition(cocos2d::Vec2(
        static_cast<float>(column) * (kCardSize.width + kGap),
        kGridHeight - static_cast<float>(row + 1) * (kCardSize.height + kGap) +
            kGap));
    if (can_pick) {
      panel->setTouchEnabled(true);
      panel->addClickEventListener([this, i](cocos2d::Ref* /*sender*/) {
        has_pending_pick_ = true;
        pending_pick_ = i;
      });
    }
    addChild(panel);
  }

  if (PageCount() <= 1) {
    return;
  }
  const cocos2d::Size button_size(96.0f, 34.0f);
  const float y = kGridHeight + 8.0f;
  auto* page_label = MakeLabel("第 " + std::to_string(page_ + 1) + " / " +
                                   std::to_string(PageCount()) + " 页",
                               16.0f, kDimText);
  page_label->setPosition(kGridWidth - 320.0f, y + 6.0f);
  addChild(page_label);
  if (page_ > 0) {
    auto* previous = MakeButton("上一页", button_size, kPagerColor, [this] {
      has_pending_page_ = true;
      pending_page_ = page_ - 1;
    });
    previous->setPosition(cocos2d::Vec2(kGridWidth - 204.0f, y));
    addChild(previous);
  }
  if (page_ + 1 < PageCount()) {
    auto* next = MakeButton("下一页", button_size, kPagerColor, [this] {
      has_pending_page_ = true;
      pending_page_ = page_ + 1;
    });
    next->setPosition(cocos2d::Vec2(kGridWidth - 100.0f, y));
    addChild(next);
  }
}

}  // namespace deckbuilder
