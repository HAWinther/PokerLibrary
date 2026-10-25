#ifndef EVALUATOROMAHA_HEADER
#define EVALUATOROMAHA_HEADER
#include <array>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <cassert>

#include "Evaluator.h"
#include "EvaluatorHigh.h"
#include "EvaluatorA5Lowball.h"
#include "BitOPS.h"
#include "Card.h"

namespace EVALUATORS {

  namespace Omaha {

    // For omaha high it's the same rankings as for normal high poker
    // and for omaha low we fetch the A5 rankings
    using enum EVALUATORS::HighPoker::HandRankingHigh;
    
    inline CARD_TYPE LocateStraightOmaha(const Card *cs, int n, const Card *cs_community, int n_community, bool ace_is_high = true, bool ace_is_low = true) {
      static_assert(NCARDS_PER_HAND == 5);
      CARD_TYPE rank_bits_hole = combine_rank_bits(cs,n);
      CARD_TYPE rank_bits_board = combine_rank_bits(cs_community,n_community);

      // Deal with the cases of A2345 and TJQKA being allowed straights
      rank_bits_hole += not (rank_bits_hole % 2 == 1) ? 0 : ( (1 << (Card::NRANKS)) * ace_is_high - 1 * (1-ace_is_low) ) ;
      rank_bits_board += not (rank_bits_board % 2 == 1) ? 0 : ( (1 << (Card::NRANKS)) * ace_is_high - 1 * (1-ace_is_low) ) ;

      // Make the masks for A2345 and TJQKA
      const CARD_TYPE mask_ace_to_five = (1+2+4+8+16);
      CARD_TYPE mask = mask_ace_to_five << (Card::NRANKS - NCARDS_PER_HAND + 1);

      // Do a sliding window search where we start with TJQKA (00111110...0) and end up with A2345 (00...011111)
      while(mask >= mask_ace_to_five) {
        // Compute overlap
        CARD_TYPE matching_hole = rank_bits_hole & mask;
        CARD_TYPE matching_board = rank_bits_board & mask;
        int n_hole = BitOPS::count_set_bits(matching_hole);
        int n_board = BitOPS::count_set_bits(matching_board);
      
        // Check if 2 from hand + 3 from board makes a straight
        if(n_board >= 3 and n_hole >= 2) {
          CARD_TYPE missing_board = mask & ~matching_board;
          if(missing_board == 0) {
            return mask;
          } else {
            CARD_TYPE match_hole_missing = missing_board & matching_hole;
            if(BitOPS::count_set_bits(match_hole_missing) == NCARDS_PER_HAND - n_board)
              return mask;
          }
        }
        // Shift the mask down
        mask >>= std::max(5-n_hole-n_board,1);
      }
      return 0;
    }

    // Omaha high: exactly 2 cards from the hand and 3 from the board. Works for any number of hole cards
    // (PLO4/5/6) and a board of 3-5 cards. We evaluate every legal 5-card hand with the high evaluator and keep
    // the best, so the encoding is identical to HighPoker::ComputeRankingHigh.
    // (The previous analytic version missed straight flushes, mis-ranked some quads/full houses and kickers.)
    // Partial hands for all k-card subsets (k = 2 for the hole, 3 for the board)
    inline int MakePartialHands(const Card *cs, int n, int k, std::array<HighPoker::PartialHand, 20> & out) {
      int m = 0;
      ForEachCardSubset(cs, n, k, [&](const Card *sub) { out[m++] = HighPoker::MakePartialHand(sub, k); });
      return m;
    }

