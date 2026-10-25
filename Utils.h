#ifndef UTILS_HEADER
#define UTILS_HEADER
#include <vector>
#include <algorithm>  
#include <cassert>

#include <iomanip>
#include <map>
#include <set>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include "Game.h"
#include "Equity.h"

#include "Card.h"
#include "CardCombos.h"

namespace UTILS {

  using namespace CARDS;
  using enum Card::Suits;

  //===========================================================================================
  // Canonical form of a hand when suits are interchangeable (e.g. AhKh and AsKs are the same hand):
  // the cards sorted from high to low (the ace high if ace_is_high), with the suits renamed so that the
  // string is the smallest possible, using the suits in suit_order (s, h, d, c by default) for the
  // 1st, 2nd, ... suit that appears. With ignore_suits the i-th card simply gets the i-th suit.
  //===========================================================================================
  inline std::string CanonicalHandString(const Card * cards, int n, bool ace_is_high = true, bool ignore_suits = false,
      std::array<int,4> suit_order = {SPADES, HEARTS, DIAMONDS, CLUBS}) {
    auto value = [&](const Card & c) { const int r = c.get_rank(); return r == 0 ? (ace_is_high ? 13 : 0) : r; };
    std::vector<std::pair<int,int>> best;  // (-value, suit) per card
    if(ignore_suits) {
      for(int i = 0; i < n; i++) best.push_back({-value(cards[i]), 0});
      std::sort(best.begin(), best.end());
      for(int i = 0; i < n; i++) best[i].second = i;
    } else {
      std::array<int,4> perm{0, 1, 2, 3};
      do {
        std::vector<std::pair<int,int>> key;
        for(int i = 0; i < n; i++) key.push_back({-value(cards[i]), perm[cards[i].get_suit()]});
        std::sort(key.begin(), key.end());
        if(best.empty() or key < best) best = key;
      } while(std::next_permutation(perm.begin(), perm.end()));
    }
    std::string s;
    for(auto & [v, suit] : best) {
      const int rank = -v == 13 ? 0 : -v;    // back to the rank index (0 = A)
      s += card_to_string(rank, suit_order[suit % 4]);
    }
    return s;
  }

  //===========================================================================================
  // All distinct ncards-card starting hands when suits are interchangeable, as canonical strings
  // (CanonicalHandString). 1 card: 13, 2: 169, 3: 1755, 4: 16432 (5: 134459, slow).
  // With ignore_suits only the ranks matter: 13, 91, 455, 1820.
  // (The previous hand-written 4-card version missed 1716 of the 16432 Omaha hands.)
  //===========================================================================================
  inline void generate_all_hands(std::vector<std::string> & all_combos,
      int ncards,
      bool ace_is_high = true,
      bool ignore_suits = false,
      int SUIT1 = SPADES,
      int SUIT2 = HEARTS,
      int SUIT3 = DIAMONDS,
      int SUIT4 = CLUBS) {
    if(ncards < 1 or ncards > 5) throw std::runtime_error("generate_all_hands: 1 to 5 cards");
    const std::array<int,4> suit_order{SUIT1, SUIT2, SUIT3, SUIT4};
    std::set<std::string> unique;
    std::array<Card,5> hand;
    auto rec = [&](auto && self, int pos, int start) -> void {
      if(pos == ncards) { unique.insert(CanonicalHandString(hand.data(), ncards, ace_is_high, ignore_suits, suit_order)); return; }
      for(int i = start; i < Card::NCARDS; i++) { hand[pos] = Card(i); self(self, pos + 1, i + 1); }
    };
    rec(rec, 0, 0);
    all_combos.insert(all_combos.end(), unique.begin(), unique.end());
  }

