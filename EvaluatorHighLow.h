#ifndef EVALUATORHIGHLOW_HEADER
#define EVALUATORHIGHLOW_HEADER

#include <iomanip>
#include <iostream>
#include "Evaluator.h"
#include "EvaluatorHigh.h"
#include "EvaluatorA5Lowball.h"
#include "Evaluator27Lowball.h"
#include "EvaluatorOmaha.h"
#include "BitOPS.h"
#include "Card.h"

namespace EVALUATORS {
    
  namespace HighLow {

    // Fiducial template parameters are for Stud8
    // Archie66 would be (8,6)
    template<int QUALIFIER_RANK_LOW = 8, int QUALIFIER_PAIR_HIGH = 0>
      class EvaluatorHighA5Low : public Evaluator {
        public:
        
          std::string get_name() const override { return "[HighPoker+A5Lowball]"; }

          const int qualifier_pair_high = QUALIFIER_PAIR_HIGH;
          const int qualifier_rank_low = QUALIFIER_RANK_LOW;

          std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
            std::string low_eval, high_eval;
            if(h.hand_rank_low == RANKING_TYPE(-1)) 
              low_eval = "No qualifier for low";
            else 
              low_eval  = EVALUATORS::A5Lowball::HandEvaluationToStringA5Lowball(h.hand_rank_low);
            if(h.hand_rank_high == RANKING_TYPE(-1)) 
              high_eval = "No qualifier for high";
            else
              high_eval = EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_high);
            return {low_eval, high_eval};
          }

          // NB: If we have community cards then we assume the caller has placed them right behind the player cards
          // so that we don't have to do stuff
          HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards = nullptr, const int ncommunity_cards = 0) const override {
            HandRanking h;
            h.id = 0; 
            if(community_cards != nullptr)
              h.hand_rank_low = EVALUATORS::A5Lowball::ComputeRankingA5Lowball(cs, n + ncommunity_cards, qualifier_rank_low);
            else
              h.hand_rank_low = EVALUATORS::A5Lowball::ComputeRankingA5Lowball(cs, n, qualifier_rank_low);

            if(community_cards != nullptr)
              h.hand_rank_high = EVALUATORS::HighPoker::ComputeRankingHigh(cs, n + ncommunity_cards, true, true);
            else
              h.hand_rank_high = EVALUATORS::HighPoker::ComputeRankingHigh(cs, n, true, true);

            // Deal with qualifier for high
            if(qualifier_pair_high > 0) {
              // Take a copy and store it (in case no qualifiers are satisfied than best non-qualifying high hand wins)
              h.hand_rank_high_backup = h.hand_rank_high;
              RANKING_TYPE hrank = h.hand_rank_high;
              int rank = BitOPS::get_highest_set_bit_index(hrank);
              if(rank == EVALUATORS::HighPoker::HIGH_CARD) { 
                h.hand_rank_high = RANKING_TYPE(-1);
              } else if(rank == EVALUATORS::HighPoker::ONE_PAIR) {
                hrank &= ~(RANKING_TYPE(1) << rank);
                hrank >>= EVALUATORS::n_bits_per_block_ranking;
                int pair = BitOPS::get_highest_set_bit_index(hrank);
                if(pair < qualifier_pair_high - 1) {
                  h.hand_rank_high = RANKING_TYPE(-1);
                }
              }
            }
            return h;
          }

          std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
            return {EVALUATORS::A5Lowball::HandRankingA5Labels, EVALUATORS::HighPoker::HandRankingHighLabels}; 
          };
          std::pair<int,int> get_lowest_scoring_class() const override { 
            return {EVALUATORS::A5Lowball::LOW_CARD, EVALUATORS::HighPoker::HIGH_CARD}; 
          }

          bool has_low(const HandRanking & h) const override { return h.hand_rank_low != RANKING_TYPE(-1); };
          bool has_high(const HandRanking & h) const override { return h.hand_rank_high != RANKING_TYPE(-1); };
          bool low_game() const override { return true; }
          bool high_game() const override { return true; }
      };
    
      class EvaluatorDramaha27 : public Evaluator {
        public:
        
          std::string get_name() const override { return "[Omaha+27Lowball]"; }

          std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
            std::string low_eval, high_eval;
            low_eval  = EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_low);
            high_eval = EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_high);
            return {low_eval, high_eval};
          }

          // NB: If we have community cards then we assume the caller has placed them right behind the player cards
          // so that we don't have to do stuff
          HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards = nullptr, const int ncommunity_cards = 0) const override {
            HandRanking h;
            h.id = 0; 
            h.hand_rank_low = EVALUATORS::DueceToSevenLowball::ComputeRanking27Lowball(cs, n);
            h.hand_rank_high = EVALUATORS::Omaha::ComputeRankingOmaha(cs, n, community_cards, ncommunity_cards);
            return h;
          }

          std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
            return {EVALUATORS::HighPoker::HandRankingHighLabels, EVALUATORS::HighPoker::HandRankingHighLabels}; 
          };
          std::pair<int,int> get_lowest_scoring_class() const override { 
            return {EVALUATORS::HighPoker::HIGH_CARD, EVALUATORS::HighPoker::HIGH_CARD}; 
          }

          bool has_low(const HandRanking & h) const override { return true; };
          bool has_high(const HandRanking & h) const override { return true; };
          bool low_game() const override { return true; }
          bool high_game() const override { return true; }
      };
  }
}

