#ifndef EVALUATORBADUGI_HEADER
#define EVALUATORBADUGI_HEADER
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
    
  namespace Badugi {

    enum HandRankingBadugi {
      BADUGI = n_bits_per_block_ranking,
      THREE_DUGI,
      TWO_DUGI,
      ONE_DUGI
    };

    inline std::vector<std::string> HandRankingBadugiLabels {
      "BADUGI",
        "3-DUGI",
        "2-DUGI",
        "1-DUGI"
    };

    //===============================================================================
    // Locate badugis for 4 or 5 card hands
    //===============================================================================
    inline CARD_TYPE FindBadugi(const Card * cs, int n, bool ace_high = false) {
      assert(n == 4 or n == 5);

      // Fetch the ranks for each suit
      auto rank_bits = combine_rank_bits_per_suit(cs, n);
      CARD_TYPE all_ranks = 0;
      for(int i = 0; i < Card::NSUITS; i++) {
        if(ace_high and rank_bits[i] % 2 == 1) shift_ace_to_high(rank_bits[i]); 
        all_ranks |= rank_bits[i];
      }
      const int n_distinct_ranks = BitOPS::count_set_bits(all_ranks);

      // We don't need to do selecting the cards for these simple cases
      // 4cards: 2233 (2-dugi), 2223 (2-dugi), 2222 (1-dugi)
      // 5cards: 22223 (2-dugi), 22233 (2-dugi)
      if(n_distinct_ranks <= 2) return all_ranks;

      // Count how many of each suit
      std::array<int,Card::NSUITS> suit_count{0};
      for(int i = 0; i < Card::NSUITS; i++) 
        suit_count[i] = BitOPS::count_set_bits(rank_bits[i]);

      // For storing the cards we select for our badugi
      CARD_TYPE selected_ranks = 0;

      // Iteratively remove single suited cards until we are left with the cases
      // [4,0,0,0], [3,0,0,0], [2,0,0,0] or [2,2,0,0] for 4 cards
      // or [5,0,0,0], [4,0,0,0], [3,0,0,0], [2,0,0,0] or [3,2,0,0,0] for 5 cards
      // NB: with 6 cards we will also have (2,2,2,0), (3,3,0,0) which is not covered by the current implementation
      while(true) {
        bool modified = false;
        for(int i = 0; i < Card::NSUITS; i++) {
          if(suit_count[i] == 1) {
            auto cur_rank_bits = rank_bits[i];
            // If the same rank has already been selected then we have already zeroed it out
            // so we don't have to check this
            selected_ranks |= cur_rank_bits;
            // Remove rank from all suit classes
            for(int j = 0; j < Card::NSUITS; j++) {
              rank_bits[j] &= ~cur_rank_bits;
              suit_count[j] = BitOPS::count_set_bits(rank_bits[j]);
            }
            modified = true;
          }
        }
        if(not modified) break;
      }

      // Count the number of suit-classes with cards left and their indices
      int nleft = 0;
      std::array<int, Card::NSUITS> indleft;
      for(int i = 0; i < Card::NSUITS; i++) {
        if(suit_count[i] > 0) indleft[nleft++] = i;
      }

      // If no cards left then return
      if(nleft == 0) return selected_ranks;

      // Deal with [4,0,0,0], [3,0,0,0], [2,0,0,0] or [5,0,0,0], [4,0,0,0], [3,0,0,0], [2,0,0,0]
      if(nleft == 1) {
        CARD_TYPE lowest_rank_bit = (1 << BitOPS::get_lowest_set_bit_index(rank_bits[indleft[0]]));
        return selected_ranks | lowest_rank_bit;
      }

      // The nleft = 2 cases for 4 and 5 cards
      // Deal with [2,2,0,0] or [3,2,0,0,0]
      // Extract the lowest bits in each class and if its the same extract the next lowest bits
      int i1 = indleft[0], i2 = indleft[1];
      int rank_index1 = BitOPS::get_lowest_set_bit_index(rank_bits[i1]);
      int rank_index2 = BitOPS::get_lowest_set_bit_index(rank_bits[i2]);
      if(rank_index1 != rank_index2) return selected_ranks | (1 << rank_index1) | (1 << rank_index2);

      // If the ranks are equal then we zero it our and look at next lowest ranks
      CARD_TYPE lowest_rank_bit = (1 << rank_index1);
      rank_bits[i1] &= ~lowest_rank_bit, rank_bits[i2] &= ~lowest_rank_bit;
      int rank_index11 = BitOPS::get_lowest_set_bit_index(rank_bits[i1]);
      int rank_index22 = BitOPS::get_lowest_set_bit_index(rank_bits[i2]);
      CARD_TYPE next_lowest_rank_bit1 = (1 << rank_index11), next_lowest_rank_bit2 = (1 << rank_index22);
      return selected_ranks | lowest_rank_bit | std::min(next_lowest_rank_bit1, next_lowest_rank_bit2);
    }

    inline RANKING_TYPE ComputeRankingBadugi(const Card *cs, int n, bool ace_high) {
      auto result = FindBadugi(cs, n, ace_high);
      int count = BitOPS::count_set_bits(result);
      assert(count >= 1 and count <= 4);
      return ( RANKING_TYPE(1) << (n_bits_per_block_ranking + (4-count)) ) | RANKING_TYPE(result);
    }

    inline std::string HandEvaluationToStringBadugi(RANKING_TYPE ranking) {
      RANKING_TYPE block_mask = (1 << (n_bits_per_block_ranking)) - 1;
      CARD_TYPE ranks = ranking & block_mask;
      int ncards = BitOPS::count_set_bits(ranks);
      std::string s;
      switch(ncards) {
        case 4:
          {
            s += "Badugi (" + FromCardBitsToCardString(ranks) + ")";
            break;
          }
        case 3:
          {
            s += "3-dugi (" + FromCardBitsToCardString(ranks) + ")";
            break;
          }
        case 2:
          {
            s += "2-dugi (" + FromCardBitsToCardString(ranks) + ")";
            break;
          }
        case 1:
          {
            s += "1-dugi (" + FromCardBitsToCardString(ranks) + ")";
            break;
          }
        default:
          throw std::runtime_error("Impossible badugi ranking");
      }
      return s;
    }

    class EvaluatorBadugi : public Evaluator {
      public:
      
        std::string get_name() const override { return "[Badugi]"; }

        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {HandEvaluationToStringBadugi(h.hand_rank_low), ""};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * /*community_cards*/ = nullptr, const int /*ncommunity_cards*/ = 0) const override {
          HandRanking h;
          h.id = 0;
          h.hand_rank_low = ComputeRankingBadugi(cs, n, false);
          h.hand_rank_high = 0;
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { return {HandRankingBadugiLabels,{}}; };
        std::pair<int,int> get_lowest_scoring_class() const override { return {BADUGI, 0}; }

        bool has_low(const HandRanking & /*h*/) const override { return true; };
        bool has_high(const HandRanking & /*h*/) const override { return false; };
        bool low_game() const override { return true; }
        bool high_game() const override { return false; }
    };

  }
}

