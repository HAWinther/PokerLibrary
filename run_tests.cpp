// Build and run:  g++ -std=c++20 -O2 run_tests.cpp -o run_tests && ./run_tests
#include "Tests.h"
#include <iostream>
int main() {
  TESTS::RunAllTests();          // hand-written tests + brute-force regression suite (~10 s)
  std::cout << "ALL TESTS PASSED\n";
}
