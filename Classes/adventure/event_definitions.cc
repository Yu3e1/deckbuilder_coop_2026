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

template <typename OutcomeT, typename... Args>
std::unique_ptr<EventOutcome> Make(Args&&... args) {
  return std::unique_ptr<EventOutcome>(
      new OutcomeT(std::forward<Args>(args)...));
}

// 把若干项结果装进一个列表（std::unique_ptr 不能放进花括号初始化列表）。
template <typename... Ts>
OutcomeList Outcomes(Ts... outcomes) {
  OutcomeList list;
  const int expand[] = {0, (list.push_back(std::move(outcomes)), 0)...};
  (void)expand;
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
    return std::unique_ptr<AdventureEvent>(new AdventureEvent(
        std::move(id_), std::move(title_), std::move(text_),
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
          .Option("研墨一试", Outcomes(Make<UpgradeRandomCardOutcome>()))
          .Option("带走卖掉", Outcomes(Make<GainGoldOutcome>(30)))
          .Build());

  events.push_back(
      EventBuilder("leaking_shelf", "漏雨的书架",
                   "雨水顺着书架往下淌，最上层有一册书眼看就要泡烂了。")
          .Option("冒雨抢救",
                  Outcomes(Make<LoseHpOutcome>(6),
                           Make<RandomCardOutcome>(CardRarity::kRare)))
          .Option("绕开走", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("bookworm_peddler", "蠹鱼商人",
                   "一条成了精的蠹鱼摊开包袱：「好东西，不二价。」")
          .Option("买下那件怪东西",
                  Outcomes(Make<PayGoldOutcome>(45),
                           Make<RandomRelicOutcome>()))
          .Option("只买一页残稿",
                  Outcomes(Make<PayGoldOutcome>(20),
                           Make<RandomCardOutcome>(CardRarity::kCommon)))
          .Option("不买", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("manuscript_furnace", "焚稿炉",
                   "炉火还没有熄，旁边堆着没烧完的废稿。")
          .Option("把一张牌投进去",
                  Outcomes(Make<RemoveStarterCardOutcome>()))
          .Option("烤烤火", Outcomes(Make<HealOutcome>(10)))
          .Build());

  events.push_back(
      EventBuilder("broken_rubbing", "残缺的碑帖",
                   "墙上嵌着半块碑帖，笔画苍劲，只是缺了下半。")
          .Option("静心临摹", Outcomes(Make<GainMaxHpOutcome>(5)))
          .Option("拓一份带走",
                  Outcomes(Make<RandomCardOutcome>(CardRarity::kCommon)))
          .Build());

  events.push_back(
      EventBuilder("ink_pond", "墨池",
                   "一池浓墨，水面平得像镜子，隐约有东西在底下游动。")
          .Option("喝一口",
                  Outcomes(Make<HealOutcome>(18),
                           Make<AddCardOutcome>(kBlotPageId)))
          .Option("洗一洗笔",
                  Outcomes(Make<LoseHpOutcome>(5),
                           Make<UpgradeRandomCardOutcome>()))
          .Option("离开", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("paper_gamblers", "对弈的纸人",
                   "两个纸人在下棋，其中一个朝你招手：「押一注？」")
          .Option("押 25 墨锭",
                  Outcomes(Make<PayGoldOutcome>(25),
                           Make<GambleOutcome>(50, 60)))
          .Option("看一会儿就走", Outcomes())
          .Build());

  events.push_back(
      EventBuilder("sealed_mezzanine", "封存的夹层",
                   "书架背后有一道暗格，封条上的字已经褪色。")
          .Option("撬开它",
                  Outcomes(Make<LoseHpOutcome>(8), Make<RandomRelicOutcome>()))
          .Option("记下位置，告诉后来人", Outcomes(Make<GainGoldOutcome>(15)))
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