namespace TESTS {
  
  using namespace CARDS;
  using namespace EVALUATORS::Badugi;

  namespace Badugi {

    inline void TestBadugiEvaluator() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running badugi tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string result_str, bool ace_high = false) {
        std::vector<Card> cs = CreateCards(cards_str);
        auto f = ComputeRankingBadugi(cs.data(), cs.size(), ace_high);
        std::cout << "Badugi test Cards [" << cards_str << "]\n";
        if(BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestBadugi");
        }
        std::cout << HandEvaluationToStringBadugi(f) << std::endl;
        std::cout << "\n";
      };

      // 4 distinct ranks - 1 suit
      test_case("Ac 2c 3c 4c",
          "0000000000000000000000000000000000000000000010000000000000000001");
      // 4 distinct ranks - 2 suit
      test_case("Ac 2c 3h 4h", 
          "0000000000000000000000000000000000000000000001000000000000000101");
      test_case("Ac 2c 3c 4h",
          "0000000000000000000000000000000000000000000001000000000000001001");
      // 4 distinct ranks - 3 suit
      test_case("Ac 2c 3h 4d", 
          "0000000000000000000000000000000000000000000000100000000000001101");
      test_case("Ac 2h 3h 4d", 
          "0000000000000000000000000000000000000000000000100000000000001011");
      // 3 distinct ranks - 3 suits
      test_case("Ac 2d 3c 3h",
          "0000000000000000000000000000000000000000000000100000000000000111");
      test_case("Ac 2d 2c 3h",
          "0000000000000000000000000000000000000000000000100000000000000111");
      test_case("Ac Ad 2c 3h",
          "0000000000000000000000000000000000000000000000100000000000000111");
      test_case("Ad Ac 2c 3h",
          "0000000000000000000000000000000000000000000000100000000000000111");
      // 3 distinct ranks - 2 suits
      test_case("Ac 2c 3c 3h", 
          "0000000000000000000000000000000000000000000001000000000000000101");
      test_case("Ac 2c 2h 3h", 
          "0000000000000000000000000000000000000000000001000000000000000011");
      test_case("Ac Ah 2h 3h", 
          "0000000000000000000000000000000000000000000001000000000000000011");
      test_case("Ac Ah 2h 3c",
          "0000000000000000000000000000000000000000000001000000000000000011");
      test_case("Ac Ah 2h 3h", 
          "0000000000000000000000000000000000000000000001000000000000000011");

