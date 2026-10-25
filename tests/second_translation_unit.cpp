// Includes every header a second time in another translation unit.
// If a header defines a non-inline function or variable, linking the test runner fails.
#include "BitOPS.h"
#include "Card.h"
#include "Deck.h"
#include "DrawingStrategy.h"
#include "Evaluator.h"
#include "Evaluator27Lowball.h"
#include "EvaluatorA5Lowball.h"
#include "EvaluatorBadugi.h"
#include "EvaluatorHigh.h"
#include "EvaluatorHighLow.h"
#include "EvaluatorOmaha.h"
#include "Game.h"
#include "Player.h"
#include "Range.h"
#include "Tests.h"
#include "TestsBruteForce.h"
#include "Useful.h"
#include "Equity.h"
#include "Showdown.h"
#include "Utils.h"

int second_translation_unit_check() {
  auto cards = CARDS::CreateCards("As Ks Qs Js Ts");
  auto rank = EVALUATORS::HighPoker::ComputeRankingHigh(cards.data(), 5);
  return rank == EVALUATORS::HighPoker::FastRankingHigh5(cards.data()) ? 1 : 0;
}
