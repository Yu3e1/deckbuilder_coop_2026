// 冒险测试的工具：把一局冒险现在的状态写成一段文字，用来比较两局是不是
// 一模一样（主机上的那一局和客机的副本）。
#ifndef TESTS_ADVENTURE_RUN_DESCRIBE_H_
#define TESTS_ADVENTURE_RUN_DESCRIBE_H_

#include <string>
#include <vector>

#include "adventure/adventure_run.h"

namespace test {

inline std::string DescribeRun(const deckbuilder::AdventureRun& run) {
  using deckbuilder::ShopItem;
  std::string text = std::to_string(static_cast<int>(run.phase())) + "|" +
                     std::to_string(run.chapter_index()) + "|" +
                     std::to_string(run.build_index()) + "|" +
                     std::to_string(run.state().hp()) + "/" +
                     std::to_string(run.state().max_hp()) + "|" +
                     std::to_string(run.state().gold()) + "|";
  for (const std::vector<std::string>* list :
       {&run.path(), &run.state().deck_ids(), &run.state().relic_ids(),
        &run.state().item_ids(), &run.relic_choices(), &run.reward_choices()}) {
    for (const std::string& id : *list) {
      text += id + ",";
    }
    text += "|";
  }
  for (const ShopItem& item : run.shop().cards) {
    text += item.id + (item.sold ? "x," : ",");
  }
  if (run.current_event() != nullptr) {
    text += "|" + run.current_event()->id();
  }
  return text;
}

}  // namespace test

#endif  // TESTS_ADVENTURE_RUN_DESCRIBE_H_
