// 全部奇遇的内容（数据）。新增一个奇遇：在 BuildEvents 里加一段定义。
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "adventure/event.h"
#include "core/card/card_definitions.h"

namespace deckbuilder {

namespace {

using OutcomeList = std::vector<std::unique_ptr<EventOutcome>>;

using std::make_unique;

// 先处理代价，再发放奖励。离开时两个参数都省略。
OutcomeList Outcomes(std::unique_ptr<EventOutcome> first = nullptr,
                     std::unique_ptr<EventOutcome> second = nullptr) {
  OutcomeList list;
  if (first != nullptr) {
    list.push_back(std::move(first));
  }
  if (second != nullptr) {
    list.push_back(std::move(second));
  }
  return list;
}

// 一个奇遇正在定义中：先给标题和正文，再一个个加选项。
class EventBuilder {
 public:
  EventBuilder(std::string id, std::string title, std::string text)
      : id_(std::move(id)), title_(std::move(title)), text_(std::move(text)) {}

  EventBuilder& Option(const std::string& label, OutcomeList outcomes) {
    options_.emplace_back(label, std::move(outcomes));
    return *this;
  }

  std::unique_ptr<AdventureEvent> Build() {
    return std::unique_ptr<AdventureEvent>(
        new AdventureEvent(std::move(id_), std::move(title_), std::move(text_),
                           std::move(options_)));
  }

 private:
  std::string id_;
  std::string title_;
  std::string text_;
  std::vector<EventOption> options_;
};

std::vector<std::unique_ptr<AdventureEvent>> BuildEvents() {
  std::vector<std::unique_ptr<AdventureEvent>> events;

  events.push_back(
      EventBuilder("ownerless_inkstone", "无主的砚台",
                   "案上有一方砚台，墨还没有干，主人却不知去向。")
          .Option("研墨一试", Outcomes(make_unique<UpgradeRandomCardOutcome>()))
          .Option("带走卖掉", Outcomes(make_unique<GainGoldOutcome>(30)))
          .Build());

  events.push_back(
      EventBuilder("leaking_shelf", "漏雨的书架",
                   "雨水顺着书架往下淌，最上层有一册书眼看就要泡烂了。")
          .Option("冒雨抢救",
                  Outcomes(make_unique<LoseHpOutcome>(6),
                           make_unique<RandomCardOutcome>(CardRarity::kRare)))
          .Option("绕开走", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("bookworm_peddler", "蠹鱼商人",
                   "一条成了精的蠹鱼摊开包袱：「好东西，不二价。」")
          .Option("买下那件怪东西", Outcomes(make_unique<PayGoldOutcome>(45),
                                             make_unique<RandomRelicOutcome>()))
          .Option("只买一页残稿",
                  Outcomes(make_unique<PayGoldOutcome>(20),
                           make_unique<RandomCardOutcome>(CardRarity::kCommon)))
          .Option("不买", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("manuscript_furnace", "焚稿炉",
                   "炉火还没有熄，旁边堆着没烧完的废稿。")
          .Option("把一张牌投进去",
                  Outcomes(make_unique<RemoveStarterCardOutcome>()))
          .Option("烤烤火", Outcomes(make_unique<HealOutcome>(10)))
          .Build());

  events.push_back(
      EventBuilder("broken_rubbing", "残缺的碑帖",
                   "墙上嵌着半块碑帖，笔画苍劲，只是缺了下半。")
          .Option("静心临摹", Outcomes(make_unique<GainMaxHpOutcome>(5)))
          .Option("拓一份带走",
                  Outcomes(make_unique<RandomCardOutcome>(CardRarity::kCommon)))
          .Build());

  events.push_back(
      EventBuilder("ink_pond", "墨池",
                   "一池浓墨，水面平得像镜子，隐约有东西在底下游动。")
          .Option("喝一口", Outcomes(make_unique<HealOutcome>(18),
                                     make_unique<AddCardOutcome>(kBlotPageId)))
          .Option("洗一洗笔", Outcomes(make_unique<LoseHpOutcome>(5),
                                       make_unique<UpgradeRandomCardOutcome>()))
          .Option("离开", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("paper_gamblers", "对弈的纸人",
                   "两个纸人在下棋，其中一个朝你招手：「押一注？」")
          .Option("押 25 墨锭", Outcomes(make_unique<PayGoldOutcome>(25),
                                         make_unique<GambleOutcome>(50, 60)))
          .Option("看一会儿就走", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("sealed_mezzanine", "封存的夹层",
                   "书架背后有一道暗格，封条上的字已经褪色。")
          .Option("撬开它", Outcomes(make_unique<LoseHpOutcome>(8),
                                     make_unique<RandomRelicOutcome>()))
          .Option("记下位置，告诉后来人",
                  Outcomes(make_unique<GainGoldOutcome>(15)))
          .Build());

  return events;
}

}  // namespace

const std::vector<std::unique_ptr<AdventureEvent>>& AllEvents() {
  // 函数内的静态对象：第一次用到时才创建，C++11 起保证只创建一次。
  static const std::vector<std::unique_ptr<AdventureEvent>> events =
      BuildEvents();
  return events;
}

}  // namespace deckbuilder
