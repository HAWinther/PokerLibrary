#ifndef USEFUL_HEADER
#define USEFUL_HEADER
#include <vector>
#include <cstdint>
#include <cmath>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <iostream>
#include <iomanip>
#include <cassert>

#include "Game.h"
#include "DrawingStrategy.h"
#include "Range.h"
#include "Equity.h"

namespace GAMEPLAY {

  using Card = CARDS::Card;
  template<int N>
    using Player = PLAYERS::Player<N>;
  
  //=====================================================================================
  // The original equity functions, kept for compatibility. They now run on the equity engine in
  // Equity.h (exact when cheap, otherwise Monte Carlo on all cores) and print the same report as before.
  // For new code use EQUITY::CalculateEquity / EQUITY::CalculateRangeEquity, which return the results
  // (with standard errors) instead of printing them.
  // `verbose` (printing every simulated hand) is no longer supported and is ignored.
  //=====================================================================================
  namespace detail {
    inline void PrintLegacyEquityReport(const std::string & title, const std::string & what, const EQUITY::EquityResult & r,
        const std::vector<std::string> & labels, const std::vector<double> & equity, int ncards, int ncommunity,
        const std::string & board, bool high_game, bool low_game) {
      std::cout << "==============================================================================\n";
      std::cout << title << " :: " << r.game << "\n";
      std::cout << "For a scenario with " << ncards << " holecards and " << ncommunity << " community cards.\n";
      std::cout << "The board has the fixed cards [" << board << "] and players have fixed holecards given below\n";
      std::cout << (r.exact ? "Exact enumeration of " : "Monte Carlo with ") << r.showdowns << " showdowns\n";
      for(size_t i = 0; i < r.players.size(); i++) {
        std::cout << what << ": [" << labels[i] << "] has " << equity[i] * 100 << "% equity";
        if(not r.exact) std::cout << " (+- " << r.players[i].std_error * 100 << "%)";
        std::cout << "\n";
        if(high_game) {
          std::cout << "                     High-win: " << r.players[i].win_high * 100 << "%\n";
          std::cout << "                     High-tie: " << r.players[i].tie_high * 100 << "%\n";
        }
        if(low_game) {
          std::cout << "                      Low-win: " << r.players[i].win_low * 100 << "%\n";
          std::cout << "                      Low-tie: " << r.players[i].tie_low * 100 << "%\n";
        }
      }
      std::cout << "==============================================================================\n\n";
    }

    // Equity truncated to 4 decimals, as the old functions returned it
    inline std::vector<double> LegacyEquityVector(const EQUITY::EquityResult & r) {
      std::vector<double> equity;
      for(auto & p : r.players) equity.push_back(int(10000 * p.equity) / 10000.);
      return equity;
    }
  }

  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    std::vector<double> ComputeEquityRanges(
        std::vector<std::string> ranges_str = {""}, 
        std::string board = "", 
        int ntries = 1000000, 
        int n_drawing_rounds = 0,
        std::vector<std::shared_ptr<STRATEGY::DrawingStrategy>> ds_vec = {},
        [[maybe_unused]] bool verbose = false) {
      std::vector<EQUITY::HandSpec> specs;
      for(auto & r : ranges_str) specs.push_back(EQUITY::HandSpec::Range(r, NCARDS));
      EQUITY::EquityOptions options;
      options.trials = ntries;
      options.n_drawing_rounds = n_drawing_rounds;
      options.strategies = ds_vec;
      auto r = EQUITY::CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY_CARDS>(specs, board, options);
      auto equity = detail::LegacyEquityVector(r);
      EVALUATOR e;
      detail::PrintLegacyEquityReport("ComputeEquityRange", "Range", r, ranges_str, equity, NCARDS, NCOMMUNITY_CARDS,
          board, e.high_game(), e.low_game());
      return equity;
    }

  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    std::vector<double> ComputeEquity(
        std::vector<std::string> hands = {""}, 
        std::string board = "", 
        int ntries = 1000000, 
        int n_drawing_rounds = 0,
        std::vector<std::shared_ptr<STRATEGY::DrawingStrategy>> ds_vec = {},
        [[maybe_unused]] bool verbose = false) {
      EQUITY::EquityOptions options;
      options.trials = ntries;
      options.n_drawing_rounds = n_drawing_rounds;
      options.strategies = ds_vec;
      auto r = EQUITY::CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY_CARDS>(hands, board, options);
      auto equity = detail::LegacyEquityVector(r);
      EVALUATOR e;
      detail::PrintLegacyEquityReport("ComputeEquity", "Hand", r, hands, equity, NCARDS, NCOMMUNITY_CARDS,
          board, e.high_game(), e.low_game());
      return equity;
    }

