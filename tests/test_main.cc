// 运行全部已登记的测试，返回值 0 表示全部通过。
#include <exception>
#include <iostream>

#include "test_framework.h"

int main() {
  int failed_tests = 0;
  for (const test::TestCase& test_case : test::AllTests()) {
    const int failures_before = test::FailureCount();
    try {
      test_case.function();
    } catch (const std::exception& error) {
      ++test::FailureCount();
      std::cout << "    unexpected exception: " << error.what() << "\n";
    }
    const bool passed = test::FailureCount() == failures_before;
    std::cout << (passed ? "[ OK ] " : "[FAIL] ") << test_case.name << "\n";
    if (!passed) {
      ++failed_tests;
    }
  }
  std::cout << "\n"
            << test::AllTests().size() - static_cast<std::size_t>(failed_tests)
            << " / " << test::AllTests().size() << " tests passed\n";
  return failed_tests == 0 ? 0 : 1;
}
