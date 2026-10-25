// The test runner: the hand-written evaluator tests + the brute-force regression suite.
// Build and run with CMake:   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build
// or directly:                g++ -std=c++20 -O2 -I. tests/run_tests.cpp tests/second_translation_unit.cpp -o run_tests
#include "Tests.h"
#include <iostream>

// Defined in second_translation_unit.cpp, which includes all the headers again.
// This makes sure the library can be used from more than one .cpp file (no duplicate symbols).
int second_translation_unit_check();

int main() {
  if(second_translation_unit_check() != 1) return 1;
  TESTS::RunAllTests();
  std::cout << "ALL TESTS PASSED\n";
  return 0;
}
