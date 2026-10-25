#ifndef GAME_HEADER
#define GAME_HEADER

#include <array>
#include <iostream>
#include <vector>
#include <cassert>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "Deck.h"
#include "Player.h"
#include "Evaluator.h"
#include "DrawingStrategy.h"
#include "Showdown.h"

namespace GAME {

  // Type definitions used below
  template<int N>
    using Player = PLAYERS::Player<N>;
  using Card = CARDS::Card;
  using DrawingStrategy = STRATEGY::DrawingStrategy;
  using Deck = CARDS::Deck;
  using HandRanking = EVALUATORS::HandRanking;

  template<class EVALUATOR, int NCARDS, int NCOMMUNITYCARDS>
    class Game {
      private:

        Deck deck;
        std::vector<Player<NCARDS>> players;
        int nplayers;

        // For draw-games
        int i_drawing_round = 0;
        int i_last_drawing_round = 3;

        // Contains the game rules
        EVALUATOR eval;

        // Common cards for all players
        std::vector<Card> community_cards;

        // This is a book-keeping tool to allow us to quickly
        // run MCMC sims with the same board. We assign parts of the board once
        // and then deal and clear the rest of the cards every time
        int nassigned_community_cards{};

        // This is a book-keeping tool to allow us to quickly
        // run MCMC sims with the same hand. We assign cards once
        // and then deal and clear the rest of the cards every time
        std::vector<int> nassigned_player_cards{};

        // The share of the pot belonging to each player
        std::vector<double> player_share_of_pot;
        std::vector<std::pair<double,double>> player_share_of_pot_low_high;

        // Book-keeping
        bool has_low{};
        bool has_high{};

      public:

        Player<NCARDS> & get_player(int iplayer) { return players[iplayer]; }

        std::array<Card, NCARDS> & get_cards(int iplayer) {
          return players[iplayer].get_cards();
        }

        auto get_player_share_of_pot() const { return player_share_of_pot; }
        auto get_player_share_of_pot_low_high() const { return player_share_of_pot_low_high; }

        // Set how many drawing rounds there ate
        void set_n_drawing_rounds(int n) { 
          i_drawing_round = 0;
          i_last_drawing_round = n; 
        }

        // Get how many assigned cards a player has
        int get_nassigned(int iplayer) {
          if(iplayer < 0 or iplayer >= nplayers) throw std::runtime_error("GAME::get_nassigned Error iplayer too large");
          return nassigned_player_cards[iplayer];
        }

        Game(int n) : nplayers(n) {
          players.resize(n);
          deck.shuffle();
          community_cards.reserve(NCOMMUNITYCARDS);
          nassigned_player_cards = std::vector<int>(n,0);
          player_share_of_pot.clear();
          player_share_of_pot_low_high.clear();
          i_drawing_round = 0;
        }

        Deck & get_deck() { return deck; }

        // Assigns a drawing-strategy for draw-games to the player
        void assign_drawing_strategy(int iplayer, std::shared_ptr<DrawingStrategy> strategy){ 
          players[iplayer].assign_drawing_strategy(strategy);
        }

        // Discard dead cards from the deck
        void discard_dead_cards(std::string cards) {
          if(cards.size() == 0) return;
          assert(cards.size() % 2 == 0);
          int ncards = cards.size() / 2;
          for(int i = 0; i < ncards; i++) {
            Card c{cards.substr(2*i,2)};
            deck.remove_card(c);
          }
        }

        void assign_hand(int iplayer, std::string hand) {
          if(hand == "") return;
          int ncards = hand.size() / 2;
          assert(hand.size() <= 2 * NCARDS);
          for(int i = 0; i < ncards; i++) {
            Card c{hand.substr(2*i,2)};
            players[iplayer].assign_card(c);
            deck.remove_card(c);
          }
          assert(iplayer < int(nassigned_player_cards.size()));
          nassigned_player_cards[iplayer] = ncards;
        }

        void assign_board(std::string board){
          const int ncards = board.size() / 2;
          if(ncards > NCOMMUNITYCARDS) 
            throw std::runtime_error("GAME::assign_board The board given has too many cards");
          for(int i = 0; i < ncards; i++) {
            Card c{board.substr(2*i,2)};
            community_cards.push_back(c);
            deck.remove_card(c);
          }
          nassigned_community_cards = ncards;
        }

        // Assign a hand to a player from a given set of cards. We then remove the same cards from the deck
        void assign_hand(int player_index, Player<NCARDS> & h) {
          if(player_index < 0 or player_index >= nplayers) {
            throw std::runtime_error("GAME::assign_hand Player do not exist so cannot assign hand");
          }
          players[player_index] = h;

          auto cards = h.get_cards();
          for(auto & c : cards) {
            deck.remove_card(c);
          }
        }

