#ifndef UTILS_HEADER
#define UTILS_HEADER
#include <vector>
#include <algorithm>  
#include <cassert>

#include <iomanip>
#include <map>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include "Game.h"

#include "Card.h"

namespace UTILS {

  using namespace CARDS;
  using enum Card::Suits;

  // We generate all the 13 possible 1-card hands
  inline void generate_all_one_card_hands(std::vector<std::string> & all_combos, 
      bool ace_is_high = true, int SUIT1 = SPADES) {
    int rstart = ace_is_high ? 1 : 0;
    int rend = ace_is_high ? Card::NRANKS+1 : Card::NRANKS;

    all_combos.reserve( Card::NRANKS );

    for(int r1 = rstart; r1 < rend; r1++) {
      std::string cards = card_to_string(r1, SUIT1);
      all_combos.push_back(cards);
    }
  }

  //===========================================================================================
  // We generate all the 169 possible 2 card hands (2h3s is the same as 2s3h - an offsuit 23 combo)
  // If ignore_suits then we generate the 91 distinct 2-card ranks
  // The card-strings are sorted with highest rank first
  // If ace is high then the A appears as a high card (i.e. first) and otherwise as a low-card (i.e. last)
  //===========================================================================================
  inline void generate_all_two_card_hands(std::vector<std::string> & all_combos, 
      bool ace_is_high = true, bool ignore_suits = false, int SUIT1 = SPADES, int SUIT2 = HEARTS) {
    int rstart = ace_is_high ? 1 : 0;
    int rend = ace_is_high ? Card::NRANKS+1 : Card::NRANKS;
    assert(SUIT1 != SUIT2);

    all_combos.reserve( (Card::NRANKS * Card::NRANKS) / 2);

    for(int rr1 = rstart; rr1 < rend; rr1++) {
      for(int rr2 = rr1; rr2 < rend; rr2++) {
        std::string cards;
        int r1 = rr1 == Card::NRANKS ? 0 : rr1; 
        int r2 = rr2 == Card::NRANKS ? 0 : rr2; 

        if(ignore_suits) {
          cards = card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
          all_combos.push_back(cards);
          continue;
        }

        // Here r3 >= r2 >= r1
        if(r2 == r1) {
          // Pair (cannot be suited)
          cards = card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
          all_combos.push_back(cards);
        } else {
          // No pair
          // Suited combo
          cards = card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
          all_combos.push_back(cards);

          // Offsuit combo
          cards = card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
          all_combos.push_back(cards);
        }
      }
    }
  }