namespace TESTS {

  using namespace CARDS;
  using namespace EVALUATORS::HighLow;
  using EvaluatorArchie66 = EVALUATORS::HighLow::EvaluatorHighA5Low<8,6>;

  namespace HighLow {

    inline void TestEvaluatorArchie66() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running evaluator Archie66 tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string result_str_low, std::string result_str_high) {
        std::vector<Card> cs = CreateCards(cards_str);

        EvaluatorArchie66 e;
        auto h = e.compute_hand_ranking(cs.data(), cs.size());
        auto h_low = h.hand_rank_low;
        auto h_high = h.hand_rank_high;
        auto h_str = e.HandEvaluationToString(h);

        std::cout << "EvaluatorArchie test Cards [" << cards_str << "]\n";
        std::cout << "Got evaluation_low  " << std::setw(20) << h_low << " " << BitOPS::to_bit_string(h_low) << "\n";
        std::cout << "Got evaluation_high " << std::setw(20) << h_high << " " << BitOPS::to_bit_string(h_high) << "\n";
        std::cout << "Low:  " << h_str.first << std::endl;
        std::cout << "High: " << h_str.second << std::endl;
        if(BitOPS::to_bit_string(h_low) != result_str_low or BitOPS::to_bit_string(h_high) != result_str_high) {
          std::cout << "Error got " << BitOPS::to_bit_string(h_low) << "\n";
          std::cout << "Expected  " << result_str_low << std::endl;
          std::cout << "Error got " << BitOPS::to_bit_string(h_high) << "\n";
          std::cout << "Expected  " << result_str_high << std::endl;
          throw std::runtime_error("Test Failed: TestEvaluatorArchie66");
        }
        std::cout << "\n";
      };

      test_case("As 2s 3s 5d 5s", 
          "1111111111111111111111111111111111111111111111111111111111111111",
          "1111111111111111111111111111111111111111111111111111111111111111"); 
      test_case("As 2s 3s 6d 6s", 
          "1111111111111111111111111111111111111111111111111111111111111111",
          "0000000000000000000000000000001000000000001000000010000000000110"); 
      test_case("As 2s 3s 4d 6s", 
          "0000000000000000000000000000000100000000000000000000000000101111",
          "1111111111111111111111111111111111111111111111111111111111111111"); 
      test_case("As 2s 3s 4d 5s", 
          "0000000000000000000000000000000100000000000000000000000000011111",
          "0000000000000000000000000001000000000000000000000000000000011111"); 
      test_case("4s 5s 6s 7d 8s", 
          "0000000000000000000000000000000100000000000000000000000011111000", 
          "0000000000000000000000000001000000000000000000000000000011111000"); 
      test_case("5s 6s 7s 8d 9s", 
          "1111111111111111111111111111111111111111111111111111111111111111", 
          "0000000000000000000000000001000000000000000000000000000111110000");
    }

  }
}
#endif