        // The draw_cards method returns how many cards to draw and make sure these are at the end of the hand
        bool draw_cards() {
#ifdef DEBUG_GAME
          std::cout << "GAME::draw_cards Drawing round " << i_drawing_round+1 << " / " << i_last_drawing_round << "\n";
#endif
          if(i_drawing_round == i_last_drawing_round) {
            i_drawing_round = 0;
            return false;
          }

          for(int i = 0; i < nplayers; i++) {
            int cards_to_keep = players[i].draw_cards(i_drawing_round);
            int cards_to_draw = NCARDS - cards_to_keep;
#ifdef DEBUG_GAME
            std::cout << "GAME::draw_cards Player " << i << " Wants to keep " << cards_to_keep << " cards\n";
            players[i].print_hand();
#endif
            while(cards_to_draw-- > 0) {
              auto card = players[i].fold_last_card();
#ifdef DEBUG_GAME
              std::cout << "GAME::draw_cards Player " << i << " discards " << card.get_card_string() << "\n";
#endif
              deck.discard_card(card);
            }
            cards_to_draw = NCARDS - cards_to_keep;

            while(cards_to_draw-- > 0) {
              players[i].assign_card( deck.deal_card() );
            }
#ifdef DEBUG_GAME
            players[i].print_hand();
#endif
          }
          i_drawing_round++;

          // More drawing rounds left?
          return i_drawing_round < i_last_drawing_round;
        }

        // Deal the cards to the players. If the player has been assigned cards already it only deals
        // the remaining cards
        void deal_cards(){
          if(nplayers == 0) return;
          const int ncards_per_hand = players[0].get_ncards();
          for(int i = 0; i < nplayers; i++) {
            while(players[i].get_ncards_dealt() < ncards_per_hand) {
#ifdef DEBUG_GAME
              std::cout << "GAME::deal_cards Dealing card to " << i << " n = " << players[i].get_ncards_dealt() << " < " << ncards_per_hand << "\n";
#endif
              players[i].assign_card( deck.deal_card() );
            }
#ifdef DEBUG_GAME
            std::cout << "GAME::deal_cards Done dealing iplayer = " << i << "\n";
            players[i].print_hand();
#endif
          }
        }

        void deal_next_card(int iplayer, int ncards = 1) {
          if(nplayers == 0) return;
          const int ncards_per_hand = players[iplayer].get_ncards();
          while(players[iplayer].get_ncards_dealt() < ncards_per_hand and --ncards >= 0) {
            players[iplayer].assign_card( deck.deal_card() );
          }
        }

        void fold_player(int player_index) {
          if(player_index < 0 or player_index >= nplayers) {
            throw std::runtime_error("GAME::fold_player Player do not exist so cannot fold");
          }

          // Check if already folded
          if(players[player_index].get_ncards_dealt() == 0) return;

          // Loop over cards in hand and discard them from the deck
          auto & cards = players[player_index].get_cards();
          for(auto & card : cards) {
            deck.discard_card(card);
          }
          players[player_index].fold();
        }

        // XXX
        void soft_reset() {
          player_share_of_pot.clear();
          player_share_of_pot_low_high.clear();
        }

        void reset(){
          for(int i = 0; i < nplayers; i++)
            fold_player(i);
          deck.init();
          deck.shuffle();
          community_cards.clear();
          nassigned_community_cards = 0;
          nassigned_player_cards = std::vector<int>(nplayers,0);
          i_drawing_round = 0;
          player_share_of_pot.clear();
          player_share_of_pot_low_high.clear();
        }

        // Clears the board by discaring the cards and then adding them back to the deck
        void discard_board(){
          for(int i = 0; i < community_cards.size(); i++)
            deck.discard_card(community_cards[i]);
          community_cards.clear();
          nassigned_community_cards = 0;
        }

        // Clear the part of the board that was not assigned by hand
        // NB: don't use this for draw-games as the cards we started with might have changed
        void discard_non_assigned_board(){
          for(int i = nassigned_community_cards; i < NCOMMUNITYCARDS; i++){
            deck.discard_card(community_cards.back());
            community_cards.pop_back();
          }
        }

        // Deal with the deck
        void shuffle() { deck.shuffle(); }
        int get_deck_size() { return deck.get_size(); }
        void add_discards_to_deck() { deck.add_discards_to_deck(); }

        // Discard player card that was not assigned by hand
        void discard_non_assigned_player_cards(){
          for(int i = 0; i < nplayers; i++) {
            while(players[i].get_ncards_dealt() > nassigned_player_cards[i]){
              auto c = players[i].fold_last_card();
              deck.discard_card(c);
            }
          }
          i_drawing_round = 0;
        }

