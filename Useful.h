#ifndef GAMEPLAY_HEADER
#define GAMEPLAY_HEADER
#include <vector>
#include <iostream>
#include <iomanip>
#include <cassert>

#include "Game.h"
#include "DrawingStrategy.h"

namespace GAMEPLAY {

  using Card = CARDS::Card;
  template<int N>
    using Player = PLAYERS::Player<N>;
  
  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    std::vector<double> ComputeEquityRanges(
        std::vector<std::string> ranges_str = {""}, 
        std::string board = "", 
        int ntries = 1000000, 
        int n_drawing_rounds = 0,
        std::vector<std::shared_ptr<STRATEGY::DrawingStrategy>> ds_vec = {},
        bool verbose = false) {

      const int nplayers = ranges_str.size();
      GAME::Game<EVALUATOR, NCARDS, NCOMMUNITY_CARDS> g(nplayers);
  
      // Set up the ranges
      std::vector<RANGE::GenericRange> ranges(nplayers);
      for(int i = 0; i < nplayers; i++) {
        ranges[i].generate_range(ranges_str[i], NCARDS);
      }

      // For draw-games
      if(n_drawing_rounds > 0) {
        assert(ds_vec.size() == ranges_str.size());
        for(int i = 0; i < ds_vec.size(); i++)
          g.assign_drawing_strategy(i, ds_vec[i]);
      }

      // Sanity checks
      int ncards_needed_per_hand = NCOMMUNITY_CARDS + nplayers * NCARDS - board.size()/2;
      assert(board.size() / 2 <= NCOMMUNITY_CARDS and board.size() % 2 == 0);

      // The equity of each hand
      std::vector<double> player_share(nplayers,0.0);
      std::vector<double> player_win_high(nplayers,0.0);
      std::vector<double> player_tie_high(nplayers,0.0);
      std::vector<double> player_win_low(nplayers,0.0);
      std::vector<double> player_tie_low(nplayers,0.0);

      EVALUATOR e;
      const bool high_game = e.high_game(), low_game = e.low_game();

      // Run n boards. We continue to use the same deck until we have no more cards and then we 
      // shuffle it to save time on the shuffling
      for(int i = 0; i < ntries; i++) {
        if(board != "") 
          g.assign_board(board);

        // Keep track of cards added
        std::map<std::string,int> added;
        for(size_t j = 0; j < board.size()/2; j++)
          added[board.substr(2*j,2)] = 1;

        // XXX This needs to be changed... does not work in some cases
        // Draw random hands from the range until we find a valid hand
        std::vector<std::string> hands(nplayers);
        for(int j = 0; j < nplayers; j++) {
          int niter = 0;
          while(1) {
            hands[j] = ranges[j].get_random_element();
            bool present = false;
            for(int k = 0; k < hands[j].size()/2; k++) {
              auto it = added.find(hands[j].substr(2*k,2));
              present = present or it != added.end();
              if(present) break;
            }
            if(not present) {
              for(int k = 0; k < hands[j].size()/2; k++) {
                added[hands[j].substr(2*k,2)] = 1;
              }
              break;
            }
            if(niter++ == 100) throw std::runtime_error("Failed to select non-overlapping cards from ranges after 100 tries");
          }
        }

        // Assign hands
        for(int j = 0; j < nplayers; j++) {
          g.assign_hand(j,hands[j]);
        }
        
        // In case the range does not fill the whole hand
        // g.deal_cards();
        
        // Deal the board
        g.deal_board();
        if(verbose) {
          g.print_hands();
          g.print_board();
        }

        // For draw games
        for(int j = 0; j < n_drawing_rounds; j++)
          g.draw_cards();

        // Compute share of current pot
        g.determine_player_share_of_pot(verbose);
        auto current_player_share = g.get_player_share_of_pot();
        auto current_player_share_low_high = g.get_player_share_of_pot_low_high();
        for(int j = 0; j < nplayers; j++) {
          player_share[j] += current_player_share[j];
          if(low_game) {
            player_win_low[j] += current_player_share_low_high[j].first > 0.99;
            player_tie_low[j] += current_player_share_low_high[j].first > 0.0 and current_player_share_low_high[j].first < 0.51;
          }
          if(high_game) {
            player_win_high[j] += current_player_share_low_high[j].second > 0.99;
            player_tie_high[j] += current_player_share_low_high[j].second > 0.0 and current_player_share_low_high[j].second < 0.51;
          }
        }

        g.reset();
      }

      // Compute equity rounded to 2 decimal digits
      std::vector<double> equity(nplayers);
      for(int i = 0; i < nplayers; i++) {
        equity[i] = player_share[i] / double(ntries);
        equity[i] = int(10000 * equity[i]) / 10000.;
        if(high_game) {
          player_win_high[i] /= double(ntries);
          player_tie_high[i] /= double(ntries);
        }
        if(low_game) {
          player_win_low[i] /= double(ntries);
          player_tie_low[i] /= double(ntries);
        }
      }

      // Print to screen
      std::cout << "==============================================================================\n";
      std::cout << "ComputeEquityRange :: " << e.get_name() << "\n";
      std::cout << "For a scenario with " << NCARDS << " holecards and " << NCOMMUNITY_CARDS << " community cards.\n";
      std::cout << "The board has the fixed cards [" << board << "] and players have fixed holecards given below\n";
      for(int i = 0; i < nplayers; i++) {
        std::cout << "Range: [" << ranges_str[i] << "] has " << equity[i] * 100 << "% equity\n";
        if(high_game) {
          std::cout << "                     High-win: " << player_win_high[i] * 100 << "%\n";
          std::cout << "                     High-tie: " << player_tie_high[i] * 100 << "%\n";
        }
        if(low_game) {
          std::cout << "                      Low-win: " << player_win_low[i] * 100 << "%\n";
          std::cout << "                      Low-tie: " << player_tie_low[i] * 100 << "%\n";
        }
      }
      std::cout << "==============================================================================\n";
      std::cout << "\n";

      return equity;
    }