  //===========================================================================================
  // We generate all the 1755 possible 3 card hands (2h3h4s is the same as 2s3s4h - a suited 23 combo + an offsuit 4)
  // If ignore_suits then we generate the 455 distinct 3-card ranks
  // The card-strings are sorted with highest rank first
  // If ace is high then the A appears as a high card (i.e. first) and otherwise as a low-card (i.e. last)
  //===========================================================================================
  inline void generate_all_three_card_hands(std::vector<std::string> & all_combos, 
      bool ace_is_high = true, bool ignore_suits = false, int SUIT1 = SPADES, int SUIT2 = HEARTS, int SUIT3 = DIAMONDS) {
    int rstart = ace_is_high ? 1 : 0;
    int rend = ace_is_high ? Card::NRANKS+1 : Card::NRANKS;
    assert(SUIT1 != SUIT2 and SUIT1 != SUIT3 and SUIT2 != SUIT3);

    all_combos.reserve( (Card::NRANKS * Card::NRANKS * Card::NRANKS) / 6);

    for(int rr1 = rstart; rr1 < rend; rr1++) {
      for(int rr2 = rr1; rr2 < rend; rr2++) {
        for(int rr3 = rr2; rr3 < rend; rr3++) {
          std::string cards;
          int r1 = rr1 == Card::NRANKS ? 0 : rr1; 
          int r2 = rr2 == Card::NRANKS ? 0 : rr2; 
          int r3 = rr3 == Card::NRANKS ? 0 : rr3; 

          if(ignore_suits) {
            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
            all_combos.push_back(cards);
            continue;
          }

          // Here r3 >= r2 >= r1
          if(r3 == r2 and r2 == r1) {
            // Trips
            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
            all_combos.push_back(cards);
          } else if(r3 == r2) {
            // Pair
            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT1);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
            all_combos.push_back(cards);

          } else if(r2 == r1) {
            // Pair
            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
            all_combos.push_back(cards);
          } else {
            // No pair
            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT1);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT2);
            all_combos.push_back(cards);

            cards = card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
            all_combos.push_back(cards);
          }
        }
      }
    }
  }

  //===========================================================================================
  // We generate all the 14716 possible 4 card hands (2h3h4s5d6d is the same as 2s3s4h5c6c - a suited 23, a suit 56 + an offsuit 4)
  // If ignore_suits then we generate the 1820 distinct 4-card ranks
  // The card-strings are sorted with highest rank first
  // If ace is high then the A appears as a high card (i.e. first) and otherwise as a low-card (i.e. last)
  //===========================================================================================
  inline void generate_all_four_card_hands(std::vector<std::string> & all_combos, 
      bool ace_is_high = true, bool ignore_suits = false, int SUIT1 = SPADES, int SUIT2 = HEARTS, int SUIT3 = DIAMONDS, int SUIT4 = CLUBS) {
    int rstart = ace_is_high ? 1 : 0;
    int rend = ace_is_high ? Card::NRANKS+1 : Card::NRANKS;
    assert(SUIT1 != SUIT2 and SUIT1 != SUIT3 and SUIT1 != SUIT4 and SUIT2 != SUIT3 and SUIT2 != SUIT4 and SUIT3 != SUIT4);

    all_combos.reserve( (Card::NRANKS * Card::NRANKS * Card::NRANKS * Card::NRANKS) / 24);

    for(int rr1 = rstart; rr1 < rend; rr1++) {
      for(int rr2 = rr1; rr2 < rend; rr2++) {
        for(int rr3 = rr2; rr3 < rend; rr3++) {
          for(int rr4 = rr3; rr4 < rend; rr4++) {
            std::string cards;
            int r1 = rr1 == Card::NRANKS ? 0 : rr1; 
            int r2 = rr2 == Card::NRANKS ? 0 : rr2; 
            int r3 = rr3 == Card::NRANKS ? 0 : rr3; 
            int r4 = rr4 == Card::NRANKS ? 0 : rr4; 

            if(ignore_suits) {
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              continue;
            }

            // Here r4 >= r3 >= r2 >= r1
            if(r4 == r3 and r3 == r2 and r2 == r1) {
              // Quads
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
            } else if(r4 == r3 and r3 == r2) {
              // Trips
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
            } else if(r3 == r2 and r2 == r1) {
              // Trips
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
            } else if(r4 == r3 and r2 == r1) {
              // Two pair
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
            } else if(r4 == r3) {
              // One pair
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
            } else if(r3 == r2) {
              // One pair
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
            } else if(r2 == r1) {
              // One pair
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
            } else {
              // No pairs
              // 4-suited
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              // 3-suited
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT2) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              // Double suited
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT2);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              // Single suited
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT2) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT2) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT3);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT2) + card_to_string(r3, SUIT1) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              cards = card_to_string(r4, SUIT2) + card_to_string(r3, SUIT3) + card_to_string(r2, SUIT1) + card_to_string(r1, SUIT1);
              all_combos.push_back(cards);
              // Rainbow
              cards = card_to_string(r4, SUIT1) + card_to_string(r3, SUIT2) + card_to_string(r2, SUIT3) + card_to_string(r1, SUIT4);
              all_combos.push_back(cards);
            }
          }
        }
      }
    }
  }

  //===========================================================================================
  // We generate all the possible hands (suit combinations so 2h3s is the same as 2s3h) of ncards
  // If ignore_suits then its all the possible combination of just ranks with arbitrary suits
  //===========================================================================================
  inline void generate_all_hands(std::vector<std::string> & all_combos, 
      int ncards,
      bool ace_is_high = true, 
      bool ignore_suits = false,
      int SUIT1 = SPADES,
      int SUIT2 = HEARTS,
      int SUIT3 = DIAMONDS,
      int SUIT4 = CLUBS) {
    switch(ncards) {
      case 1:
        generate_all_one_card_hands(all_combos, ace_is_high, SUIT1);
        return;
      case 2:
        generate_all_two_card_hands(all_combos, ace_is_high, ignore_suits, SUIT1, SUIT2);
        return;
      case 3:
        generate_all_three_card_hands(all_combos, ace_is_high, ignore_suits, SUIT1, SUIT2, SUIT3);
        return;
      case 4:
        generate_all_four_card_hands(all_combos, ace_is_high, ignore_suits, SUIT1, SUIT2, SUIT3, SUIT4);
        return;
      default:
        throw std::runtime_error("generate_all_hands only implemented for 1,2,3 and 4 cards");
    }
  }

  template<class EVALUATOR, int NCARDS_START, int NCARDS, int NCOMMUNITY_CARDS>
    void find_best_hands_random(int nplayers = 2, int nruns = 10000, bool verbose = false) {
      static_assert(NCARDS_START <= NCARDS);
      const bool ace_is_high = true;

      // Check if suits are relevant for the game
      EVALUATOR e;
      const bool ignore_suits = not e.suits_are_relevant();

      // Generate all the possible starting hands
      std::vector<std::string> all_combos;
      generate_all_hands(all_combos, NCARDS_START, ace_is_high, ignore_suits);

      // Set up game
      GAME::Game<EVALUATOR, NCARDS, NCOMMUNITY_CARDS> g(nplayers);
      int ncards_needed_per_hand = nplayers * NCARDS + NCOMMUNITY_CARDS - NCARDS_START;

      // Profit for each hand
      std::vector<std::pair<std::string,double>> profit_per_hand(all_combos.size());

      for(int i = 0; i < all_combos.size(); i++) {
        profit_per_hand[i].first = all_combos[i];
        profit_per_hand[i].second = 0.0;

        // Reset game and assign hand
        g.reset();
        g.assign_hand(0, all_combos[i]);

        // Run n games
        for(int ir = 0; ir < nruns; ir++) {
          g.deal_cards();
          g.deal_board();

          if(verbose)
            g.print_hands();

          // Compute share of current pot
          g.determine_player_share_of_pot(verbose);
          auto current_player_share = g.get_player_share_of_pot();
          double profit = (-1.0 + current_player_share[0] * nplayers) / double(nruns);
          profit_per_hand[i].second += profit;

          // Discard the cards we dealt
          g.discard_non_assigned_player_cards();
          g.discard_non_assigned_board();

          // Shuffle if needed
          if(g.get_deck_size() < ncards_needed_per_hand) {
            g.add_discards_to_deck();
            g.shuffle();
          }
        }
      }

      // Sort by profit
      std::sort(profit_per_hand.begin(), profit_per_hand.end(), [](const auto & lhs, const auto & rhs) { return lhs.second > rhs.second; });

      for(int i = 0; i < profit_per_hand.size(); i++) {
        std::cout << "Hand: " << std::setw(10) << profit_per_hand[i].first << " Profit: " << std::setw(15) << profit_per_hand[i].second << "\n";
      }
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
              std::string card_string = g.get_hand_string(ip);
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

  inline void CombinationUtil(
      int ind,
      int r, 
      std::vector<int> &temp_data,
      std::vector<std::vector<int>> &result, 
      std::vector<int> &arr) {
    int n = arr.size();
    if (int(temp_data.size()) == r) {
      result.push_back(temp_data);
      return;
    }
    // If no more elements are left to put in data
    if (ind >= n) return;
    // Include the current element
    temp_data.push_back(arr[ind]);
    // Recur for next elements
    CombinationUtil(ind + 1, r, temp_data, result, arr);
    // Backtrack to find other combinations
    temp_data.pop_back();
    // Exclude the current element and move to the next
    CombinationUtil(ind + 1, r, temp_data, result, arr);
  }

  inline void sort_combo(std::vector<Card> & combo, bool ace_high, bool sort_high_to_low) {
    std::sort(combo.begin(),combo.end(),
        [&](const auto & lhs, const auto & rhs){
        auto r1 = lhs.get_rank(), r2 = rhs.get_rank();
        if(ace_high and r1 == 0) r1 += 13;
        if(ace_high and r2 == 0) r2 += 13;
        // Equal ranks: break the tie by suit so that every combo has exactly one string
        // (otherwise e.g. AcAd and AdAc both end up in a range and pairs get double weight)
        if(r1 == r2) return lhs.get_suit() < rhs.get_suit();
        // Sort highest to lowest
        return sort_high_to_low ? r1 > r2 : r1 < r2;
        });
  }

  inline std::vector<std::vector<int>> GenerateAllCombinations(std::vector<int> &arr, int r) {
    std::vector<std::vector<int>> result;
    std::vector<int> temp_data;
    // Reserve some memory to avoid reallocs
    temp_data.reserve(r);
    // We reserve (n choose r) elements for result
    // n choose r = prod_{i<r} (n-i)/(i+1)
    double nmax = 1;
    const int n = arr.size();
    for(int i = 0; i < r; i++)
      nmax *= (n-i)/double(i+1);
    result.reserve(size_t(1.01 * nmax));
    CombinationUtil(0, r, temp_data, result, arr);
    return result;
  }

  //===============================================
  // Generate all combinations of ncards cards
  //===============================================
  inline void generate_all_hands(
      std::vector<std::vector<Card>> & all_combos, 
      int ncards, 
      bool sort_high_to_low = true, 
      bool ace_high = true,
      bool generate_all_permutations = false) { 

    all_combos.clear();

    // If suit does not matter than we can loop over 0...12 instead and add 13 for cards 
    std::vector<std::vector<int>> all_permutations;
    size_t nperm = 1;
    if(generate_all_permutations) {
      // Make a list 0..ncards-1
      std::vector<int> xx(ncards);
      std::iota(xx.begin(), xx.end(), 0);
      for(int i = 1; i <= ncards; i++) nperm *= i;
      all_permutations.reserve(nperm);
      all_permutations.push_back(xx);
      while (std::next_permutation(xx.begin(), xx.end())){
        all_permutations.push_back(xx);
      }
      assert(all_permutations.size() == nperm); 
    }

    // Make a list of 0..51
    std::vector<int> vv(Card::NCARDS);
    std::iota(vv.begin(), vv.end(), 0);

    // Generate list of all ncard combinations of ints from the list above
    auto all_combos_int = GenerateAllCombinations(vv, ncards);

    // Turn the ints into cards
    all_combos.reserve(all_combos_int.size());
    for(size_t i = 0; i < all_combos_int.size(); i++) {
      std::vector<Card> combo(ncards);
      for(int j = 0; j < ncards; j++) {
        combo[j] = Card(all_combos_int[i][j]);
      }

      if(generate_all_permutations) {
        // Here we add all the possible permutations of the selected cards
        for(size_t k = 0; k < nperm; k++) {
          std::vector<Card> new_combo(ncards);
          for(int l = 0; l < ncards; l++) {
            new_combo[l] = combo[ all_permutations[k][l] ];
          }
          all_combos.push_back(new_combo);
        }
      } else {
        // Sort and add combo
        sort_combo(combo, ace_high, sort_high_to_low);
        all_combos.push_back(combo);
      }
    }
  }
}

#endif