    inline RANKING_TYPE ComputeRankingOmaha(const Card *cs, int n, const Card *cs_community, int n_community) {
      assert(n >= 2 and n <= 6 and n_community >= 3 and n_community <= 5);
      const auto & T = HighPoker::GetHighTables(true);

      // Every legal hand = (2 hole cards) + (3 board cards).
      // 1) Ignoring suits the value only depends on the ranks: look it up in the [rank pair][rank triple] table
      std::array<int, 6> hr;
      std::array<int, 5> br;
      for(int i = 0; i < n; i++) hr[i] = cs[i].get_rank();
      for(int i = 0; i < n_community; i++) br[i] = cs_community[i].get_rank();
      std::array<int, 15> pair_rows;
      std::array<int, 10> triple_cols;
      int nh = 0, nb = 0;
      for(int i = 0; i < n; i++)
        for(int j = i + 1; j < n; j++)
          pair_rows[nh++] = T.pair_index[hr[i]][hr[j]] * HighPoker::HighTables::NTRIPLES;
      for(int i = 0; i < n_community; i++)
        for(int j = i + 1; j < n_community; j++)
          for(int k = j + 1; k < n_community; k++)
            triple_cols[nb++] = T.triple_index[(br[i] * Card::NRANKS + br[j]) * Card::NRANKS + br[k]];
      uint16_t best = 0;
      for(int i = 0; i < nh; i++) {
        const uint16_t * row = T.pair_triple.data() + pair_rows[i];
        for(int j = 0; j < nb; j++) best = std::max(best, row[triple_cols[j]]);
      }

      // 2) Flushes: 2 hole cards and 3 board cards of the same suit (a flush beats every non-flush value
      //    it could replace, so taking the max with the values above is correct)
      for(int s = 0; s < Card::NSUITS; s++) {
        std::array<CARD_TYPE, 6> hole_ranks;
        std::array<CARD_TYPE, 5> board_ranks;
        int nhs = 0, nbs = 0;
        for(int i = 0; i < n; i++) if(cs[i].get_suit() == s) hole_ranks[nhs++] = cs[i].get_rank_bits();
        if(nhs < 2) continue;
        for(int i = 0; i < n_community; i++) if(cs_community[i].get_suit() == s) board_ranks[nbs++] = cs_community[i].get_rank_bits();
        if(nbs < 3) continue;
        for(int i = 0; i < nhs; i++)
          for(int j = i + 1; j < nhs; j++)
            for(int a = 0; a < nbs; a++)
              for(int b = a + 1; b < nbs; b++)
                for(int c = b + 1; c < nbs; c++)
                  best = std::max(best, T.flush[hole_ranks[i] | hole_ranks[j] | board_ranks[a] | board_ranks[b] | board_ranks[c]]);
      }
      return T.values[best];
    }

    //===============================================================================
    // Evaluator for the low part of Omaha8. Qualifier can be specified
    // If no qualifier than we return CARD_TYPE-max = [1111...11]
    // We return the ranks present in the hand. The lowest result is the best hand
    //===============================================================================
    inline RANKING_TYPE ComputeRankingOmahaLow(const Card *cs, int n, const Card *cs_community, int n_community, int qualifier = 8) {
      assert(n >= 2 and n_community >= 3);
      const RANKING_TYPE hand_ranking_no_qualifier = RANKING_TYPE(-1);

      // Quick exit: with a qualifier we need >= 2 distinct qualifying ranks in the hand, >= 3 on the board
      // and >= 5 distinct qualifying ranks in total
      if(qualifier < Card::NRANKS) {
        const CARD_TYPE mask = (CARD_TYPE(1) << qualifier) - 1;
        const CARD_TYPE low_hole = combine_rank_bits(cs, n) & mask;
        const CARD_TYPE low_board = combine_rank_bits(cs_community, n_community) & mask;
        if(BitOPS::count_set_bits(low_hole) < 2 or BitOPS::count_set_bits(low_board) < 3 
            or BitOPS::count_set_bits(CARD_TYPE(low_hole | low_board)) < NCARDS_PER_HAND)
          return hand_ranking_no_qualifier;
      }

      // Fast path: any 5-card hand with 5 distinct ranks beats every paired hand in A-5, and its value is
      // simply LOW_CARD | rank bits. So the best unpaired combination (if any) is the answer.
      {
        const CARD_TYPE mask = qualifier < Card::NRANKS ? (CARD_TYPE(1) << qualifier) - 1 : ~CARD_TYPE(0);
        std::array<CARD_TYPE, 15> hole;
        std::array<CARD_TYPE, 10> board;
        int nh = 0, nb = 0;
        for(int i = 0; i < n; i++)
          for(int j = i + 1; j < n; j++) hole[nh++] = cs[i].get_rank_bits() | cs[j].get_rank_bits();
        for(int i = 0; i < n_community; i++)
          for(int j = i + 1; j < n_community; j++)
            for(int k = j + 1; k < n_community; k++)
              board[nb++] = cs_community[i].get_rank_bits() | cs_community[j].get_rank_bits() | cs_community[k].get_rank_bits();
        CARD_TYPE best_bits = ~CARD_TYPE(0);
        for(int i = 0; i < nh; i++) {
          if((hole[i] & ~mask) or std::popcount(hole[i]) != 2) continue;     // a pair or a high card in the hand: no low
          for(int j = 0; j < nb; j++) {
            const CARD_TYPE bits = hole[i] | board[j];
            if(std::popcount(bits) == NCARDS_PER_HAND and (bits & ~mask) == 0)
              best_bits = std::min(best_bits, bits);
          }
        }
        if(best_bits != ~CARD_TYPE(0))
          return (RANKING_TYPE(1) << EVALUATORS::A5Lowball::LOW_CARD) | best_bits;
        // With a qualifier a paired hand never qualifies
        if(qualifier < Card::NRANKS) return hand_ranking_no_qualifier;
      }

      // No unpaired hand and no qualifier: lowest A-5 hand over all (2 from hand, 3 from board) combinations
      RANKING_TYPE best = hand_ranking_no_qualifier;
      ForEachHoleBoardCombination(cs, n, cs_community, n_community, 2, [&](const Card *five) {
        best = std::min(best, EVALUATORS::A5Lowball::ComputeRankingA5Lowball(five, NCARDS_PER_HAND, qualifier));
      });
      return best;
    }