  template<class EVALUATOR, int NCARDS, int NCOMMUNITY_CARDS>
    std::vector<double> ComputeEquity(
        std::vector<std::string> hands = {""}, 
        std::string board = "", 
        int ntries = 1000000, 
        int n_drawing_rounds = 0,
        std::vector<std::shared_ptr<STRATEGY::DrawingStrategy>> ds_vec = {},
        bool verbose = false) {

      const int nplayers = hands.size();
      GAME::Game<EVALUATOR, NCARDS, NCOMMUNITY_CARDS> g(nplayers);

      // For draw-games
      if(n_drawing_rounds > 0) {
        assert(ds_vec.size() == hands.size());
        for(int i = 0; i < ds_vec.size(); i++)
          g.assign_drawing_strategy(i, ds_vec[i]);
      }

      // Sanity checks
      int ncards_needed_per_hand = NCOMMUNITY_CARDS + nplayers * NCARDS - board.size()/2;
      for(size_t i = 0; i < hands.size(); i++) {
        assert(hands[i].size() / 2 <= NCARDS and hands[i].size() % 2 == 0);
        ncards_needed_per_hand -= hands[i].size()/2;
      }
      assert(board.size() / 2 <= NCOMMUNITY_CARDS and board.size() % 2 == 0);

      // The equity of each hand
      std::vector<double> player_share(nplayers,0.0);
      std::vector<double> player_win_high(nplayers,0.0);
      std::vector<double> player_tie_high(nplayers,0.0);
      std::vector<double> player_win_low(nplayers,0.0);
      std::vector<double> player_tie_low(nplayers,0.0);

      // Assign hand
      for(int i = 0; i < nplayers; i++)
        g.assign_hand(i,hands[i]);
      if(board != "") 
        g.assign_board(board);

      EVALUATOR e;
      const bool high_game = e.high_game(), low_game = e.low_game();

      // Run n boards. We continue to use the same deck until we have no more cards and then we 
      // shuffle it to save time on the shuffling
      for(int i = 0; i < ntries; i++) {
        g.deal_cards();
        g.deal_board();
        if(verbose) {
          g.print_hands();
          g.print_board();
        }

        // For draw games
        for(int j = 0; j < n_drawing_rounds; j++)
          g.draw_cards();

        // Compute share of current pot
        g.determine_player_share_of_pot(verbose);
        auto current_player_share = g.get_player_share_of_pot();
        auto current_player_share_low_high = g.get_player_share_of_pot_low_high();
        for(int j = 0; j < nplayers; j++) {
          player_share[j] += current_player_share[j];
          if(low_game) {
            player_win_low[j] += current_player_share_low_high[j].first > 0.99;
            player_tie_low[j] += current_player_share_low_high[j].first > 0.0 and current_player_share_low_high[j].first < 0.51;
          }
          if(high_game) {
            player_win_high[j] += current_player_share_low_high[j].second > 0.99;
            player_tie_high[j] += current_player_share_low_high[j].second > 0.0 and current_player_share_low_high[j].second < 0.51;
          }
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

      // Compute equity rounded to 2 decimal digits
      std::vector<double> equity(nplayers);
      for(int i = 0; i < nplayers; i++) {
        equity[i] = player_share[i] / double(ntries);
        equity[i] = int(10000 * equity[i]) / 10000.;
        if(high_game) {
          player_win_high[i] /= double(ntries);
          player_tie_high[i] /= double(ntries);
        }
        if(low_game) {
          player_win_low[i] /= double(ntries);
          player_tie_low[i] /= double(ntries);
        }
      }

      // Print to screen
      std::cout << "==============================================================================\n";
      std::cout << "ComputeEquity :: " << e.get_name() << "\n";
      std::cout << "For a scenario with " << NCARDS << " holecards and " << NCOMMUNITY_CARDS << " community cards.\n";
      std::cout << "The board has the fixed cards [" << board << "] and players have fixed holecards given below\n";
      for(int i = 0; i < nplayers; i++) {
        std::cout << "Hand: [" << hands[i] << "] has " << equity[i] * 100 << "% equity\n";
        if(high_game) {
          std::cout << "                     High-win: " << player_win_high[i] * 100 << "%\n";
          std::cout << "                     High-tie: " << player_tie_high[i] * 100 << "%\n";
        }
        if(low_game) {
          std::cout << "                      Low-win: " << player_win_low[i] * 100 << "%\n";
          std::cout << "                      Low-tie: " << player_tie_low[i] * 100 << "%\n";
        }
      }
      std::cout << "==============================================================================\n";
      std::cout << "\n";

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
      std::vector<EVALUATORS::HandRanking> rankings;
      OnePlayerGame<EVALUATOR,NCARDS,NCOMMUNITY_CARDS>(rankings, hand, board, ntries, n_drawing_rounds, ds, verbose);

      // Check if drawing strategy is implemented or just the empty one
      // In that case no point of doing draws
      if(not ds->has_strategy()) n_drawing_rounds = 0;

      EVALUATOR e;
      const bool low_game = e.low_game(), high_game = e.high_game();
      const auto labels = e.get_ranking_labels();
      const auto lowest_scoring_class = e.get_lowest_scoring_class();
      std::vector<int> scores_high(labels.second.size(), 0);
      std::vector<int> scores_low(labels.first.size(), 0);
      std::vector<int> scores_low_extra( Card::NRANKS * scores_low.size(), 0);
      std::vector<int> scores_high_extra( Card::NRANKS * scores_high.size(), 0);

      // Process the rankings
      for(int i = 0; i < rankings.size(); i++) {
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
        for(int i = 0; i < scores_low.size(); i++) {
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
        for(int i = 0; i < scores_high.size(); i++) {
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
