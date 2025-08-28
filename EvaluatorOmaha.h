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
    
    CARD_TYPE LocateStraightOmaha(const Card *cs, int n, const Card *cs_community, int n_community, bool ace_is_high = true, bool ace_is_low = true) {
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

    RANKING_TYPE ComputeRankingOmaha(const Card *cs, int n, const Card *cs_community, int n_community) {
      assert(n >= 4 and n_community >= 3);
      const bool ace_high = true;
      const bool ace_low = true;

      RANKING_TYPE hand_ranking = 0;

      auto d_board = LocateDuplicatedCards(cs_community, n_community, ace_high);
      auto unpaired_board = GetUnpaired(d_board), quads_board = GetQuads(d_board);
      auto trips_board = GetTrips(d_board), pairs_board = GetPairs(d_board);

      auto d_hole  = LocateDuplicatedCards(cs, n, ace_high);
      auto unpaired_hole = GetUnpaired(d_hole), quads_hole = GetQuads(d_hole);
      auto trips_hole = GetTrips(d_hole), pairs_hole = GetPairs(d_hole);

      // We cannot have trips or quads on the hand so we transfer the data to the pairs
      pairs_hole |= trips_hole | quads_hole;

      // Gather rank-bits per suit and move A up to be a big card
      auto rank_bits_hole = combine_rank_bits_per_suit(cs, n);
      auto rank_bits_board = combine_rank_bits_per_suit(cs_community, n_community);
      CARD_TYPE all_rank_bits_hole = 0, all_rank_bits_board = 0;
      for(int i = 0; i < Card::NSUITS; i++) {
        if(ace_high and rank_bits_hole[i] % 2 == 1) rank_bits_hole[i] += (1 << Card::NRANKS) - 1;
        if(ace_high and rank_bits_board[i] % 2 == 1) rank_bits_board[i] += (1 << Card::NRANKS) - 1;
        all_rank_bits_hole |= rank_bits_hole[i];
        all_rank_bits_board |= rank_bits_board[i];
      }
      // Count how many suits there are
      std::array<int, Card::NSUITS> suit_count_hole{0};
      std::array<int, Card::NSUITS> suit_count_board{0};
      for(int i = 0; i < Card::NSUITS; i++) {
        suit_count_hole[i] = BitOPS::count_set_bits(rank_bits_hole[i]);
        suit_count_board[i] = BitOPS::count_set_bits(rank_bits_board[i]);
      }
      // Check for potential flush
      bool have_flush = false;
      int suit_flush = -1;
      for(int i = 0; i < Card::NSUITS; i++) {
        if(suit_count_hole[i] >= 2 and suit_count_board[i] >= 3) {
          have_flush = true;
          suit_flush = i;
          break;
        }
      }

      /*
      // STRAIGHT FLUSH CHECK XXX
      if(have_flush) {
        CARD_TYPE str8flush = MatchCardsSlidingWindow(rank_bits_hole[suit_flush], rank_bits_board[suit_flush], ace_high);
        if(str8flush > 0) {
          hand_ranking = (RANKING_TYPE(1) << STRAIGHT_FLUSH) | str8flush;
          return hand_ranking;
        }
      }
      */

      // QUADS - Trips on board + same card in hand
      if(trips_board > 0 and ((trips_board & all_rank_bits_hole) > 0)) {
        all_rank_bits_hole &= ~trips_board;
        auto kicker = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 1);
        hand_ranking = (RANKING_TYPE(1) << QUADS) | (CARD_TYPE(trips_board) << n_bits_per_block_ranking) | kicker;
        return hand_ranking;
      }

      // QUADS - pairs on board + same pair in hand
      auto quads = pairs_hole & pairs_board;
      if(quads > 0) {
        all_rank_bits_hole &= ~quads;
        auto kicker = BitOPS::extract_n_highest_bits(all_rank_bits_board, 1);
        hand_ranking = (RANKING_TYPE(1) << QUADS) | (CARD_TYPE(trips_board) << n_bits_per_block_ranking) | kicker;
        return hand_ranking;
      }

      // Full-Houses - 3 possible ways 
      // 1) trips/quads on board + pair in hole
      // 2) pairs in hole matched with card on board + pair on board
      // 3) pair on board matched with card in hand + card in hand matched with card on board
      uint32_t fh_candidate1 = 0;
      if(trips_board > 0 or quads_board > 0) {
        // Trips or quads on board
        CARD_TYPE combined = trips_board | quads_board;
        if(combined > 0) {
          CARD_TYPE trips_candidate1 = BitOPS::extract_n_highest_bits(combined, 1);
          if(pairs_hole > 0){
            CARD_TYPE pair_candidate1 = BitOPS::extract_n_highest_bits(pairs_hole, 1);
            fh_candidate1 = (trips_candidate1 << n_bits_per_block_ranking) | pair_candidate1;
          }
        }
      }

      uint32_t fh_candidate2 = 0;
      if(pairs_hole > 0) {
        // Pair in hole matched with card on board
        CARD_TYPE pair_hole_match_board = pairs_hole & all_rank_bits_board;
        if(pair_hole_match_board > 0) {
          CARD_TYPE trips_candidate2 = BitOPS::extract_n_highest_bits(pair_hole_match_board, 1);
          if(pairs_board > 0) {
            CARD_TYPE pair_candidate2 = BitOPS::extract_n_highest_bits(pairs_board, 1);
            fh_candidate2 = (trips_candidate2 << n_bits_per_block_ranking) | pair_candidate2;
          }
        }
      }

      uint32_t fh_candidate3 = 0;
      if(pairs_board > 0) {
        // Pair on board matched with card in hand
        CARD_TYPE pair_board_match_hole = pairs_board & all_rank_bits_hole;
        if(pair_board_match_hole > 0) {
          CARD_TYPE trips_candidate3 = BitOPS::extract_n_highest_bits(pair_board_match_hole, 1);
          // Check if any remaining cards in hole matches a card on the board
          CARD_TYPE remaining_board = all_rank_bits_board & ~trips_candidate3;
          CARD_TYPE remaining_hole  = all_rank_bits_hole & ~trips_candidate3;
          remaining_board &= remaining_hole;
          if( remaining_board > 0 ) {
            CARD_TYPE pair_candidate3 = BitOPS::extract_n_highest_bits(remaining_board, 1);
            fh_candidate3 = (trips_candidate3 << n_bits_per_block_ranking) | pair_candidate3;
          }
        }
      }

      uint32_t fh = std::max(std::max(fh_candidate1,fh_candidate2),fh_candidate3);
      if(fh > 0) {
        hand_ranking = (RANKING_TYPE(1) << FULL_HOUSE) | fh;
        return hand_ranking;
      }

      // FLUSH
      // Extract the largest 2 flush-cards from our hand and the largest 3 flush-cards from the board
      if(have_flush) {
        auto suited_hole = rank_bits_hole[suit_flush];
        auto suited_board = rank_bits_board[suit_flush];
        auto kickers1 = BitOPS::extract_n_highest_bits(suited_hole, 2);
        auto kickers2 = BitOPS::extract_n_highest_bits(suited_board, 3);
        hand_ranking = (RANKING_TYPE(1) << FLUSH) | (kickers1 | kickers2);
        return hand_ranking;
      }

      // STRAIGHT
      CARD_TYPE str8 = LocateStraightOmaha(cs, n, cs_community, n_community, ace_high, ace_low);
      if(str8 > 0) {
        hand_ranking = (RANKING_TYPE(1) << STRAIGHT) | str8;
        return hand_ranking;
      }

      // Compute largest trips we can make
      // Check pairs in hand with board
      CARD_TYPE potential_trips_1 = pairs_hole & unpaired_board;
      // Check pairs on board with cards in hand
      CARD_TYPE potential_trips_2 = pairs_board & unpaired_hole;
      // Check trips on board
      CARD_TYPE potential_trips_3 = trips_board | quads_board;
      // Combine and extract
      CARD_TYPE potential_trips_combined = potential_trips_1 | potential_trips_2 | potential_trips_3;
      CARD_TYPE largest_trips = potential_trips_combined > 0 ? BitOPS::extract_n_highest_bits(potential_trips_combined, 1) : 0;

      // TRIPS
      if(largest_trips > 0){
        if( (largest_trips & pairs_hole) > 0) {
          // Trips comes from using a pair in the hand
          all_rank_bits_board &= ~largest_trips;
          auto kickers = BitOPS::extract_n_highest_bits(all_rank_bits_board, 2);
          hand_ranking = (RANKING_TYPE(1) << TRIPS) | (CARD_TYPE(largest_trips) << n_bits_per_block_ranking) | kickers;
          return hand_ranking;
        } else {
          // Trips comes from using a single card in the hand
          all_rank_bits_hole &= ~largest_trips;
          auto kicker1 = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 1);
          all_rank_bits_board &= ~largest_trips;
          auto kicker2 = BitOPS::extract_n_highest_bits(all_rank_bits_board, 1);
          hand_ranking = (RANKING_TYPE(1) << TRIPS) | (CARD_TYPE(largest_trips) << n_bits_per_block_ranking) | (kicker1 | kicker2);
          return hand_ranking;
        }
      }

      // Conditions for having 2 pairs
      // 1) Pair in hole + pair on board
      // 2) 2 unpaired card in hole + 2 matching unpaired cards on board
      // 3) 1 unpaired card in hole + 1 matching unpaired card on board + pair on board
      int nmatching = BitOPS::count_set_bits(CARD_TYPE(all_rank_bits_board & all_rank_bits_hole));
      bool twopair_condition1 = (pairs_hole > 0 and pairs_board > 0);
      bool twopair_condition2 = (nmatching >= 2);
      bool twopair_condition3 = (pairs_board > 0 and nmatching >= 1);
      if( twopair_condition1 or twopair_condition2 or twopair_condition3) { 
        // Case 1:
        CARD_TYPE pair1 = 0;
        if(twopair_condition1) {
          auto pair1_1 = BitOPS::extract_n_highest_bits(pairs_hole, 1);
          auto pair1_2 = BitOPS::extract_n_highest_bits(pairs_board, 1);
          pair1 = pair1_1 | pair1_2;
        }

        // Case 2:
        CARD_TYPE pair2 = 0;
        if(twopair_condition2) {
          CARD_TYPE matching = all_rank_bits_board & all_rank_bits_hole;
          pair2 = BitOPS::extract_n_highest_bits(matching, 2);
        }

        // Case 3:
        CARD_TYPE pair3 = 0;
        if(twopair_condition3) {
          CARD_TYPE matching = all_rank_bits_board & all_rank_bits_hole;
          pair3 = BitOPS::extract_n_highest_bits(matching, 1);
          pair3 |= BitOPS::extract_n_highest_bits(pairs_board, 1);
        }

        if(pair1 > std::max(pair2,pair3)) {
          // Pair on hand + pair on board
          auto pair_board_chosen = all_rank_bits_board & pair1;
          all_rank_bits_board &= ~pair_board_chosen;
          auto kicker = BitOPS::extract_n_highest_bits(all_rank_bits_board, 1);
          hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (CARD_TYPE(pair1) << n_bits_per_block_ranking) | kicker;
          return hand_ranking;
        } else if(pair2 > pair3) {
          // Two unpaired on hand + two unpaired on board
          all_rank_bits_board &= ~pair2;
          auto kicker = BitOPS::extract_n_highest_bits(all_rank_bits_board, 1);
          hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (CARD_TYPE(pair2) << n_bits_per_block_ranking) | kicker;
          return hand_ranking;
        } else {
          // 1 card in hand + 1 on board + pair on board
          all_rank_bits_hole &= ~pair3;
          all_rank_bits_board &= ~pair3;
          auto kicker1 = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 1);
          auto kicker2 = BitOPS::extract_n_highest_bits(all_rank_bits_board, 1);
          hand_ranking = (RANKING_TYPE(1) << TWO_PAIR) | (CARD_TYPE(pair3) << n_bits_per_block_ranking) | (kicker1 | kicker2);
          return hand_ranking;
        }
      }

      // ONE PAIR
      if(pairs_hole > 0) {
        // Pair in hole
        auto pair = BitOPS::extract_n_highest_bits(pairs_hole, 1);
        auto kickers = BitOPS::extract_n_highest_bits(all_rank_bits_board, 3);
        hand_ranking = (RANKING_TYPE(1) << ONE_PAIR) | (CARD_TYPE(pair) << n_bits_per_block_ranking) | kickers;
        return hand_ranking;
      } else if(pairs_board > 0){
        // Pair on board
        auto pair = BitOPS::extract_n_highest_bits(pairs_board, 1);
        all_rank_bits_board &= ~pair;
        auto kicker1 = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 2);
        auto kicker2 = BitOPS::extract_n_highest_bits(all_rank_bits_board, 2);
        hand_ranking = (RANKING_TYPE(1) << ONE_PAIR) | (RANKING_TYPE(pair) << n_bits_per_block_ranking) | (kicker1 | kicker2);
        return hand_ranking;
      } else if( (all_rank_bits_board & all_rank_bits_hole) > 0) {
        CARD_TYPE matched = all_rank_bits_board & all_rank_bits_hole;
        CARD_TYPE pair = BitOPS::extract_n_highest_bits(matched, 1);
        all_rank_bits_hole &= ~pair;
        all_rank_bits_board &= ~pair;
        auto kicker1 = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 1);
        auto kicker2 = BitOPS::extract_n_highest_bits(all_rank_bits_board, 2);
        hand_ranking = (RANKING_TYPE(1) << ONE_PAIR) | (RANKING_TYPE(pair) << n_bits_per_block_ranking) | (kicker1 | kicker2);
        return hand_ranking;
      }

      // HIGH CARD
      auto kicker1 = BitOPS::extract_n_highest_bits(all_rank_bits_hole, 2);
      auto kicker2 = BitOPS::extract_n_highest_bits(all_rank_bits_board, 3);
      hand_ranking = (RANKING_TYPE(1) << HIGH_CARD) | (kicker1 | kicker2);
      return hand_ranking;
    }


    //===============================================================================
    // Evaluator for the low part of Omaha8. Qualifier can be specified
    // If no qualifier than we return CARD_TYPE-max = [1111...11]
    // We return the ranks present in the hand. The lowest result is the best hand
    //===============================================================================
    RANKING_TYPE ComputeRankingOmahaLow(const Card *cs, int n, const Card *cs_community, int n_community, int qualifier = 8) {
      assert(n >= 4 and n_community >= 3);

      // Set ranking to be no-qualifier
      RANKING_TYPE hand_ranking_no_qualifier = -1;

      // Fetch ranks
      CARD_TYPE rank_bits_hole = combine_rank_bits(cs, n);
      CARD_TYPE rank_bits_board = combine_rank_bits(cs_community, n_community);

      // Make the qualifier mask
      CARD_TYPE eight_or_lower_mask = 0;
      for(int i = 0, n = 1; i < qualifier; i++, n *= 2) 
        eight_or_lower_mask |= n;

      // Extract only the low cards
      rank_bits_hole &= eight_or_lower_mask;
      rank_bits_board &= eight_or_lower_mask;

      // Count
      int n_low_hole = BitOPS::count_set_bits(rank_bits_hole);
      int n_low_board = BitOPS::count_set_bits(rank_bits_board);

      // Early exit if not enough low cards exists to make a low
      if(n_low_board < 3 or n_low_hole < 2 or BitOPS::count_set_bits( CARD_TYPE(rank_bits_hole | rank_bits_board) ) < 5) {
        return hand_ranking_no_qualifier; 
      }

      // Simple case with only 2 possible cards in the hole
      if(n_low_hole == 2) {
        CARD_TYPE unpaired_board = rank_bits_board & ~rank_bits_hole;
        if(BitOPS::count_set_bits(unpaired_board) < 3) return hand_ranking_no_qualifier;
        RANKING_TYPE hand_ranking = BitOPS::extract_n_lowest_bits(unpaired_board, 3);
        return (RANKING_TYPE(1) << EVALUATORS::A5Lowball::LOW_CARD) | (hand_ranking |= rank_bits_hole);
      }

      // Find paired cards in hole
      CARD_TYPE paired_rank_bits_hole = rank_bits_hole & rank_bits_board;
      // Find unpaired cards in the hole (live cards)
      CARD_TYPE unpaired_rank_bits_hole = rank_bits_hole - paired_rank_bits_hole;
      int n_live = std::min( BitOPS::count_set_bits(unpaired_rank_bits_hole), 2);

      // Extract the live cards
      CARD_TYPE live_cards = n_live == 0 ? 0 : BitOPS::extract_n_lowest_bits(unpaired_rank_bits_hole, n_live);
      // Remove live_cards we extracted from hole
      rank_bits_hole &= ~live_cards;
      // Extract card in hole paired with board
      auto rest_of_cards_from_hand = n_live == 2 ? 0 : BitOPS::extract_n_lowest_bits(rank_bits_hole, 2 - n_live);
      // Remove paired cards from board
      rank_bits_board &= ~rest_of_cards_from_hand;
      // Extract 3 lowest cards from hand
      return (RANKING_TYPE(1) << EVALUATORS::A5Lowball::LOW_CARD) | BitOPS::extract_n_lowest_bits(rank_bits_board, 3) | live_cards | rest_of_cards_from_hand;
    }

    std::string HandEvaluationToStringOmahaLow(RANKING_TYPE ranking) {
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

        bool has_low(const HandRanking & h) const override { return false; }
        bool has_high(const HandRanking & h) const override { return true; };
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

        bool has_low(const HandRanking & h) const override { return true; }
        bool has_high(const HandRanking & h) const override { return false; };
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
        bool has_high(const HandRanking & h) const override { return true; };
        bool low_game() const override { return true; }
        bool high_game() const override { return true; }
    };
  }
}

