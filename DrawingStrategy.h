#ifndef DRAWINGSTRATEGY_HEADER 
#define DRAWINGSTRATEGY_HEADER

#include <array>
#include <vector>
#include <iostream>
#include <cassert>
#include <algorithm>
#include <memory>

#include "Card.h"

namespace STRATEGY {

  using Card = CARDS::Card;
  static constexpr int NRANKS = Card::NRANKS;
  static constexpr int NSUITS = Card::NSUITS;

  class DrawingStrategy {
    protected:  
      std::vector<int> MAX_RANK_TO_KEEP_ARRAY{8,8,8};
    public:

      DrawingStrategy() = default;

      virtual bool has_strategy() const { return false; }

      // For a strategy we might have a maximum rank we allow per round. Set this here
      void set_max_ranks_to_keep(std::vector<int> max_ranks_to_keep) { MAX_RANK_TO_KEEP_ARRAY = max_ranks_to_keep; }

      // The method that applies the drawing strategy: it moves the cards to keep to the front of `cards`
      // and sets ncards_to_keep. The default strategy stands pat (keeps every card); before, it left
      // ncards_to_keep unchanged, so in Game every card was thrown away.
      virtual void apply_drawing_strategy(int /*ndrawing_round*/, Card * /*cards*/, int ncards, int & ncards_to_keep) {
        ncards_to_keep = ncards;
      }

      // The maximum rank to keep in a drawing round (rounds past the end of the list use its last entry)
      int max_rank_to_keep(int ndrawing_round) const {
        if(MAX_RANK_TO_KEEP_ARRAY.empty()) return Card::NRANKS;
        const int i = std::clamp(ndrawing_round, 0, int(MAX_RANK_TO_KEEP_ARRAY.size()) - 1);
        return MAX_RANK_TO_KEEP_ARRAY[i];
      }

      virtual ~DrawingStrategy() {}
  };

  inline std::shared_ptr<DrawingStrategy> EmptyDrawingStrategy = std::make_shared<DrawingStrategy>();

  class DrawingStrategyBadugiFiducial : public DrawingStrategy {
    public:

      DrawingStrategyBadugiFiducial() = default;
      ~DrawingStrategyBadugiFiducial() = default;
      
      virtual bool has_strategy() const override { return true; }

      // The input is an array of ncards cards. The output is setting how many cards to draw 
      // The discards are moved to the end of the cards array
      void apply_drawing_strategy(int ndrawing_round, Card * cards, int ncards, int & ncards_to_keep) override{
        assert(ncards >= NSUITS);
        const int MAX_RANK_TO_KEEP = max_rank_to_keep(ndrawing_round) - 1;
        [[maybe_unused]] const bool special_rules = false;

        // Sort the cards: first by rank and pairs by suit-count
        sort_and_prepare_cards_badugi(cards, ncards);

        // Loop over cards and select the ones to keep
        std::array<bool, NSUITS> selected_suits{false};
        int i = 0; int ilast = NSUITS;
        int last_rank_selected = -1;
        while( i < ilast ) {
          bool & suit_is_selected = selected_suits[ cards[i].get_suit() ];
          int rank = cards[i].get_rank();
          if( not suit_is_selected and rank != last_rank_selected) {
            selected_suits[ cards[i].get_suit() ] = true;
            i++; // Move on to next card
            last_rank_selected = rank;
          } else {
            // Here the card will be a pair or a suit we already have to move it to the back
            for(int j = i+1; j < ncards; j++) {
              std::swap(cards[j-1],cards[j]);
            }
            ilast--;
          }
        }
        ncards_to_keep = i;
        assert(ncards_to_keep <= NSUITS and ncards_to_keep >= 0);

        // Now loop over the selected cards and remove the high-cards
        // we don't want
        exclude_high_cards_badugi(MAX_RANK_TO_KEEP, cards, ncards, ncards_to_keep);

        // Special rules?
        // special_rules_badugi(ndrawing_round, cards, ncards, ncards_to_keep);
      }

      void sort_and_prepare_cards_badugi(Card * cards, int ncards) {
        // Sort the cards by rank
        std::sort(&cards[0], &cards[0] + ncards, 
            [](const auto & lhs, const auto & rhs){ return lhs.get_rank() < rhs.get_rank(); } );

        // Make a count of the suits
        std::array<int, NSUITS> suit_count = get_suit_count(cards, ncards);

        // Sort any pairs according to suit-count XXX Assumes max 1 pair?
        for(int i = 0; i < ncards - 1; i++) {
          if(cards[i].get_rank() == cards[i+1].get_rank()) {
            if(suit_count[cards[i].get_suit()] > suit_count[cards[i+1].get_suit()])
              std::swap(cards[i],cards[i+1]);
          }
        }
      }

      // Assumes cards have been sorted and ncards_to_keep has been set
      // Removes cards with rank > max_rank
      void exclude_high_cards_badugi(int max_rank, Card * cards, int /*ncards*/, int & ncards_to_keep){
        // We don't break a Badugi
        if(ncards_to_keep == NSUITS) return; 

        // Now loop over the selected cards and remove the high-cards
        // we don't want
        int n = ncards_to_keep;
        for(int j = 0; j < n; j++) {
          if(cards[j].get_rank() > max_rank) {
            ncards_to_keep--;
          }
        }
        assert(ncards_to_keep <= NSUITS and ncards_to_keep >= 0);
      }

      void special_rules_badugi(int ndrawing_round, Card * cards, int ncards, int & ncards_to_keep) {

        // Special rule: don't keep an 8th on the first draw unless its x68
        if(ncards == 4 and ncards_to_keep == 3 and ndrawing_round == 0) {
          if(cards[1].get_rank() < 6 and cards[2].get_rank() >= 8){
            ncards_to_keep--;
          }
        }

        // Special rule: if we have A23K badugi then we pitch the K
        if(ncards == 4 and ncards_to_keep == NSUITS and cards[NSUITS-1].get_rank() == NRANKS-1 and cards[NSUITS-2].get_rank() == 2) {
          ncards_to_keep--;
        }
      }
  };
}

#endif
