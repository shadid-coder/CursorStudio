#include "test_framework.hpp"

int main() {
  int failedTests = 0;
  for (auto& t : Registry()) {
    int before = Failures();
    t.fn();
    bool ok = Failures() == before;
    std::printf("[%s] %s\n", ok ? " OK " : "FAIL", t.name);
    if (!ok) ++failedTests;
  }
  std::printf("\n%zu tests, %d failed, %d failed checks\n", Registry().size(), failedTests, Failures());
  return failedTests == 0 ? 0 : 1;
}
