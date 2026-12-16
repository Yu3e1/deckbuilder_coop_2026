// 按字符串 id 创建对象的注册表（模板）。
//
// 遗物、敌人、角色都需要「给一个 id，造一个新对象」：存档和联机消息里只
// 保存 id，进入战斗时再创建对象。三者的注册和创建逻辑完全一样，所以写成
// 模板，避免同一段代码抄三遍。
//
// 新增内容时：写好子类，在对应的注册函数里加一行 Register 即可，
// 不需要改动 Battle 或界面代码。
#ifndef CLASSES_CORE_COMMON_REGISTRY_H_
#define CLASSES_CORE_COMMON_REGISTRY_H_

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace deckbuilder {

template <typename T>
class Registry {
 public:
  using Factory = std::function<std::unique_ptr<T>()>;

  // 注册一个 id。同一个 id 注册两次说明内容表写错了，抛出异常。
  void Register(const std::string& id, Factory factory) {
    if (!factories_.emplace(id, std::move(factory)).second) {
      throw std::invalid_argument("Registry: duplicate id: " + id);
    }
  }

  // 正式内容直接用子类自己的 kId，测试也可以指定其他名字。
  // 注册时只保存创建方法，每次 Create 再构造独立的对象。
  template <typename Derived>
  void Register(const std::string& id = Derived::kId) {
    Register(id, [] { return std::make_unique<Derived>(); });
  }

  bool Contains(const std::string& id) const {
    return factories_.find(id) != factories_.end();
  }

  // 创建一个新对象。id 不存在时抛出 std::out_of_range，
  // 例如联机消息或存档里出现了本机没有的内容。
  std::unique_ptr<T> Create(const std::string& id) const {
    const auto it = factories_.find(id);
    if (it == factories_.end()) {
      throw std::out_of_range("Registry: unknown id: " + id);
    }
    return it->second();
  }

  std::vector<std::string> Ids() const {
    std::vector<std::string> ids;
    ids.reserve(factories_.size());
    for (const auto& entry : factories_) {
      ids.push_back(entry.first);
    }
    return ids;
  }

 private:
  std::unordered_map<std::string, Factory> factories_;
};

}  // namespace deckbuilder

#endif  // CLASSES_CORE_COMMON_REGISTRY_H_
