#ifndef CARD_HEADER
#define CARD_HEADER
#include <bit>
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "BitOPS.h"

namespace CARDS {
  
  inline int char_to_rank(char);
  inline int char_to_suit(char);

  //==========================================
  // The card class
  // Cards are represented in bits as
  // [00...00|SSSS|RRRRRRRRRRRRRRR]
  // The ace is by default ...00001
  // The 2 is by default   ...00010 and so on.
  // Suits are 0001, 0010, 0100 and 1000 for s,h,c and d respectively
  // There is a space free in the 13th place for the ace to be
  // safely moved up without ruining the representation
  //==========================================
  class Card {
    public:

      using CARD_TYPE = uint32_t;
      static const int NRANKS = 13;
      static const int NSUITS = 4;
      static const int NCARDS = NRANKS*NSUITS;
      // Bit-masks for extracting ranks and suits
      static const CARD_TYPE rank_mask = (1 << (NRANKS+1)) - 1;
      static const CARD_TYPE suit_mask = (1 << (NRANKS+1)) * (1 + 2 + 4 + 8);
      // Labels for printing cards
      static constexpr std::string_view rank_labels = "A23456789TJQKA";
      static constexpr std::string_view suit_labels = "shcd";
      enum Suits {SPADES = 0, HEARTS, CLUBS, DIAMONDS};
      // Make sure we have enough bits in our card-type to represent the suits and the mask
      static_assert(sizeof(CARD_TYPE)*8 >= NRANKS + NSUITS);

    private:

      CARD_TYPE card{};

    public:

      Card() = default;
      Card(int rank, int suit) : card( (1 << (NRANKS+1)) * (1 << suit) + (1 << rank) ) {
        assert(suit >= 0 and suit < NSUITS);
        assert(rank >= 0 and rank < NRANKS);
      }
      Card(int i) : Card(i % NRANKS, i / NRANKS) {
        assert(i >= 0 and i < NCARDS);
      }
      Card(std::string card) : Card(char_to_rank(card.at(0)), char_to_suit(card.at(1))) {
        assert(card.size() == 2);
      }
      CARD_TYPE get_card_bits() const {
        return card;
      }
      CARD_TYPE get_rank_bits() const {
        return card & rank_mask;
      }
      CARD_TYPE get_suit_bits() const {
        return (card & suit_mask) >> (NRANKS+1);
      }
      /*
      void assign_card_from_rank_bits_and_clear(uint64_t & card_bits) {
        // We take a 64 bit integer and extract the bit-index (0...51) and use that to set the card
        int i = BitOPS::get_lowest_set_bit_index(card_bits);
        assert(i >= 0 and i < NCARDS);
        *this = Card(i);
      }
      */
      int get_suit() const {
        return std::countr_zero(get_suit_bits());
      }
      int get_rank() const {
        CARD_TYPE rank_bits = get_rank_bits();
        return std::countr_zero(rank_bits);
      }
      char get_rank_char() const {
        return rank_labels[get_rank()];
      }
      char get_suit_char() const {
        return suit_labels[get_suit()];
      }
      std::string get_card_string() const {
        std::string s{get_rank_char(), get_suit_char()};
        return s;
      }
      std::string get_bit_string() const {
        std::string s(8 * sizeof(CARD_TYPE),'0');
        CARD_TYPE cpy = card;
        int i = 0;
        while(cpy > 0) {
          s[i++] = '0' + (cpy % 2);
          cpy >>= 1;
        }
        std::reverse(s.begin(),s.end());
        return s;
      }
  };

  //=============================================
  // For allowing to use Card within a map
  //=============================================
  typedef struct CardLess {
    bool operator()(const Card& lhs, const Card& rhs) const {
      return lhs.get_card_bits() < rhs.get_card_bits();
    }
  } CardLess;

  //==========================================
  // Card manipulation methods
  //==========================================