  // This method runs the game for a fixed (or partial or empty) hand and a fixed (or partial or empty) board
  // It evaluates the final hand and stores it in rankings
  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    void OnePlayerGame(
        std::vector<EVALUATORS::HandRanking> & rankings, 
        std::string hand = "", 
        std::string board = "", 
        int ntries = 100000, 
        int n_drawing_rounds = 0,
        std::shared_ptr<STRATEGY::DrawingStrategy> ds = STRATEGY::EmptyDrawingStrategy,
        bool verbose = false){

      // Sanity checks
      assert(hand.size() % 2 == 0 and hand.size()/2 <= NCARDS);
      assert(board.size() % 2 == 0 and board.size()/2 <= NCOMMUNITY_CARDS);

      // Set up game
      const int nplayers = 1;
      GAME::Game<EVALUATOR, NCARDS, NCOMMUNITY_CARDS> g(nplayers);

      // Is it a draw game? Then assign the drawing strategy
      if(n_drawing_rounds > 0) {
        g.assign_drawing_strategy(0, ds);
      }

      // Assign hand and board
      if(hand != "") 
        g.assign_hand(0,hand);
      if(board != "") 
        g.assign_board(board);

      // How many cards we need per round
      const int ncards_needed_per_hand = (NCARDS - hand.size()/2) + (NCOMMUNITY_CARDS - board.size()/2);

      // Allocate memory for results
      rankings.clear();
      rankings.reserve(ntries);

      // Run n boards. We continue to use the same deck until we have no more cards and then we 
      // shuffle it to save time on the shuffling
      for(int i = 0; i < ntries; i++) {
        g.deal_cards();
        g.deal_board();
      
        // For draw games
        for(int j = 0; j < n_drawing_rounds; j++) {
          g.draw_cards();
        }

        g.compute_hand_ranking(0);
        if(verbose) {
          g.print_hands();
          g.print_hand_ranking(0);
        }

        // Store the ranking
        rankings.push_back( g.get_hand_ranking(0) );

        // In a draw game the drawing strategy reorders and replaces cards, so the "assigned" cards are no
        // longer at the front of the hand: start the next hand from scratch (before, the next hand started
        // from whatever cards were left in those positions)
        if(n_drawing_rounds > 0) {
          g.reset();
          if(hand != "") g.assign_hand(0, hand);
          if(board != "") g.assign_board(board);
          continue;
        }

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

  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    void ProbabillityOfGettingRank(
        std::string hand = "", 
        std::string board = "", 
        int ntries = 1000000, 
        int n_drawing_rounds = 0,
        std::shared_ptr<STRATEGY::DrawingStrategy> ds = STRATEGY::EmptyDrawingStrategy,
        bool verbose = false){
      // Without a real drawing strategy there is no point in drawing (checked *before* simulating;
      // it used to be checked afterwards, so the draws had already been made)
      if(not ds->has_strategy()) n_drawing_rounds = 0;

      std::vector<EVALUATORS::HandRanking> rankings;
      OnePlayerGame<EVALUATOR,NCARDS,NCOMMUNITY_CARDS>(rankings, hand, board, ntries, n_drawing_rounds, ds, verbose);

      EVALUATOR e;
      const bool low_game = e.low_game(), high_game = e.high_game();
      const auto labels = e.get_ranking_labels();
      const auto lowest_scoring_class = e.get_lowest_scoring_class();
      std::vector<int> scores_high(labels.second.size(), 0);
      std::vector<int> scores_low(labels.first.size(), 0);
      std::vector<int> scores_low_extra( Card::NRANKS * scores_low.size(), 0);
      std::vector<int> scores_high_extra( Card::NRANKS * scores_high.size(), 0);

      // Process the rankings
      for(int i = 0; i < int(rankings.size()); i++) {
        if(low_game and e.has_low(rankings[i])) {
          int scoring_class_low = BitOPS::get_highest_set_bit_index(rankings[i].hand_rank_low) - lowest_scoring_class.first;
          scores_low[scoring_class_low]++;
          int rank = e.extract_principal_ranks_of_scoring_class(rankings[i]).first;
          scores_low_extra[ rank + Card::NRANKS * scoring_class_low ]++;
        }
        if(high_game and e.has_high(rankings[i])) {
          int scoring_class_high = BitOPS::get_highest_set_bit_index(rankings[i].hand_rank_high) - lowest_scoring_class.second;
          scores_high[scoring_class_high]++;
          int rank = e.extract_principal_ranks_of_scoring_class(rankings[i]).second;
          scores_high_extra[ rank + Card::NRANKS * scoring_class_high ]++;
        }
      }

      // Print the rankings
      if(low_game) {
        std::cout << "\n===========================================\n";
        std::cout << "Low-component frequencies for " << e.get_name() << ":\n";
        std::cout << "===========================================\n";
        for(int i = 0; i < int(scores_low.size()); i++) {
          if(scores_low[i] == 0) continue;
          std::cout << "Ranking " << std::setw(15) << labels.first[i] << " ";
          std::cout << std::setw(10) << std::round(10000. * scores_low[i] / double(rankings.size())) / 100. << " %\n";
          int sum = 0;
          for(int j = 0; j < Card::NRANKS; j++) 
            sum += scores_low_extra[ j + Card::NRANKS * i ];
          if(sum > 0) {
            std::cout << "   Relative frequencies of ranking (principal rank): \n";
            for(int j = 0; j < Card::NRANKS; j++) {
              if(scores_low_extra[ j + Card::NRANKS * i ] == 0) continue;
              std::cout << "   - Rank " << CARDS::rank_to_char(j) << " ";
              std::cout << std::setw(10) << std::round(10000. * scores_low_extra[ j + Card::NRANKS * i ] / sum) / 100. << " %\n";
            }
            std::cout << "\n";
          }
        }
      }
      if(high_game) {
        std::cout << "\n===========================================\n";
        std::cout << "High-component frequencies for " << e.get_name() << ":\n";
        std::cout << "===========================================\n";
        for(int i = 0; i < int(scores_high.size()); i++) {
          if(scores_high[i] == 0) continue;
          std::cout << "Ranking " << std::setw(15) << labels.second[i] << " ";
          std::cout << std::setw(10) << std::round(10000. * scores_high[i] / double(rankings.size())) / 100. << " %\n";
          int sum = 0;
          for(int j = 0; j < Card::NRANKS; j++) 
            sum += scores_high_extra[ j + Card::NRANKS * i ];
          if(sum > 0) {
            std::cout << "   Relative frequencies of ranking (principal rank): \n";
            for(int j = 1; j < Card::NRANKS + 1; j++) {
              if(scores_high_extra[ j + Card::NRANKS * i ] == 0) continue;
              std::cout << "   - Rank " << CARDS::rank_to_char(j %  Card::NRANKS) << " ";
              std::cout << std::setw(10) << std::round(10000. * scores_high_extra[ j + Card::NRANKS * i ] / sum) / 100. << " %\n";
            }
            std::cout << "\n";
          }
        }
      }
    }
}

#endif
