#ifndef DECK_HEADER
#define DECK_HEADER
#include <iostream>
#include <vector>
#include <random>
#include <algorithm>
#include <stdexcept>

#include "Card.h"

#ifdef USE_PCG
#include "pcg/pcg_random.hpp"
#endif

namespace CARDS {

  class Deck {
    private:

      std::vector<Card> deck;
      std::vector<Card> discards;

      std::random_device rd;
#ifdef USE_PCG
      pcg32 g{pcg_extras::seed_seq_from<std::random_device>{}};
#else
#ifdef SEED
      std::mt19937 g{SEED};
#else
      std::mt19937 g{rd()};
#endif
#endif

    public:

      Deck() { init(); }

      int get_size() const { return deck.size(); }

      void info() const {
        std::cout << "[Deck info] We have " << deck.size() << " cards. Discards have " << discards.size() << " cards\n";
      }

      void init() {
        deck.resize(Card::NCARDS);
        int num = 0;
        for(auto & card : deck)
          card = Card(num++);
        discards.clear();
        discards.reserve(Card::NCARDS);
      }

      void shuffle() {
        std::shuffle(std::begin(deck), std::end(deck), g);
      }

      // Only determine the first n cards in the deck
      void shuffle_first_n(int n) {
        const auto size = deck.size();
        if(n >= int(size)) n = int(size);

        // Figure out the first n elements and store them at the back
        int m = size-1;
        std::uniform_int_distribution<int> dist(0, m);
        for(int i = 0; i < n; i++) {
          dist.param(std::uniform_int_distribution<int>::param_type{0, m});
          std::swap(deck[m], deck[ dist(g) ]);
          m--;
        }
      }

      int index_of_card_in_deck(Card & card) {
        for(size_t i = 0; i < deck.size(); i++) {
          if(deck[i].get_card_bits() == card.get_card_bits()) {
            return i;
          }
        }
        return -1;
      }

      void discard_card(Card & card) {
        discards.push_back(card);
      }

      void add_discards_to_deck() {
        for(size_t i = 0; i < discards.size(); i++)
          deck.push_back(discards[i]);
        discards.clear();
      }

      void remove_card(Card card) {
        const int index = index_of_card_in_deck(card);
        if(index < 0) 
          throw std::runtime_error("Deck::Cannot remove card [" + card.get_card_string() + "] from deck as it does not exist");
        for(size_t i = index; i < deck.size() - 1; i++)
          deck[i] = deck[i+1];
        deck.pop_back();
      }

      Card deal_card() {
        if(deck.size() == 0) {
          if(discards.size() == 0)
            throw std::runtime_error("Deck::The deck is empty so cannot deal card");
#ifdef DEBUG
          std::cout << "Warning: deck is empty. We are shufling in the " << discards.size() << " card in the discard pile\n";
#endif
          // If we have discards we can shuffle these and deal
          add_discards_to_deck();
          shuffle();
        }
        Card c = deck.back();
        deck.pop_back();
#ifdef DEBUG
        std::cout << "Dealing card: " << c.get_rank() << " " << c.get_suit() << "\n";
#endif
        return c;
      }

      void print_deck() const {
        std::cout << "Deck (" << deck.size() << ") [ ";
        for(size_t i = 0; i < deck.size(); i++)
          std::cout << deck[i].get_card_string() << " ";
        std::cout << "]\n";
      }

      void print_discards() const {
        std::cout << "Discards [ ";
        for(size_t i = 0; i < discards.size(); i++)
          std::cout << discards[i].get_card_string() << " ";
        std::cout << "]\n";
      }
  };

}

#endif