  // Methods to go from (rank,suit) to card characters
  inline char rank_to_char(int rank) {
    assert(rank >= 0 and rank <= Card::NRANKS); // NRANKS = ace as high card
    return Card::rank_labels[rank];
  }
  inline int char_to_rank(char c){
    if(c >= '2' and c <= '9') return c - '1';
    switch(c){
      case 'A': return 0;  break;
      case 'T': return 9;  break;
      case 'J': return 10; break;
      case 'Q': return 11; break;
      case 'K': return 12; break;
      default: throw std::runtime_error(std::string("Unknown rank ") + c);
    }
  }
  inline char suit_to_char(int suit) {
    assert(suit >= 0 and suit < Card::NSUITS);
    return Card::suit_labels[suit];
  }
  inline int char_to_suit(char c) {
    switch(c){
      case 's': return Card::SPADES;   break;
      case 'h': return Card::HEARTS;   break;
      case 'd': return Card::DIAMONDS; break;
      case 'c': return Card::CLUBS;    break;
      default: throw std::runtime_error(std::string("Unknown suit ") + c);
    }
  }
  inline std::string card_to_string(int rank, int suit) {
    return std::string{rank_to_char(rank),suit_to_char(suit)};
  }

  // Combine the rank bits of many cards 
  inline Card::CARD_TYPE combine_rank_bits(const Card *cs, int n) {
    Card::CARD_TYPE rank_bits{};
    for(int i = 0; i < n; i++) {
      rank_bits |= cs[i].get_rank_bits();
    }
    return rank_bits;
  }

  // Combine the rank-bits for many cards, but do it for each suit seperately
  inline std::array<Card::CARD_TYPE,Card::NSUITS> combine_rank_bits_per_suit(const Card *cs, int n) {
    std::array<Card::CARD_TYPE,Card::NSUITS> rank_bits{};
    for(int i = 0; i < n; i++) {
      rank_bits[ cs[i].get_suit() ] |= cs[i].get_rank_bits();
    }
    return rank_bits;
  }

  // The ace is by default a low-card so if we want it to be high we can move it up
  inline void shift_ace_to_high(Card::CARD_TYPE & rank_bits) {
    rank_bits += (rank_bits % 2) * (-1 + (1 << (Card::NRANKS)));
  }

  inline std::array<int,Card::NSUITS> get_suit_count(const Card *cs, int n) {
    std::array<int,Card::NSUITS> counts{};
    for(int i = 0; i < n; i++)
      counts[ cs[i].get_suit() ]++;
    return counts;
  }

  inline std::string FromCardBitsToCardString(Card::CARD_TYPE rank_bits, bool high_first = true) {
    const int n = BitOPS::count_set_bits(rank_bits);
    std::string s;
    for(int i = 0; i < n; i++) {
      int rank;
      if(high_first)
        rank = BitOPS::get_highest_set_bit_index(rank_bits);
      else 
        rank = BitOPS::get_lowest_set_bit_index(rank_bits);
      rank_bits &= ~(1 << rank);
      if(rank > 0 and rank < 9) 
        s += std::to_string(rank+1);
      else {
        switch(rank) {
          case 0: s += "A"; break;
          case 9: s += "T"; break;
          case 10: s += "J"; break;
          case 11: s += "Q"; break;
          case 12: s += "K"; break;
          case 13: s += "A"; break;
          default: throw std::runtime_error("Unknown rank " + std::to_string(rank));
        }
      }
      if(i < n-1) s += " ";
    }
    return s;
  }

  //===============================================================================
  // Helper to create a set of cards from a string [Ac As ...]
  // 3 chars per string where the 3rd must be a space
  // Optional to add space at the very end
  //===============================================================================
  inline std::vector<Card> CreateCards(std::string cards) {
    int n = (cards.size()+1) / 3;
    std::vector<Card> cs(n);
    for(int i = 0; i < n; i++) {
      cs[i] = Card( cards.substr(3*i, 2) );
      if(i < n-1) assert( cards[3*i+2] == ' ' );
    }
    return cs;
  }
}
  
//=============================================
// For allowing to use Card within a map
//=============================================
namespace std{
  template<> struct less<CARDS::Card>{
    bool operator() (const CARDS::Card& lhs, const CARDS::Card& rhs) const {
      return lhs.get_card_bits() < rhs.get_card_bits();
    }
  };
}

#endif