namespace TESTS {

  namespace Omaha {

    using namespace CARDS;
    using namespace EVALUATORS::Omaha;

    void TestOmahaEvaluator() {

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
      //test_case("As 2s 3h 4h", "3s 4s 5s 5h 5c", 
      //    "0000000000000000000000010000000000000000000000000000000000011111");
      //test_case("As 5s 3h 4h", "2s 3s 4s 5h 5c", 
      //    "0000000000000000000000010000000000000000000000000000000000011111");
      // Quads
      test_case("As Ac 2s 2c", "2h 2d Ad Ah 5c", 
          "0000000000000000000000001000000000000000000000000010000000000000");
      test_case("As 2c 3s 4c", "Ad Ah Ac 5s 6d", 
          "0000000000000000000000001000000000100000000000000000000000001000");
      // Full-house
      test_case("As 2c 3s 4c", "Ad Ah 2s 2d 3d", 
          "0000000000000000000000000100000000100000000000000000000000000100");
      test_case("5s 6c 5d 6h", "Ad Ah 5c 6d 3d", 
          "0000000000000000000000000100000000000000001000000010000000000000");
      test_case("5s 5c 6c 7h", "Ad Ah Ac 2d 3d", 
          "0000000000000000000000000100000000100000000000000000000000010000");
      test_case("5s 5c 6c Ac", "Ad Ah 5h 6d 6d", 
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
          "0000000000000000000000000000100000000000000000100000000010000100");
      test_case("5d 6h 7c 8c", "2c 2s 2h 3d 3s", 
          "0000000000000000000000000000100000000000000000100000000010000100");
      // Two pairs
      test_case("Ac Ks 2d 5h", "Ah Qc 2d 6s 8c", 
          "0000000000000000000000000000010000100000000000100000100000000000");
      test_case("Ac As 5c 5d", "6d 6s 8d 8h 9c", 
          "0000000000000000000000000000010000100000100000000000000100000000");
      test_case("Ac Ks 5c 6h", "Qs Qd Kc 3s 6c", 
          "0000000000000000000000000000010000011000000000000010000000100000");
      test_case("Ac Ks 5c 6h", "Qs Qd Kc 3s 2c", 
          "0000000000000000000000000000010000011000000000000010000000000100");
      // One pair
      test_case("Ac Ks 2d 5h", "Ah Qc 3d 6s 8c", 
          "0000000000000000000000000000001000100000000000000001100010000000");
      test_case("Ac As 5c 5d", "6d 9s Td Qh Kc", 
          "0000000000000000000000000000001000100000000000000001101000000000");
      // High card
      test_case("2s 3c 4d 5h", "7d 8h 9c Td Jd", 
          "0000000000000000000000000000000100000000000000000000011100011000");

      // Test with 6cd Omaha
      //test_case("8s 8c 4d 5h Kd Qd", "8d 8h 9d Td Jd", 
      //    "0000000000000000000000010000000000000000000000000001111100000000");
    }


    void TestOmahaLowEvaluator() {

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
      test_case("As 2s Th Jh", "3s 4s 5s Th Jc", "0000000000000000000000000000000100000000000000000000000000011111");
      // 1 pair, just 1 live card
      test_case("As 2s Th Jh", "2s 6s 7s 8h Jc", "0000000000000000000000000000000100000000000000000000000011100011");
      // 3 pairs
      test_case("As 2s 3h 4h", "2s 3s 4s 5h Jc", "0000000000000000000000000000000100000000000000000000000000011111");
      // 4 paired cards
      test_case("As 2s 3h 4h", "Ah 2s 3s 4s 5h", "0000000000000000000000000000000100000000000000000000000000011111");
      // Using first and last card in hand
      test_case("As 2s 3h 8h", "As 2s 3s 7s Th", "0000000000000000000000000000000100000000000000000000000011000111");
    }
  }
}

#endif

