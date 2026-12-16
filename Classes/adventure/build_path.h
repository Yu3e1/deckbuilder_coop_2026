// 战后构筑方向。每个角色有两条路线，编号 0 保留原始奖励。
#ifndef CLASSES_ADVENTURE_BUILD_PATH_H_
#define CLASSES_ADVENTURE_BUILD_PATH_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace deckbuilder {

class CardLibrary;

class BuildPath {
 public:
  BuildPath(std::string name, std::string hint, std::vector<std::string> ids);

  const std::string& name() const { return name_; }
  const std::string& hint() const { return hint_; }
  const std::vector<std::string>& card_ids() const { return ids_; }
  bool Matches(const std::string& id) const;
  std::size_t Count(const std::vector<std::string>& deck) const;

  // 只在原三张均不匹配时，替换末位为同稀有度的流派牌。
  // 从本次的原始奖励重新计算，切换方向不消耗冒险随机数。
  std::vector<std::string> Offer(const std::vector<std::string>& original,
                                 const CardLibrary& cards,
                                 std::uint32_t roll) const;

 private:
  std::string name_;
  std::string hint_;
  std::vector<std::string> ids_;
};

const std::vector<BuildPath>& BuildPathsFor(const std::string& character_id);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_BUILD_PATH_H_
