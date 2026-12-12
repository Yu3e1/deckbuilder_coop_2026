// 战绩：玩过几局、赢过几局、每个角色的最好成绩，以及难度解锁到第几级。
#ifndef CLASSES_ADVENTURE_RUN_RECORDS_H_
#define CLASSES_ADVENTURE_RUN_RECORDS_H_

#include <string>
#include <vector>

namespace deckbuilder {

// 一个角色的战绩。
struct CharacterRecord {
  std::string character_id;
  int runs = 0;  // 打完（通关、倒下或放弃）的局数
  int wins = 0;  // 通关的局数
  // 通关过的最高难度；还没通关过时为 -1。
  int best_difficulty = -1;
  // 一局里打赢的战斗场数最多是多少。
  int most_battles_won = 0;
};

// 一局打完之后要记的东西。
struct RunOutcome {
  std::string character_id;
  int difficulty = 0;
  bool won = false;
  int battles_won = 0;
};

// 全部战绩。只能通过 Record() 修改，「赢了才解锁下一级难度」这条规则
// 只写在这一处。
class RunRecords {
 public:
  int total_runs() const;
  int total_wins() const;
  // 现在最高能选第几级难度：通关第 n 级后解锁第 n + 1 级，从 0 级开始。
  int highest_unlocked_difficulty() const { return unlocked_difficulty_; }
  // 按第一次玩到的先后排列。
  const std::vector<CharacterRecord>& characters() const { return characters_; }
  // 某个角色的战绩；还没玩过时返回全是 0 的一份。
  CharacterRecord RecordFor(const std::string& character_id) const;

  // 记下一局的结果。返回这一局有没有新解锁一级难度。
  bool Record(const RunOutcome& outcome);

  // 写成文字和读回来，格式和存档一样是「名字=值」。读的时候格式不对
  // 返回 false，不改 *records。
  std::string Encode() const;
  static bool Decode(const std::string& text, RunRecords* records);

 private:
  int unlocked_difficulty_ = 0;
  std::vector<CharacterRecord> characters_;
};

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_RUN_RECORDS_H_