  // The fixed-size versions, kept for compatibility
  inline void generate_all_one_card_hands(std::vector<std::string> & all_combos, bool ace_is_high = true, int SUIT1 = SPADES) {
    generate_all_hands(all_combos, 1, ace_is_high, false, SUIT1);
  }
  inline void generate_all_two_card_hands(std::vector<std::string> & all_combos, bool ace_is_high = true, bool ignore_suits = false,
      int SUIT1 = SPADES, int SUIT2 = HEARTS) {
    generate_all_hands(all_combos, 2, ace_is_high, ignore_suits, SUIT1, SUIT2);
  }
  inline void generate_all_three_card_hands(std::vector<std::string> & all_combos, bool ace_is_high = true, bool ignore_suits = false,
      int SUIT1 = SPADES, int SUIT2 = HEARTS, int SUIT3 = DIAMONDS) {
    generate_all_hands(all_combos, 3, ace_is_high, ignore_suits, SUIT1, SUIT2, SUIT3);
  }
  inline void generate_all_four_card_hands(std::vector<std::string> & all_combos, bool ace_is_high = true, bool ignore_suits = false,
      int SUIT1 = SPADES, int SUIT2 = HEARTS, int SUIT3 = DIAMONDS, int SUIT4 = CLUBS) {
    generate_all_hands(all_combos, 4, ace_is_high, ignore_suits, SUIT1, SUIT2, SUIT3, SUIT4);
  }

  //===========================================================================================
  // Profit of every starting hand of NCARDS_START cards against nplayers-1 random hands, all-in preflop
  // with a pot of nplayers units (profit = share of the pot * nplayers - 1). Runs on the equity engine.
  // Prints the hands sorted by profit and returns them.
  //===========================================================================================
  template<class EVALUATOR, int NCARDS_START, int NCARDS, int NCOMMUNITY_CARDS>
    std::vector<std::pair<std::string,double>> find_best_hands_random(int nplayers = 2, int nruns = 10000, bool verbose = false) {
      static_assert(NCARDS_START <= NCARDS);
      EVALUATOR e;
      std::vector<std::string> all_combos;
      generate_all_hands(all_combos, NCARDS_START, true, not e.suits_are_relevant());

      std::vector<std::pair<std::string,double>> profit_per_hand;
      EQUITY::EquityOptions options;
      options.trials = nruns;
      options.allow_exact = false;
      for(auto & hand : all_combos) {
        std::vector<std::string> hands(nplayers, "");
        hands[0] = hand;
        auto r = EQUITY::CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY_CARDS>(hands, "", options);
        profit_per_hand.push_back({hand, r.players[0].equity * nplayers - 1.0});
        if(verbose) std::cout << "Hand " << hand << ": profit " << profit_per_hand.back().second << "\n";
      }

      std::sort(profit_per_hand.begin(), profit_per_hand.end(), [](const auto & lhs, const auto & rhs) { return lhs.second > rhs.second; });
      for(auto & [hand, profit] : profit_per_hand)
        std::cout << "Hand: " << std::setw(10) << hand << " Profit: " << std::setw(15) << profit << "\n";
      return profit_per_hand;
    }

