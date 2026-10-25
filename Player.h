#ifndef PLAYER_HEADER 
#define PLAYER_HEADER

#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "Evaluator.h"
#include "DrawingStrategy.h"
#include "Card.h"
#include "Deck.h"

namespace PLAYERS {

  // Type definitions used below
  using Card = CARDS::Card;
  using HandRanking = EVALUATORS::HandRanking;
  using DrawingStrategy = STRATEGY::DrawingStrategy;

  template<int NCARDS>
    class Player {
      private:
        std::array<Card, NCARDS> cards;
        HandRanking h;
        int cards_dealt = 0;
        int stack = 0;

        std::shared_ptr<DrawingStrategy> strategy;

      public:

        Player() : cards_dealt(0), stack(0) {}

        // Assign and fetch the (already computed) ranking of the hand
        void assign_hand_ranking(HandRanking hrank) { h = hrank; }
        const HandRanking & get_hand_ranking() const { return h; }

        void assign_drawing_strategy(std::shared_ptr<DrawingStrategy> s) { strategy = s; }

        void assign_card(Card card) {
#ifdef DEBUG_PLAYER
          std::cout << "PLAYER::assign_card Assigning card to player " << card.get_card_string() << "\n";
#endif
          if(cards_dealt == NCARDS)
            throw std::runtime_error("PLAYER::Trying to deal a card to a hand that is full");
          cards[cards_dealt] = card;
          cards_dealt++;
        }

        std::array<Card, NCARDS> & get_cards() {
          return cards;
        }

        Card get_card_copy(int i) const {
          return cards[i];
        }

        bool has_cards() const { return cards_dealt > 0; }

        void fold() {
          for(auto & card : cards)
            card = Card();
          cards_dealt = 0;
        }

        Card fold_last_card() {
          if(cards_dealt == 0) 
            throw std::runtime_error("PLAYER::fold_last_card Cannot fold a card we don't have");
          Card c = cards[cards_dealt-1];
          cards[cards_dealt-1] = Card();
          cards_dealt--;
#ifdef DEBUG_PLAYER
          std::cout << "PLAYER::fold_last_card Discard card from player has " << cards_dealt << " dealt cards\n";
#endif
          return c;
        }

        void print_hand() const {
          // Only print the cards that have been dealt (undealt/folded slots hold an empty Card)
          std::cout << "Hand [ ";
          for(int i = 0; i < cards_dealt; i++) {
            std::cout << cards[i].get_card_string() << " ";
          }
          std::cout << "]\n";
        }

        std::string get_hand_string() const {
          std::string hand;
          hand.reserve(2 * NCARDS);
          for(int i = 0; i < cards_dealt; i++) {
            hand += cards[i].get_card_string();
          }
          return hand;
        }

        int draw_cards(int ndrawing_round) {
#ifdef DEBUG_PLAYER
          std::cout << "PLAYER::draw_cards\n";
          print_hand();
#endif
          int ncards_to_keep = NCARDS;
          strategy->apply_drawing_strategy(ndrawing_round, &cards[0], NCARDS, ncards_to_keep);
#ifdef DEBUG_PLAYER
          std::cout << "PLAYER::draw_cards we want to keep " << ncards_to_keep << "\n";
          print_hand();
#endif
          return ncards_to_keep;
        }

        int get_ncards_dealt() const { return cards_dealt; }
        static constexpr int get_ncards() { return NCARDS; }
    };

}

#endif
