#ifndef EVALUATORA5LOWBALL_HEADER
#define EVALUATORA5LOWBALL_HEADER
#include <array>
#include <cstdint>
#include <iostream>
#include <cassert>

#include <iomanip>
#include <iostream>
#include "Evaluator.h"
#include "BitOPS.h"
#include "Card.h"

namespace EVALUATORS {
    
  namespace A5Lowball {

    enum HandRankingA5 {
      LOW_CARD = 2*n_bits_per_block_ranking, ONE_PAIR, TWO_PAIR, TRIPS, FULL_HOUSE, QUADS
    };
    inline std::vector<std::string> HandRankingA5Labels {
      "LOW_CARD",
        "ONE_PAIR",
        "TWO_PAIR",
        "TRIPS",
        "FULL_HOUSE",
        "QUADS"
    };

    inline RANKING_TYPE ComputeRankingA5Lowball(const Card *cs, int n, int qualifier = Card::NRANKS+1) {
      RANKING_TYPE hand_ranking = 0;
      RANKING_TYPE hand_ranking_no_qualifier = -1;

      // Fetch the ranks
      auto rank_bits = combine_rank_bits(cs, n); 
      
      // If we have a qualifier for the low then we simply mask out all higher cards
      // and if we don't have 5 left then we don't have a hand and can return
      if(qualifier < Card::NRANKS) {
        // Make the qualifier mask
        CARD_TYPE mask = 0;
        for(int i = 0, n = 1; i < qualifier; i++, n *= 2) 
          mask |= n;
        rank_bits &= mask;
        if(BitOPS::count_set_bits(rank_bits) < NCARDS_PER_HAND) return hand_ranking_no_qualifier;
      }

      // No cards missing so just extract ranking
      if(BitOPS::count_set_bits(rank_bits) >= NCARDS_PER_HAND) {
        CARD_TYPE result = 0;
        for(int i = 0; i < NCARDS_PER_HAND; i++) {
          result += BitOPS::remove_lowest_set_bit_and_return_value(rank_bits);
        }
        // Set hand ranking to LOW_CARD and kickers will be in result
        hand_ranking = (RANKING_TYPE(1) << LOW_CARD) | result;
        return hand_ranking;
      }

      // Find duplicated cards
      auto d = LocateDuplicatedCards(cs, n, false);
      auto unpaired = GetUnpaired(d), pairs = GetPairs(d), trips = GetTrips(d), quads = GetQuads(d);

      // Deal with a 5 card hand first
      if(n == 5) {
        if(quads > 0) {
          hand_ranking = (RANKING_TYPE(1) << QUADS) | (quads << n_bits_per_block_ranking) | unpaired;
          return hand_ranking;
        }
        if(trips > 0 and pairs > 0) {
          hand_ranking = (RANKING_TYPE(1) << FULL_HOUSE) | (RANKING_TYPE(trips) << n_bits_per_block_ranking) | pairs;
          return hand_ranking;
        }
        if(trips > 0) {
          hand_ranking = (RANKING_TYPE(1) << TRIPS) | (trips << n_bits_per_block_ranking) | unpaired;
          return hand_ranking;
        }
        if(BitOPS::count_set_bits(pairs) > 1) {
          hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (pairs << n_bits_per_block_ranking) | unpaired;
          return hand_ranking;
        }
        hand_ranking = (RANKING_TYPE(1) << ONE_PAIR) | (pairs << n_bits_per_block_ranking) | unpaired;
        return hand_ranking;
      }

      // One card missing
      if(BitOPS::count_set_bits(rank_bits) == NCARDS_PER_HAND-1) {
        CARD_TYPE g = pairs | trips | quads;
        auto lowest_paired_rank = BitOPS::remove_lowest_set_bit_and_return_value(g);
        unpaired |= g;
        assert(BitOPS::count_set_bits(unpaired) == 3);
        // Set hand ranking to ONE_PAIR, set pair and kickers will be in result
        hand_ranking = (RANKING_TYPE(1) << ONE_PAIR) | (lowest_paired_rank << n_bits_per_block_ranking) | unpaired;
        return hand_ranking;
      }

      // Two cards missing 
      if(BitOPS::count_set_bits(rank_bits) == NCARDS_PER_HAND-2) {
        if(n == 6) {
          // Deal with quads 222234 -> 22234 TRIPS
          if(quads > 0) {
            hand_ranking = (RANKING_TYPE(1) << TRIPS) | (quads << n_bits_per_block_ranking) | unpaired;
            return hand_ranking;
          }
          // Trips 222334 (222345 is dealth with above)
          if(BitOPS::count_set_bits(trips) == 1) {
            assert(BitOPS::count_set_bits(pairs) > 0);
            pairs |= trips;
            hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (pairs << n_bits_per_block_ranking) | unpaired;
            return hand_ranking;
          }
          // Deal with 3 pair 223344 (two pair 223345 is already dealth with above)
          if(BitOPS::count_set_bits(pairs) == 3){
            // Remove highest bit in pairs
            auto index = BitOPS::get_highest_set_bit_index(pairs);
            pairs &= ~(1 << index);
            hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (pairs << n_bits_per_block_ranking) | (1 << index);
            return hand_ranking;
          }
          // One pair 223456 is already dealt with above
        }

        // Here we have 234 XXXX where XXXX can be 2223, 2233 or 2234 so TwoPair
        // Merge trips, pairs and quads and extract lowest two pair
        if(n == 7) {
          pairs |= trips | quads;
          CARD_TYPE lowest_pairs = BitOPS::extract_and_remove_n_lowest_bits(pairs, 2);
          hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (lowest_pairs << n_bits_per_block_ranking) | (pairs | unpaired);
          return hand_ranking;
        }
      }

      // Three cards missing
      if(BitOPS::count_set_bits(rank_bits) == NCARDS_PER_HAND-3) {
        // 222233 or 222333 for 6 cards. Merge quads and trips and extract lowest trips. Then extract pair
        if(n == 6) {
          trips |= quads;
          CARD_TYPE lowest_trips = BitOPS::extract_and_remove_n_lowest_bits(trips, 1);
          pairs |= trips;
          hand_ranking = (RANKING_TYPE(1) << FULL_HOUSE) | (lowest_trips << n_bits_per_block_ranking) | pairs;
          return hand_ranking;
        }

        // This is quads+trips
        if(n == 7) {
          trips |= quads;
          CARD_TYPE lowest_trips = BitOPS::extract_and_remove_n_lowest_bits(trips, 1);
          hand_ranking = (RANKING_TYPE(1) << FULL_HOUSE) | (lowest_trips << n_bits_per_block_ranking) | trips;
          return hand_ranking;
        }
      }

      assert(false);
      return 0;
    }

