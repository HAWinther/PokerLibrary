#ifndef TESTS_HEADER
#define TESTS_HEADER

#include "EvaluatorHigh.h"
#include "EvaluatorA5Lowball.h"
#include "Evaluator27Lowball.h"
#include "EvaluatorOmaha.h"
#include "EvaluatorBadugi.h"
#include "EvaluatorHighLow.h"

namespace TESTS {
  void RunAllTests() {
    Omaha::TestOmahaEvaluator();
    Omaha::TestOmahaLowEvaluator();
    DueceToSevenLowball::Test27Evaluator();
    HighPoker::TestEvaluatorHigh();
    A5Lowball::TestA5Evaluator();
    Badugi::TestBadugiEvaluator();
    HighLow::TestEvaluatorArchie66();
  }
}

#endif