        // Print the hands we have
        void print_hands(){
          for(int i = 0; i < nplayers; i++) {
            std::cout << "Player " << std::to_string(i+1) << ":\n";
            if(players[i].has_cards()) 
              players[i].print_hand();
            else
              std::cout << "Player is folded\n";
          }
        }

        std::string get_hand_string(int iplayer) {
          return players[iplayer].get_hand_string();
        }

        // Print the board (if we have community cards)
        void print_board() {
          if(NCOMMUNITYCARDS == 0) return;
          std::cout << "Board: [ ";
          for(size_t i = 0; i < community_cards.size(); i++)
            std::cout << community_cards[i].get_card_string() << " ";
          std::cout << "]\n";
        }

        void deal_board() {
          if(community_cards.size() == NCOMMUNITYCARDS)
            return;
          for(size_t i = community_cards.size(); i < NCOMMUNITYCARDS; i++){
            community_cards.push_back(deck.deal_card());
          }
        }

        void compute_hand_ranking(int iplayer) {
          constexpr int ncards_per_hand = Player<NCARDS>::get_ncards();
          const int ncommunity_cards = community_cards.size();

          std::vector<Card> cards(ncards_per_hand + ncommunity_cards);
          for(int i = 0; i < ncards_per_hand; i++)
            cards[i] = players[iplayer].get_card_copy(i);
          for(int i = 0; i < ncommunity_cards; i++)
            cards[ncards_per_hand + i] = community_cards[i];

          HandRanking h = eval.compute_hand_ranking(cards.data(), ncards_per_hand, cards.data() + ncards_per_hand, ncommunity_cards);
          players[iplayer].assign_hand_ranking(h); 
        }

        void print_hand_ranking(int iplayer) {
          auto str = eval.HandEvaluationToString(players[iplayer].get_hand_ranking());
          if(has_low)
            std::cout << "Player[" << iplayer << "] LowHand: " << str.first<< "\n";
          if(has_high)
            std::cout << "Player[" << iplayer << "] HighHand: " << str.second << "\n";
        }

        const HandRanking & get_hand_ranking(int iplayer) { 
          return players[iplayer].get_hand_ranking(); 
        }

        void determine_player_share_of_pot(bool print){

          // Compute hand rankings
          for(int i = 0; i < nplayers; i++) {
            if(players[i].has_cards())
              compute_hand_ranking(i);
          }

          // Split the pot (shared with the equity engine, see Showdown.h)
          std::vector<HandRanking> rankings(nplayers);
          std::unique_ptr<bool[]> active(new bool[nplayers]);
          for(int i = 0; i < nplayers; i++) {
            rankings[i] = players[i].get_hand_ranking();
            active[i] = players[i].has_cards();
          }
          std::vector<double> total(nplayers), low(nplayers), high(nplayers);
          SHOWDOWN::SplitPot(eval, rankings.data(), active.get(), nplayers,
              total.data(), low.data(), high.data());
          player_share_of_pot = total;
          player_share_of_pot_low_high.resize(nplayers);
          has_low = false, has_high = false;
          for(int i = 0; i < nplayers; i++) {
            player_share_of_pot_low_high[i] = {low[i], high[i]};
            has_low = has_low or (active[i] and eval.has_low(rankings[i]));
            has_high = has_high or (active[i] and eval.has_high(rankings[i]));
          }

#ifdef DEBUG_GAME
          // Sanity check
          double sum = 0.0;
          for(int i = 0; i < nplayers; i++)
            sum += player_share_of_pot[i];
          if(fabs(sum - 1.0) > 1e-3) {
            for(int i = 0; i < nplayers; i++) {
              std::cout << "Player " << i << " gets " << player_share_of_pot[i] << "\n";
              if(players[i].has_cards()) {
                print_hand_ranking(i);
              } else {
                std::cout << "Player " << i << " is folded\n";
              }
            }
          }
          assert(fabs(sum - 1.0) < 1e-3);
#endif

          if(print){
            std::cout << "\n=======================================\n";
            for(int i = 0; i < nplayers; i++) {
              std::cout << "Player " << i << " gets " << player_share_of_pot[i] << "\n";
              std::cout << "Player " << i << " gets " << player_share_of_pot_low_high[i].first << " of low\n";
              std::cout << "Player " << i << " gets " << player_share_of_pot_low_high[i].second << " of high\n";
              if(players[i].has_cards()) {
                print_hand_ranking(i);
              } else {
                std::cout << "Player " << i << " is folded\n";
              }
            }
            std::cout << "=======================================\n\n";
          }

        }

        bool has_cards(int iplayer) const { return players[iplayer].has_cards(); }

        void print_deck() {
          deck.print_deck();
        }

        void print_discards() {
          deck.print_discards();
        }

        void print_hand(int iplayer) {
          players[iplayer].print_hand();
        }
    };
}

#endif
