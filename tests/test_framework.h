// 极简单元测试框架（团队自写，没有第三方依赖）。
//
// 用法：
//   TEST(DamageHitsBlockFirst) {
//     EXPECT_EQ(unit.hp(), 10);
//     EXPECT_TRUE(unit.IsAlive());
//     EXPECT_THROW(registry.Create("nope"), std::out_of_range);
//   }
// 每个 TEST 会在程序启动时自动登记，test_main.cc 依次运行并汇总结果。
// 断言失败不会中断当前测试，而是记录下来继续执行，方便一次看到全部问题。
#ifndef TESTS_TEST_FRAMEWORK_H_
#define TESTS_TEST_FRAMEWORK_H_

#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace test {

struct TestCase {
  std::string name;
  void (*function)();
};

// 用函数内的静态变量保存，避免不同 .cc 文件之间静态初始化顺序的问题。
inline std::vector<TestCase>& AllTests() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int& FailureCount() {
  static int failures = 0;
  return failures;
}

struct Registrar {
  Registrar(const char* name, void (*function)()) {
    AllTests().push_back({name, function});
  }
};

// 把值写成文字：枚举没有 operator<<，转成整数再输出。
template <typename T>
typename std::enable_if<std::is_enum<T>::value, std::string>::type ToText(
    const T& value) {
  return std::to_string(static_cast<long long>(value));
}

template <typename T>
typename std::enable_if<!std::is_enum<T>::value, std::string>::type ToText(
    const T& value) {
  std::ostringstream os;
  os << std::boolalpha << value;
  return os.str();
}

inline void ReportFailure(const char* file, int line,
                          const std::string& message) {
  ++FailureCount();
  std::cout << "    FAILED " << file << ":" << line << "\n      " << message
            << "\n";
}

template <typename A, typename B>
void ExpectEq(const A& actual, const B& expected, const char* actual_text,
              const char* expected_text, const char* file, int line) {
  if (!(actual == expected)) {
    ReportFailure(file, line,
                  std::string(actual_text) + " == " + expected_text +
                      "\n      actual:   " + ToText(actual) +
                      "\n      expected: " + ToText(expected));
  }
}

}  // namespace test

#define TEST(name)                                         \
  static void name();                                      \
  static ::test::Registrar registrar_##name(#name, &name); \
  static void name()

#define EXPECT_TRUE(condition)                               \
  do {                                                       \
    if (!(condition)) {                                      \
      ::test::ReportFailure(__FILE__, __LINE__, #condition); \
    }                                                        \
  } while (false)

#define EXPECT_FALSE(condition) EXPECT_TRUE(!(condition))

#define EXPECT_EQ(actual, expected) \
  ::test::ExpectEq((actual), (expected), #actual, #expected, __FILE__, __LINE__)

#define EXPECT_THROW(statement, exception_type)                           \
  do {                                                                    \
    bool caught = false;                                                  \
    try {                                                                 \
      statement;                                                          \
    } catch (const exception_type&) {                                     \
      caught = true;                                                      \
    }                                                                     \
    if (!caught) {                                                        \
      ::test::ReportFailure(__FILE__, __LINE__,                           \
                            #statement " should throw " #exception_type); \
    }                                                                     \
  } while (false)

#endif  // TESTS_TEST_FRAMEWORK_H_
