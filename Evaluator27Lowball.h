#ifndef EVALUATOR27LOWBALL_HEADER
#define EVALUATOR27LOWBALL_HEADER
#include <array>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <cassert>

#include "Evaluator.h"
#include "EvaluatorHigh.h"
#include "BitOPS.h"
#include "Card.h"

namespace EVALUATORS {
    
  namespace DueceToSevenLowball {

    // It's the same rankings as for normal high poker
    using enum EVALUATORS::HighPoker::HandRankingHigh;

    // 2-7 lowball: the best (= lowest) 5-card hand, where aces are high only and straights/flushes count against you.
    // For n > 5 cards (e.g. 7-card 2-7 stud or Dramaha-style use) we take the lowest of all 5-card subsets.
    // (The previous hand-optimised path for n > 5 could build a flush, e.g. 7s6s5s4s2s from Kc5s9h7s4s6s2s.)
    inline RANKING_TYPE ComputeRanking27Lowball(const Card *cs, int n) {
      const bool ace_low = false;
      assert(n >= NCARDS_PER_HAND and n <= 9);
      const auto & T = EVALUATORS::HighPoker::GetHighTables(ace_low);
      if(n == NCARDS_PER_HAND)
        return EVALUATORS::HighPoker::FastRankingHigh5(cs, ace_low);
      // Without 5 cards of one suit no flush can be made: the best low only depends on the rank counts
      if(n <= EVALUATORS::HighPoker::HighTables::MAXK) {
        EVALUATORS::HighPoker::HandShape shape(cs, n);
        if(shape.flush_ranks() == 0)
          return T.values[T.low27[n][GetRankCountHash().hash(shape.counts, n)]];
      }
      // Otherwise: the lowest of all 5-card subsets
      RANKING_TYPE best = RANKING_TYPE(-1);
      ForEachCardSubset(cs, n, NCARDS_PER_HAND, [&](const Card *five) {
        best = std::min(best, EVALUATORS::HighPoker::FastRankingHigh5(five, ace_low));
      });
      return best;
    }

    class Evaluator27Lowball : public Evaluator {
      public:
        
        std::string get_name() const override { return "[27Lowball]"; }
   
        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_low), ""};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * /*community_cards*/ = nullptr, const int /*ncommunity_cards*/ = 0) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = ComputeRanking27Lowball(cs, n);
          h.hand_rank_high = 0;
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
          return {EVALUATORS::HighPoker::HandRankingHighLabels,{}}; 
        }
        std::pair<int,int> get_lowest_scoring_class() const override { 
          return {EVALUATORS::HighPoker::HIGH_CARD, 0}; 
        }

        bool has_low(const HandRanking & /*h*/) const override { return true; };
        bool has_high(const HandRanking & /*h*/) const override { return false; };
        bool low_game() const override { return true; }
        bool high_game() const override { return false; }
    };

  }
}

namespace TESTS {
    
  using namespace CARDS;
  using namespace EVALUATORS::DueceToSevenLowball;

  namespace DueceToSevenLowball {

    inline void Test27Evaluator() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running 2-7 evaluator tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string result_str) {
        std::vector<Card> cs = CreateCards(cards_str);
        auto f = ComputeRanking27Lowball(cs.data(), cs.size());
        std::cout << "27 Evaluator Cards [" << cards_str << "]\n";
        std::cout << "Got: " << std::setw(20) << f << " Bits: " << BitOPS::to_bit_string(f) << "\n";
        if( result_str != "" and BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestsDeuceSevenEvaluator");
        }
        std::cout << EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(f) << std::endl;
        std::cout << "\n";
      };

      // 5card - str8 flush
      test_case("2s 3s 4s 5s 6s", 
          "0000000000000000000000010000000000000000000000000000000000111110");
      // 5card - quads
      test_case("2s 2c 2d 2h 6c", 
          "0000000000000000000000001000000000000000000000100000000000100000");
      // 5card - full house
      test_case("2s 2c 2d 3h 3c",
          "0000000000000000000000000100000000000000000000100000000000000100");
      // 5card - flush
      test_case("2s 3s 4s 5s 7s",
          "0000000000000000000000000010000000000000000000000000000001011110");
      // 5card - straight
      test_case("2s 3s 4s 5s 6c", 
          "0000000000000000000000000001000000000000000000000000000000111110");
      // 5card - trips
      test_case("2s 2c 2d 3h 4c",
          "0000000000000000000000000000100000000000000000100000000000001100");
      // 5card - two pair
      test_case("2s 2c 3d 3h 4c", 
          "0000000000000000000000000000010000000000000001100000000000001000");
      // 5card - one pair
      test_case("2s 2c 4d 5h 6c", 
          "0000000000000000000000000000001000000000000000100000000000111000");
      // 5card - low card
      test_case("2s 3c 4d 5h 7c", 
          "0000000000000000000000000000000100000000000000000000000001011110");

      // 6cards - full house
      test_case("2s 2c 2h 2d 3s 3d", 
          "0000000000000000000000000100000000000000000000100000000000000100");
      // 6cards - full house
      test_case("2s 2c 2h 3c 3s 3d", 
          "0000000000000000000000000100000000000000000000100000000000000100");
      // 6cards - flush
      test_case("2s 3s 4s 5s 6s 7s", 
          "0000000000000000000000000010000000000000000000000000000001011110");
      // 6cards - trips
      test_case("2s 2c 2h 2d 3s 4d", 
          "0000000000000000000000000000100000000000000000100000000000001100");
      // 6cards - two pair
      test_case("2s 2c 2h 3c 3s 4d", 
          "0000000000000000000000000000010000000000000001100000000000001000");
      // 6cards - one pair (but straight if done wrong)
      test_case("2s 3c 4h 4c 5s 6d", 
          "0000000000000000000000000000001000000000000010000000000000010110");
      // 6cards - low with A
      test_case("As Ac 4h 5c 6s 7d", 
          "0000000000000000000000000000000100000000000000000010000001111000");
      // 6cards - nuts (but straight if done wrong)
      test_case("2s 3c 4h 5c 6s 7d", 
          "0000000000000000000000000000000100000000000000000000000001011110");

      // 7cards - full house
      test_case("2s 2c 2h 2d 3s 3d 3h", 
          "0000000000000000000000000100000000000000000000100000000000000100");
      // 7cards - flush
      test_case("2s 3s 4s 5s 6s 7s 8s", 
          "0000000000000000000000000010000000000000000000000000000001011110");
      // 7cards - two pair
      test_case("2s 2c 2h 2d 3s 3d 5h", 
          "0000000000000000000000000000010000000000000001100000000000010000");
      // 7cards - pair
      test_case("2s 2c 3h 3d 4s 5d 5h", 
          "0000000000000000000000000000001000000000000000100000000000011100");
      // 7cards - low
      test_case("2s 2c 2h 3d 4s 5d 7h", 
          "0000000000000000000000000000000100000000000000000000000001011110");
      // 7cards - low
      test_case("2s 2c 3h 3d 4s 5d 7h", 
          "0000000000000000000000000000000100000000000000000000000001011110");
      // 7cards - low
      test_case("2s 3c 4h 5d 6s 7d 7h", 
          "0000000000000000000000000000000100000000000000000000000001011110");
      // 7cards - low
      test_case("2s 3s 4s 5s 6s 7s 7h", 
          "0000000000000000000000000000000100000000000000000000000001011110");
    }
  }
}

#endif