    inline std::string HandEvaluationToStringA5Lowball(RANKING_TYPE ranking) {
      RANKING_TYPE block_mask = (1 << (n_bits_per_block_ranking)) - 1;
      RANKING_TYPE lowest_bits = ranking & block_mask;
      RANKING_TYPE middle_bits = (ranking & (block_mask << n_bits_per_block_ranking)) >> n_bits_per_block_ranking;;
      
      std::string s;
      switch(BitOPS::get_highest_set_bit_index(ranking)) {
        case QUADS: 
          {
            CARD_TYPE quads  = middle_bits;
            CARD_TYPE kicker = lowest_bits;
            s = "Four of a Kind (" + FromCardBitsToCardString(quads) + "s) with (" + FromCardBitsToCardString(kicker) + ") kicker";
            break;
          }
        case FULL_HOUSE: 
          {
            CARD_TYPE trips = middle_bits;
            CARD_TYPE pair  = lowest_bits;
            s = "Full House (" + FromCardBitsToCardString(trips) + "s) full of (" + FromCardBitsToCardString(pair) + "s)";
            break;
          }
        case TRIPS: 
          {
            CARD_TYPE trips = middle_bits;
            CARD_TYPE kickers = lowest_bits;
            s = "Three of a Kind of (" + FromCardBitsToCardString(trips) + "s) with (" + FromCardBitsToCardString(kickers) + ") kickers";
            break;
          }
        case TWO_PAIR:
          {
            CARD_TYPE pairs  = middle_bits;
            CARD_TYPE kicker = lowest_bits;
            s = "Two Pair (" + FromCardBitsToCardString(pairs) + ") with (" + FromCardBitsToCardString(kicker) + ") kicker";
            break;
          }
        case ONE_PAIR:
          {
            CARD_TYPE pair    = middle_bits;
            CARD_TYPE kickers = lowest_bits;
            s = "Pair of (" + FromCardBitsToCardString(pair) + "s) with (" + FromCardBitsToCardString(kickers) + ") kickers";
            break;
          }
        case LOW_CARD:
          {
            CARD_TYPE kickers = lowest_bits;
            s = "Low cards (" + FromCardBitsToCardString(kickers) + ")";
            break;
          }
        default: 
          {
            throw std::runtime_error("Evaluator::Not a valid scoring!");
            break;
          }
      }
      return s;
    }

    class EvaluatorA5Lowball : public Evaluator {
      public:
        
