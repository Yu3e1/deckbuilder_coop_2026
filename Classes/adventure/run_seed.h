// 冒险的种子：一个最多九位的正整数。同一个种子、同一个角色、同样的选择，
// 地图、奖励牌、遗物、奇遇、墨坊货物和每场战斗的洗牌都完全一样，所以
// 把种子记下来就能把一局冒险重新打一遍（种子复盘）。
#ifndef CLASSES_ADVENTURE_RUN_SEED_H_
#define CLASSES_ADVENTURE_RUN_SEED_H_

#include <cstddef>
#include <cstdint>
#include <string>

namespace deckbuilder {

// 种子的范围是 1 ~ kMaxRunSeed，界面上最多输入 kMaxSeedDigits 位数字。
constexpr std::uint32_t kMaxRunSeed = 999999999;
constexpr std::size_t kMaxSeedDigits = 9;

// 把任意一个随机数折算成合法的种子。
std::uint32_t NormalizeSeed(std::uint32_t raw);

// 读玩家输入的种子。text 只能是 1 ~ kMaxSeedDigits 位数字，并且不能全是
// 0；合法时写入 *seed 并返回 true，否则返回 false、不改 *seed。
bool ParseSeed(const std::string& text, std::uint32_t* seed);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_RUN_SEED_H_
