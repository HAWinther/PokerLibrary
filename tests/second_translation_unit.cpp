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
#include "CardCombos.h"
#include "StartingHands.h"
#include "CFR.h"
#include "CFRToyGames.h"
#include "RazzCFR.h"
#include "MCCFR.h"
#include "MCCFRToyGames.h"
#include "RazzMCCFR.h"
#include "RazzFullMCCFR.h"
#include "BestResponse.h"
#include "RazzSubgame.h"
#include "RazzSubgame6.h"
#include "RazzMulti.h"
#include "RazzMultiMCCFR.h"
#include "TestsCFR.h"

int second_translation_unit_check() {
  auto cards = CARDS::CreateCards("As Ks Qs Js Ts");
  auto rank = EVALUATORS::HighPoker::ComputeRankingHigh(cards.data(), 5);
  return rank == EVALUATORS::HighPoker::FastRankingHigh5(cards.data()) ? 1 : 0;
}

// Instantiates the templates (never called) so that every build checks they compile without warnings
void instantiate_templates() {
  using namespace EVALUATORS;
  GAMEPLAY::ComputeEquity<HighPoker::EvaluatorHighPoker, 2, 5>({"AsAh", "KsKh"});
  GAMEPLAY::ComputeEquityRanges<Omaha::EvaluatorOmahaHighLow, 4, 5>({"AA**", "KK**"});
  GAMEPLAY::ProbabillityOfGettingRank<HighPoker::EvaluatorHighPoker, 2, 5>("AsAh");
  GAMEPLAY::ProbabillityOfGettingRank<Badugi::EvaluatorBadugi, 4, 0>("As2h", "", 1000, 3,
      std::make_shared<STRATEGY::DrawingStrategyBadugiFiducial>());
  UTILS::find_best_hands_random<HighPoker::EvaluatorHighPoker, 2, 2, 5>();
  UTILS::find_best_hands_evolution<HighPoker::EvaluatorHighPoker, 2, 2, 5>();
  EQUITY::CalculateRangeEquity<DueceToSevenLowball::Evaluator27Lowball, 5, 0>({"*", "*"});
  EQUITY::CalculateEquity<A5Lowball::EvaluatorA5Lowball, 7, 0>(std::vector<std::string>{"As2h3d", ""});
}