    inline std::string HandEvaluationToStringOmahaLow(RANKING_TYPE ranking) {
      if(ranking == RANKING_TYPE(-1)) return "No qualifier for low";
      return EVALUATORS::A5Lowball::HandEvaluationToStringA5Lowball( RANKING_TYPE(1) << EVALUATORS::A5Lowball::HandRankingA5::LOW_CARD | ranking);
    }
    
    class EvaluatorOmaha : public Evaluator {
      public:
        
        std::string get_name() const override { return "[Omaha]"; }

        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {"", EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_high)};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards, int ncommunity_cards) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = 0;
          h.hand_rank_high = ComputeRankingOmaha(cs, n, community_cards, ncommunity_cards);
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
          return { {}, EVALUATORS::HighPoker::HandRankingHighLabels }; 
        }
        std::pair<int,int> get_lowest_scoring_class() const override { return {0, EVALUATORS::HighPoker::HIGH_CARD}; }

        bool has_low(const HandRanking & /*h*/) const override { return false; }
        bool has_high(const HandRanking & /*h*/) const override { return true; };
        bool low_game() const override { return false; }
        bool high_game() const override { return true; }
    };
    
    class EvaluatorOmahaLow : public Evaluator {
      public:
        
        std::string get_name() const override { return "[OmahaLow]"; }

        // No qualifier
        const int qualifier = Card::NRANKS+1;
      
        // Are suits relevant for high or low
        virtual bool suits_are_relevant() const override { return false; }

        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {HandEvaluationToStringOmahaLow(h.hand_rank_low), ""};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards, int ncommunity_cards) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = ComputeRankingOmahaLow(cs, n, community_cards, ncommunity_cards, qualifier);
          h.hand_rank_high = 0;
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
          return {{EVALUATORS::A5Lowball::HandRankingA5Labels},{}}; 
        }
        std::pair<int,int> get_lowest_scoring_class() const override { return {EVALUATORS::A5Lowball::LOW_CARD, 0}; }

        bool has_low(const HandRanking & /*h*/) const override { return true; }
        bool has_high(const HandRanking & /*h*/) const override { return false; };
        bool low_game() const override { return true; }
        bool high_game() const override { return false; }
    };

    class EvaluatorOmahaHighLow : public Evaluator {
      public:
        
        std::string get_name() const override { return "[OmahaHighLow]"; }

        // 8-or-better
        const int qualifier_low = 8;

        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {HandEvaluationToStringOmahaLow(h.hand_rank_low), EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_high)};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards, int ncommunity_cards) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = ComputeRankingOmahaLow(cs, n, community_cards, ncommunity_cards, qualifier_low);
          h.hand_rank_high = ComputeRankingOmaha(cs, n, community_cards, ncommunity_cards);
          return h;
        }
        
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { 
          return {{EVALUATORS::A5Lowball::HandRankingA5Labels}, EVALUATORS::HighPoker::HandRankingHighLabels}; };
        std::pair<int,int> get_lowest_scoring_class() const override { 
          return {EVALUATORS::A5Lowball::LOW_CARD, EVALUATORS::HighPoker::HIGH_CARD}; 
        }

        bool has_low(const HandRanking & h) const override { return h.hand_rank_low != RANKING_TYPE(-1); };
        bool has_high(const HandRanking & /*h*/) const override { return true; };
        bool low_game() const override { return true; }
        bool high_game() const override { return true; }
    };
  }
}