        std::string get_name() const override { return "[A5Lowball]"; }
      
        // Are suits relevant for high or low
        virtual bool suits_are_relevant() const override { return false; }
        
        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {HandEvaluationToStringA5Lowball(h.hand_rank_low), ""};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * /*community_cards*/ = nullptr, const int /*ncommunity_cards*/ = 0) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = ComputeRankingA5Lowball(cs, n);
          h.hand_rank_high = 0;
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { return {HandRankingA5Labels,{}}; };
        std::pair<int,int> get_lowest_scoring_class() const override { return {LOW_CARD, 0}; }

        bool has_low(const HandRanking & /*h*/) const override { return true; };
        bool has_high(const HandRanking & /*h*/) const override { return false; };
        bool low_game() const override { return true; }
        bool high_game() const override { return false; }
    };
  }
}

namespace TESTS {
    
  using namespace CARDS;
  using namespace EVALUATORS::A5Lowball;

  namespace A5Lowball {

    inline void TestA5Evaluator() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running A5 lowball evaluator tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string result_str) {
        std::vector<Card> cs = CreateCards(cards_str);
        auto f = ComputeRankingA5Lowball(cs.data(),cs.size());
        std::cout << "EvaluatorA5 test Cards: [" << cards_str << "]\n";
        std::cout << "Got: " << std::setw(20) << f << " Bits: " << BitOPS::to_bit_string(f) << "\n";
       
        if( result_str != "" and BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestA5Evaluator");
        } 
        std::cout << HandEvaluationToStringA5Lowball(f) << std::endl;
        std::cout << "\n";
      };

      test_case("As 2c 3d 4h 5s", 
          "0000000000000000000000000000000100000000000000000000000000011111");
      test_case("As 2c 3d 4h 6s", 
          "0000000000000000000000000000000100000000000000000000000000101111");
      test_case("2s 3c 7d 8h Qs", 
          "0000000000000000000000000000000100000000000000000000100011000110");
      test_case("2s 3c 4d 5h Ks", 
          "0000000000000000000000000000000100000000000000000001000000011110");
      test_case("3s 3c 4d 5h 7s", 
          "0000000000000000000000000000001000000000000001000000000001011000");
      test_case("6s 6c 4d 5h 7s", 
          "0000000000000000000000000000001000000000001000000000000001011000");
      test_case("6s 6c 5d 5h 7s", 
          "0000000000000000000000000000010000000000001100000000000001000000");
      test_case("As Ac Ad 5h 7s",
          "0000000000000000000000000000100000000000000000010000000001010000");
      test_case("6s 6c 6d 5h 7s", 
          "0000000000000000000000000000100000000000001000000000000001010000");
      test_case("6s 6c 6d 5h 5s", 
          "0000000000000000000000000001000000000000001000000000000000010000");
      test_case("8s 8c 8d 8h 5s", 
          "0000000000000000000000000010000000000000100000000000000000010000");
      test_case("8s 8c 8d 8h 6s",
          "0000000000000000000000000010000000000000100000000000000000100000");

      test_case("As 2c 3d 4h 6s 6h", 
          "0000000000000000000000000000000100000000000000000000000000101111");
      test_case("As 2c 4d 6c 6s 6h", 
          "0000000000000000000000000000001000000000001000000000000000001011");
      test_case("As 4c 4d 6c 6s 6h",
          "0000000000000000000000000000010000000000001010000000000000000001");
      test_case("4s 4c 4d 6c 6s 6h", 
          "0000000000000000000000000001000000000000000010000000000000100000");
      test_case("4s 4c 4d 4h 6s 6h",
          "0000000000000000000000000001000000000000000010000000000000100000");
      test_case("4s 4c 6d 6c 6s 6h",
          "0000000000000000000000000001000000000000001000000000000000001000");

      test_case("As 2c 3d 4h 5s 6h 7c", 
          "0000000000000000000000000000000100000000000000000000000000011111");
      test_case("As Ac 3d 3h 5s 6h 7c", 
          "0000000000000000000000000000000100000000000000000000000001110101");
      test_case("As Ac 3d 3h 5s 5h 7c",
          "0000000000000000000000000000001000000000000000010000000001010100");
      test_case("As Ac 3d 3h 5s 5h 5c",
          "0000000000000000000000000000010000000000000001010000000000010000");
      test_case("As Ac 3d 5h 5s 5h 5c",
          "0000000000000000000000000000010000000000000100010000000000000100");
      test_case("As Ac Ad 5h 5s 5h 5c",
          "0000000000000000000000000001000000000000000000010000000000010000");

    }
  }
}

#endif