      // Test 1 - Badugi
      test_case("Ac 2s 3d 4h", 
          "0000000000000000000000000000000000000000000000010000000000001111");
      // Test 2 - 3-card badugi
      test_case("Ac 2s 3d Ah", 
          "0000000000000000000000000000000000000000000000100000000000000111");
      // Test 3 - 2-card badugi
      test_case("Ac 2s As 2c", 
          "0000000000000000000000000000000000000000000001000000000000000011");
      // Test 5 - High Badugi
      test_case("5c 9s Qd Jh", 
          "0000000000000000000000000000000000000000000000010000110100010000");
      // Test 6 - One card (quads)
      test_case("Ac As Ad Ah", 
          "0000000000000000000000000000000000000000000010000000000000000001");  
      // Test 6 - One card (quads)
      test_case("2c 2s 2d 2h", 
          "0000000000000000000000000000000000000000000010000000000000000010");  

      // Test 1 - Badugi
      test_case("Ac 2s 3d 4h 2d",
          "0000000000000000000000000000000000000000000000010000000000001111");
      // Test 2 - Two-card (quads)
      test_case("Ac As Ad Ah 2d", 
          "0000000000000000000000000000000000000000000001000000000000000011");
      // Test 3 - Three-card 
      test_case("Ac 2s 2d 3d 4s", 
          "0000000000000000000000000000000000000000000000100000000000000111");
      // Test 4 - Badugi
      test_case("Kc Qs Td 6h Ac", 
          "0000000000000000000000000000000000000000000000010000101000100001");  
      // Test 5 - Two-card
      test_case("Ac 5c 7c Ah 7h", 
          "0000000000000000000000000000000000000000000001000000000000010001");

      // Test 6 - Ace as high card
      test_case("Ac 5c 7c Ah 7h", 
          "0000000000000000000000000000000000000000000001000000000001010000", true);
      test_case("Ac 2s 3d 4h 2d", 
          "0000000000000000000000000000000000000000000000010010000000001110", true);
      test_case("Ac 2s 3d Ah", 
          "0000000000000000000000000000000000000000000000100010000000000110", true);
      test_case("Ac 2c 3c 3h", 
          "0000000000000000000000000000000000000000000001000000000000000110", true);
    }

  }
}

#endif