namespace TESTS {

  namespace Omaha {

    using namespace CARDS;
    using namespace EVALUATORS::Omaha;

    inline void TestOmahaEvaluator() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running Omaha High evaluator tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string cards_community_str, std::string result_str) {
        std::vector<Card> cs = CreateCards(cards_str);
        std::vector<Card> cs_community = CreateCards(cards_community_str);
        auto f = ComputeRankingOmaha(cs.data(), cs.size(), cs_community.data(), cs_community.size());
        std::cout << "EvaluatorOmaha test HoleCards: [" << cards_str << "]  CommunityCards: [" << cards_community_str << "]\n";
        std::cout << "Got: " << std::setw(20) << f << " Bits: " << BitOPS::to_bit_string(f) << "\n";
        if( result_str != "" and BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestOmahaEvaluator");
        } 
        std::cout << HandEvaluationToStringHighPoker(f) << std::endl;
        std::cout << "\n";
      };

      // Straight flush
      test_case("As 2s 3h 4h", "3s 4s 5s 5h 5c", 
          "0000000000000000000000010000000000000000000000000000000000011111");
      test_case("As 5s 3h 4h", "2s 3s 4s 5h 5c", 
          "0000000000000000000000010000000000000000000000000000000000011111");
      // Quads
      test_case("As Ac 2s 2c", "2h 2d Ad Ah 5c", 
          "0000000000000000000000001000000000100000000000000000000000010000");
      test_case("As 2c 3s 4c", "Ad Ah Ac 5s 6d", 
          "0000000000000000000000001000000000100000000000000000000000001000");
      // Full-house
      test_case("As 2c 3s 4c", "Ad Ah 2s 2d 3d", 
          "0000000000000000000000000100000000100000000000000000000000000100");
      test_case("5s 6c 5d 6h", "Ad Ah 5c 6d 3d", 
          "0000000000000000000000000100000000000000001000000010000000000000");
      test_case("5s 5c 6c 7h", "Ad Ah Ac 2d 3d", 
          "0000000000000000000000000100000000100000000000000000000000010000");
      test_case("5s 5c 6c Ac", "Ad Ah 5h 6d 6h", 
          "0000000000000000000000000100000000100000000000000000000000100000");
      // Flush
      test_case("As 6s 3h 4h", "2s 3s 4s 5s 5c", 
          "0000000000000000000000000010000000000000000000000010000000111100");
      // Straight
      test_case("2s 3c 4d 5h", "6d 7h 8c 9d Td", 
          "0000000000000000000000000001000000000000000000000000000011111000");
      test_case("Ac Ks Qc Jh", "Ah 5c Qh Jd Ts", 
          "0000000000000000000000000001000000000000000000000011111000000000");
      test_case("Ac Ks Qc Jh", "Ah Kc Qh Jd Ts", 
          "0000000000000000000000000001000000000000000000000011111000000000");
      // Trips
      test_case("2c 2s Jd Kd", "2h 3c 4d 6s Tc", 
          "0000000000000000000000000000100000000000000000100000001000100000");
      test_case("2c 3d 5h 7s", "2s 2h 4s Th Qs", 
          "0000000000000000000000000000100000000000000000100000100001000000");
      test_case("5d 6h 7c 8c", "2c 2s 2h 2d 3s", 
          "0000000000000000000000000000100000000000000000100000000011000000");
      test_case("5d 6h 7c 8c", "2c 2s 2h 3d 3s", 
          "0000000000000000000000000000100000000000000000100000000011000000");
      // Two pairs
      test_case("Ac Ks 2d 5h", "Ah Qc 2h 6s 8c", 
          "0000000000000000000000000000010000100000000000100000100000000000");
      test_case("Ac As 5c 5d", "6d 6s 8d 8h 9c", 
          "0000000000000000000000000000010000100000100000000000000100000000");
      test_case("Ac Ks 5c 6h", "Qs Qd Kc 3s 6c", 
          "0000000000000000000000000000010000011000000000000010000000000000");
      test_case("Ac Ks 5c 6h", "Qs Qd Kc 3s 2c", 
          "0000000000000000000000000000010000011000000000000010000000000000");
      // One pair
      test_case("Ac Ks 2d 5h", "Ah Qc 3d 6s 8c", 
          "0000000000000000000000000000001000100000000000000001100010000000");
      test_case("Ac As 5c 5d", "6d 9s Td Qh Kc", 
          "0000000000000000000000000000001000100000000000000001101000000000");
      // High card
      test_case("2s 3c 4d 5h", "7d 8h 9c Td Jd", 
          "0000000000000000000000000000000100000000000000000000011100011000");

