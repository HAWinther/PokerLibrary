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

    RANKING_TYPE ComputeRanking27Lowball(const Card *cs, int n) {
      const bool ace_high = true, ace_low = false;
      assert(n <= 7);
      RANKING_TYPE hand_ranking = 0;

      // For 5 cards we can simply use the high evaluator to check the hand
      if( n == 5 ) {
        hand_ranking = EVALUATORS::HighPoker::ComputeRankingHigh(cs, n, ace_high, ace_low);
        return hand_ranking;
      }

      // Fetch the ranks for each suit
      auto rank_bits = combine_rank_bits_per_suit(cs, n);
      CARD_TYPE all_ranks = 0;
      for(int i = 0; i < Card::NSUITS; i++) {
        shift_ace_to_high(rank_bits[i]);
        all_ranks |= rank_bits[i];
      }
      const int n_distinct_ranks = BitOPS::count_set_bits(all_ranks);

      // Count how many of each suit
      std::array<int, Card::NSUITS> suit_count{0};
      for(int i = 0; i < Card::NSUITS; i++) 
        suit_count[i] = BitOPS::count_set_bits(rank_bits[i]);

      // Check if we have a potential or a forced flush
      bool forced_flush = false;
      for(int i = 0; i < Card::NSUITS; i++) 
        if(suit_count[i] == n) forced_flush = true;

      // Helper function: locate a straight
      auto check_5cards_for_straight = [&](CARD_TYPE five_cards_bits) -> bool {
        int lowest_straight = (1+2+4+8+16);
        unsigned int q = five_cards_bits / lowest_straight;
        unsigned int r = five_cards_bits - q * lowest_straight;
        if( r == 0 and BitOPS::count_set_bits(q) == 1) {
          return true;
        }
        return false;
      };

      // Deal with a forced flush for n > 5 (no straight-flush possible)
      if(forced_flush) {
        // Extract the 4 lowest cards
        CARD_TYPE four_lowest = BitOPS::extract_and_remove_n_lowest_bits(all_ranks, 4);
        CARD_TYPE next_card = BitOPS::extract_and_remove_n_lowest_bits(all_ranks, 1);

        // Check for straight
        if(check_5cards_for_straight((four_lowest | next_card))) {
          next_card = BitOPS::extract_and_remove_n_lowest_bits(all_ranks, 1);
        }

        CARD_TYPE ranks = four_lowest | next_card;
        hand_ranking = RANKING_TYPE(1) << FLUSH | ranks;
        return hand_ranking;
      }

      // We have atleast a pair
      if(n_distinct_ranks < 5) {
        // Find duplicated cards.
        auto d = LocateDuplicatedCards(cs, n, ace_high);
        auto unpaired = GetUnpaired(d);
        auto pairs = GetPairs(d);
        auto trips = GetTrips(d);
        auto quads = GetQuads(d);

        // This is the ONEPAIR case
        if(n_distinct_ranks == 4) {
          // Combine trips/quads/pairs and extract the lowest pair
          CARD_TYPE combined_pairs = quads | trips | pairs;
          CARD_TYPE pair = BitOPS::extract_and_remove_n_lowest_bits(combined_pairs, 1);
          CARD_TYPE combined_unpaired = (unpaired | combined_pairs) & ~pair;
          assert(BitOPS::count_set_bits(combined_unpaired) == 3);
          hand_ranking = RANKING_TYPE(1) << ONE_PAIR | pair << n_bits_per_block_ranking | combined_unpaired;
          return hand_ranking;
        }

        // 223344 (TWOPAIR) or 222334 (TWOPAIR) or 222234 (TRIPS) for n = 6
        // 2222334 (TWOPAIR) or 2223334 (TWOPAIR) or 2223344 (TWOPAIR) for n = 7
        if(n_distinct_ranks == 3) {
          if(n == 6 and quads > 0) {
            assert(BitOPS::count_set_bits(unpaired) == 2);
            hand_ranking = RANKING_TYPE(1) << TRIPS | quads << n_bits_per_block_ranking | unpaired;
            return hand_ranking;
          }

          // Combine into pairs
          CARD_TYPE combined_pairs = (pairs | trips | quads);
          CARD_TYPE two_pair = BitOPS::extract_and_remove_n_lowest_bits(combined_pairs, 2);
          all_ranks &= ~two_pair;
          CARD_TYPE kicker = BitOPS::extract_and_remove_n_lowest_bits(all_ranks, 1);
          hand_ranking = RANKING_TYPE(1) << TWO_PAIR | two_pair << n_bits_per_block_ranking | kicker;
          return hand_ranking;
        }

        // 222233 or 222333 (FULLHOUSE) for n=6
        // 2222333 -> FULLHOUSE for n = 7
        if(n_distinct_ranks == 2) {
          // Combine quads and trips and get smallest one
          CARD_TYPE combined_trips = quads | trips;
          CARD_TYPE lowest_trips = BitOPS::extract_and_remove_n_lowest_bits(combined_trips, 1);
          CARD_TYPE combined_pairs = (combined_trips | pairs) & ~lowest_trips;
          CARD_TYPE pair = BitOPS::extract_and_remove_n_lowest_bits(combined_pairs, 1);

          hand_ranking = RANKING_TYPE(1) << FULL_HOUSE | lowest_trips << n_bits_per_block_ranking | pair;
          return hand_ranking;
        }
      }

      // At this stage we have a 5 potential 5 card hand
      // We can avoid a flush by always picking paired cards with lowest suit-count
      // The only thing left to be careful about are straights
      // What we do is to build up our hand from the bottom till we have 4 cards
      // Then if then next card makes a straight we have two cases
      // 1) there are more cards left to be picked. We pick the next card
      // 2) there are no more cards left to be picked. We settle for a pair

      std::vector<CARD_TYPE> removed_cards{};
      removed_cards.reserve(n);
      CARD_TYPE hand = 0;
      int n_added = 0;

      while(1) {

        // Find the lowest card we can pick
        std::array<int, Card::NSUITS> lowest_index{-1};
        int min_index = Card::NRANKS+1;
        for(int i = 0; i < Card::NSUITS; i++) {
          if(rank_bits[i] > 0) {
            lowest_index[i] = BitOPS::get_lowest_set_bit_index(rank_bits[i]);
            min_index = std::min(min_index, lowest_index[i]);
          }
        }

        if(min_index == Card::NRANKS+1) {
          // No more cards to pick
          break;
        }

        // Check if the next card will make us a straight
        if(n_added == 4) {
          CARD_TYPE potential_hand = hand | (1 << min_index);
          if(check_5cards_for_straight(potential_hand)) {
            // Delete the card
            for(int i = 0; i < Card::NSUITS; i++) {
              if(lowest_index[i] == min_index) {
                rank_bits[i] &= ~(1 << min_index);
                removed_cards.push_back( (1 << min_index) );
              }
            }
            continue;
          }
        }

        // Find the suit with the lowest suit-count where the min is achieved
        //int suit_index = -1;
        int min_suit_count = n+1;
        int ndelete = 0;
        for(int i = 0; i < Card::NSUITS; i++) {
          if(lowest_index[i] == min_index) {
            if(suit_count[i] < min_suit_count) {
              //suit_index = i;
              min_suit_count = suit_count[i];
            }
            rank_bits[i] &= ~(1 << min_index);
            ndelete++;
          }
        }
        if(ndelete > 1) {
          removed_cards.push_back( (1 << min_index) );
        }

        // Add the card to our hand
        hand |= (1 << min_index);
        n_added++;
#ifdef DEBUG
        std::cout << "Adding to hand   " << n_added << " " << BitOPS::to_bit_string(hand) << "\n";
#endif

        // We have our hand...up to straights
        if(n_added == 5) break;
      }

      // For this case we had a potential straight so extract a pair
      if(n_added < 5) {
        if(removed_cards.size() > 0) {
          CARD_TYPE pair = removed_cards[0];
          hand &= ~pair;
          hand_ranking = RANKING_TYPE(1) << ONE_PAIR | pair << n_bits_per_block_ranking | hand;
          return hand_ranking;
        }
        assert(false);
      }

      hand_ranking = RANKING_TYPE(1) << HIGH_CARD | hand;
      return hand_ranking;
    }

    class Evaluator27Lowball : public Evaluator {
      public:
        
        std::string get_name() const override { return "[27Lowball]"; }
   
        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {EVALUATORS::HighPoker::HandEvaluationToStringHighPoker(h.hand_rank_low), ""};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards = nullptr, const int ncommunity_cards = 0) const override {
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

        bool has_low(const HandRanking & h) const override { return true; };
        bool has_high(const HandRanking & h) const override { return false; };
        bool low_game() const override { return true; }
        bool high_game() const override { return false; }
    };

  }
}

namespace TESTS {
    
  using namespace CARDS;
  using namespace EVALUATORS::DueceToSevenLowball;

  namespace DueceToSevenLowball {

    void Test27Evaluator() {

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
