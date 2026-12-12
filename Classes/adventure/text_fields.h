// 存档和战绩共用的小工具：「名字=值」一行一项的文字格式。
#ifndef CLASSES_ADVENTURE_TEXT_FIELDS_H_
#define CLASSES_ADVENTURE_TEXT_FIELDS_H_

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace deckbuilder {

// 一段「名字=值」文字读出来的全部项。
class TextFields {
 public:
  // 第一行必须正好是 header，之后每行一项「名字=值」；空行跳过。
  // 第一行不对，或者有一行没有等号、名字重复时返回 false。
  bool Parse(const std::string& text, const std::string& header);

  bool Has(const std::string& key) const;
  // 读一个字符串。没有这一项时返回 false。
  bool GetString(const std::string& key, std::string* value) const;
  // 读一个不小于 0、不大于 max 的整数。没有这一项、不是纯数字或超出
  // 范围时返回 false。
  bool GetNumber(const std::string& key, std::uint32_t max,
                 std::uint32_t* value) const;
  bool GetInt(const std::string& key, int max, int* value) const;
  // 读一个逗号隔开的列表。值为空就是空列表；没有这一项，或者列表里有
  // 空的一段时返回 false。
  bool GetList(const std::string& key, std::vector<std::string>* value) const;

 private:
  std::map<std::string, std::string> fields_;
};

// 写的一边：往 text 后面加一行「名字=值」。
void AppendField(std::string& text, const std::string& key,
                 const std::string& value);
void AppendField(std::string& text, const std::string& key,
                 std::uint32_t value);
void AppendField(std::string& text, const std::string& key,
                 const std::vector<std::string>& values);

}  // namespace deckbuilder

#endif  // CLASSES_ADVENTURE_TEXT_FIELDS_H_