      // Test with 6cd Omaha
      test_case("8s 8c 4d 5h Kd Qd", "8d 8h 9d Td Jd", 
          "0000000000000000000000010000000000000000000000000001111100000000");
    }


    inline void TestOmahaLowEvaluator() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running Omaha Low evaluator tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string cards_community_str, std::string result_str) {
        std::vector<Card> cs = CreateCards(cards_str);
        std::vector<Card> cs_community = CreateCards(cards_community_str);
        auto f = ComputeRankingOmahaLow(cs.data(), cs.size(), cs_community.data(), cs_community.size());
        std::cout << "EvaluatorLowOmaha test HoleCards: [" << cards_str << "] CommunityCards: [" << cards_community_str << "]\n"; 
        std::cout << "Got: " << std::setw(20) << f << " Bits: " << BitOPS::to_bit_string(f) << "\n";

        if( result_str != "" and BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestOmahaLowEvaluator");
        } 
        std::cout << HandEvaluationToStringOmahaLow(f) << std::endl;
        std::cout << "\n";
      };

      // No Low
      test_case("As 2s 3h 4h", "3s 4s 9s Th Jc", "1111111111111111111111111111111111111111111111111111111111111111");
      test_case("As 5s 3h 9h", "2s 3s 5h 5c Tc", "1111111111111111111111111111111111111111111111111111111111111111");
      test_case("As 9s Th Jh", "2s 3s 4h 5c 6c", "1111111111111111111111111111111111111111111111111111111111111111");
      // Nut low
      test_case("As 2s 3h 4h", "3s 4s 5s Th Jc", "0000000000000000000000000000000100000000000000000000000000011111");
      test_case("As 2s Th Jh", "3s 4s 5s Td Jc", "0000000000000000000000000000000100000000000000000000000000011111");
      // 1 pair, just 1 live card
      test_case("As 2s Th Jh", "2d 6s 7s 8h Jc", "0000000000000000000000000000000100000000000000000000000011100011");
      // 3 pairs
      test_case("As 2s 3h 4h", "2d 3s 4s 5h Jc", "0000000000000000000000000000000100000000000000000000000000011111");
      // 4 paired cards
      test_case("As 2s 3h 4h", "Ah 2d 3s 4s 5h", "0000000000000000000000000000000100000000000000000000000000011111");
      // Using first and last card in hand
      test_case("As 2s 3h 8h", "Ad 2d 3s 7s Th", "0000000000000000000000000000000100000000000000000000000011000111");
    }
  }
}

#endif

