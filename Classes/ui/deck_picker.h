// 牌组一览：把一组牌排成网格，可以只是看，也可以点一张来选。
// 休整时挑一张牌精修、墨坊里挑一张牌删掉、地图上查看牌组都用它。
#ifndef CLASSES_UI_DECK_PICKER_H_
#define CLASSES_UI_DECK_PICKER_H_

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace deckbuilder {

class DeckPicker : public cocos2d::Node {
 public:
  // 玩家点了牌组里的第 deck_index 张牌。
  using PickCallback = std::function<void(std::size_t deck_index)>;

  // 每页 4 行 8 列。
  static constexpr std::size_t kColumns = 8;
  static constexpr std::size_t kRows = 4;
  // 整个网格占的大小（不含上方的翻页按钮）。
  static constexpr float kGridWidth = 1242.0f;
  static constexpr float kGridHeight = 414.0f;

  // card_ids：按牌组里的顺序。
  // selectable：和 card_ids 一样长，false 的牌画成灰色、点不了；传空列表
  // 表示每一张都可以点。
  // on_pick：为空时整个网格只能看。
  // highlighted：按牌组下标标记需要高亮的卡牌，不改变可选性。
  // 网格的左下角在本节点的原点；超过一页时，翻页按钮画在网格的右上方。
  static DeckPicker* Create(const std::vector<std::string>& card_ids,
                            const std::vector<bool>& selectable,
                            PickCallback on_pick,
                            const std::vector<bool>& highlighted = {});

  // 把第 deck_index 张牌标成选中（金色）。传 kNoSelection 取消。
  static constexpr std::size_t kNoSelection = static_cast<std::size_t>(-1);
  void SetSelected(std::size_t deck_index);

  void update(float delta) override;

 private:
  DeckPicker() = default;

  bool Init(const std::vector<std::string>& card_ids,
            const std::vector<bool>& selectable, PickCallback on_pick);
  void Rebuild();
  std::size_t PageCount() const;

  std::vector<std::string> card_ids_;
  std::vector<bool> selectable_;
  std::vector<bool> highlighted_;
  PickCallback on_pick_;
  std::size_t page_ = 0;
  std::size_t selected_ = kNoSelection;
  // 点击先记下来，到下一帧的 update 里再处理：点击回调执行期间不重建
  // 网格，也不调用可能把整个场景换掉的回调。
  bool has_pending_pick_ = false;
  std::size_t pending_pick_ = 0;
  bool has_pending_page_ = false;
  std::size_t pending_page_ = 0;
};

}  // namespace deckbuilder

#endif  // CLASSES_UI_DECK_PICKER_H_