  template<class EVALUATOR, int NCARDS_START, int NCARDS, int NCOMMUNITY_CARDS>
    void find_best_hands_evolution(int nplayers = 10, int nruns = 10000, bool verbose = false) {
      static_assert(NCARDS_START <= NCARDS);
      const bool ace_is_high = true;

      // Check if suits are relevant for the game
      EVALUATOR e;
      const bool ignore_suits = not e.suits_are_relevant();

      // Generate all the possible starting hands
      std::vector<std::string> all_combos;
      generate_all_hands(all_combos, NCARDS_START, ace_is_high, ignore_suits);

      // Transform it into a map
      std::map<std::string,std::pair<int,double>> all_hands;
      for(auto & v : all_combos) {
        all_hands[v] = {0,0.0};
      }
      std::map<std::string,std::pair<int,double>> good_hands = all_hands;
      std::map<std::string,std::pair<int,double>> bad_hands;

      // Do the evolution run
      const int nevo = 7;

      // Set up game
      GAME::Game<EVALUATOR, NCARDS, NCOMMUNITY_CARDS> g(nplayers);
      int ncards_needed_per_hand = nplayers * NCARDS + NCOMMUNITY_CARDS - NCARDS_START;

      // Evolution run
      for(int ievo = 0; ievo < nevo; ievo++) {
        std::cout << "Evolution edition n = " << ievo << " We have ngood = " << good_hands.size() << "\n";

        // Init profit to zero
        for (auto it = good_hands.begin(); it != good_hands.end() ; ++it) {
          it->second = {0,0.0};
        }

        // Loop over all good hands
        auto it_good_hands = good_hands.begin();
        int ngood = good_hands.size();
        while(it_good_hands != good_hands.end()) {

          if(verbose) std::cout << "We have " << ngood-- << " hands left\n";

          // Reset game and assign hand
          g.reset();
          g.assign_hand(0, it_good_hands->first);

          // Run n games
          for(int ir = 0; ir < nruns; ir++) {
            g.deal_cards();
            g.deal_board();

            if(verbose)
              g.print_hands();

            // We (player 0) are good
            // Player 1 is the blind hand
            // For the rest of the players fold
            // "bad" hands and count how many good ones
            // ncall count how many callers apart from blind
            int ncall = 1;
            for(int ip = 2; ip < nplayers; ip++) {
              // Look the starting hand (the first NCARDS_START cards) up by its canonical form. Before, the hand
              // string as dealt ("7d2c") was looked up among canonical strings ("7s2h") and was almost never found.
              std::string card_string = CanonicalHandString(g.get_cards(ip).data(), NCARDS_START, ace_is_high, ignore_suits);
              auto it = good_hands.find( card_string );
              if(it == good_hands.end()) {
                g.fold_player(ip);
              }
              else ncall++;
            }

            /*
            // Each player donates 0.15 to the pot
            // Then the bring-in completes 1bb and all good hands call
            double bigblind = 1.0;
            double ante = 0.15;
            double bringin = 0.3;
            int bets = 2;
            if(has_blinds) {
            pot = (1.0 + ncall) * bigblind;
            profit = -bigblind;
            }
            if(has_ante) {
            pot += nplayers * ante + (bets * 2*bigblind) * (1.0 + ncall);
            profit += -ante - (bets * 2*bigblind);
            }
             */

            // Compute share of current pot
            g.determine_player_share_of_pot(verbose);
            auto current_player_share = g.get_player_share_of_pot();

            // Add profit for the current good hand only
            double pot = 1.0 + ncall;
            double profit = -1.0 + current_player_share[0] * pot;
            //double pot = nplayers * 0.15 + (1 + ncall) * 8.0;
            //double profit = -8.15 + current_player_share[0] * pot;
            auto & data = it_good_hands->second;
            data.first++;
            data.second += profit / double(nruns);

            // Discard the cards we dealt
            g.discard_non_assigned_player_cards();
            g.discard_non_assigned_board();

            // Shuffle if needed
            if(g.get_deck_size() < ncards_needed_per_hand) {
              g.add_discards_to_deck();
              g.shuffle();
            }
          }

          // Go to next hand
          it_good_hands++;
        }

        // Recompute good hands
        for (auto it = good_hands.begin(); it != good_hands.end() ;) {
          double profit = (it->second).second;
          if (profit < 0.0) {
            bad_hands.insert(*it);
            good_hands.erase(it++);
          } else {
            ++it;
          }
        }
      }

      // Include the < 0.0 profit hands below?
      const bool include_loosing_hands = true;

      // Extract from map
      std::vector<std::pair<std::string,double>> flattened;
      flattened.reserve(good_hands.size() + bad_hands.size());
      for (auto it = good_hands.begin(); it != good_hands.end() ; ++it) {
        flattened.push_back( {it->first,(it->second).second} );
      }
      if(include_loosing_hands) {
        for (auto it = bad_hands.begin(); it != bad_hands.end() ; ++it) {
          flattened.push_back( {it->first,(it->second).second} );
        }
      }
      std::sort(flattened.begin(),flattened.end(),[](const auto & lhs, const auto & rhs) { return lhs.second > rhs.second;} );

      // Print the range
      std::cout << "==============================================================================\n";
      std::cout << " find_best_hands_evolution :: " << e.get_name() << "\n";
      std::cout << "==============================================================================\n";
      for(size_t i = 0; i < flattened.size(); i++) {
        std::string hand = flattened[i].first;
        std::cout << "Hand:   " << std::setw(5) << hand << " ";
        std::cout << "Profit: " << std::setw(8) << std::round(10000.*flattened[i].second)/10000. << " ";
        std::cout << "Rank:   " << std::setw(8) << std::round(10000.* i / double(flattened.size()))/100. << " %\n";
      }
    }

}

#endif
