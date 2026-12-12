#include "adventure/run_seed.h"

namespace deckbuilder {

std::uint32_t NormalizeSeed(std::uint32_t raw) { return raw % kMaxRunSeed + 1; }

bool ParseSeed(const std::string& text, std::uint32_t* seed) {
  if (text.empty() || text.size() > kMaxSeedDigits) {
    return false;
  }
  // 最多九位数字，不会超出 32 位无符号整数的范围。
  std::uint32_t value = 0;
  for (const char character : text) {
    if (character < '0' || character > '9') {
      return false;
    }
    value = value * 10 + static_cast<std::uint32_t>(character - '0');
  }
  if (value == 0) {
    return false;
  }
  *seed = value;
  return true;
}

}  // namespace deckbuilder
