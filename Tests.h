#ifndef TESTS_HEADER
#define TESTS_HEADER

#include "EvaluatorHigh.h"
#include "EvaluatorA5Lowball.h"
#include "Evaluator27Lowball.h"
#include "EvaluatorOmaha.h"
#include "EvaluatorBadugi.h"
#include "EvaluatorHighLow.h"
#include "TestsBruteForce.h"
#include "TestsCFR.h"
#include "TestsRazzMulti.h"

namespace TESTS {
  // The brute-force tests take ~10 seconds at -O2; pass false to run only the fast hand-written tests
  inline void RunAllTests(bool run_brute_force_tests = true) {
    Omaha::TestOmahaEvaluator();
    Omaha::TestOmahaLowEvaluator();
    DueceToSevenLowball::Test27Evaluator();
    HighPoker::TestEvaluatorHigh();
    A5Lowball::TestA5Evaluator();
    Badugi::TestBadugiEvaluator();
    HighLow::TestEvaluatorArchie66();
    if(run_brute_force_tests) BruteForce::RunBruteForceTests();
    CFRTests::RunCFRTests();
    RazzMultiTests::RunRazzMultiTests();
  }
}

#endif
