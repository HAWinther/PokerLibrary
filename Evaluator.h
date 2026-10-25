#ifndef EVALUATOR_HEADER
#define EVALUATOR_HEADER
#include <cassert>
#include <tuple>
#include <array>
#include <string>
#include <vector>
#include <utility>
#include <cstdint>

#include "Card.h"

namespace EVALUATORS {
    
  const int NCARDS_PER_HAND = 5;
  using namespace CARDS;
  using CARD_TYPE = Card::CARD_TYPE;
  using RANKING_TYPE = uint64_t;
  using DUPLICATE_CARD_STRUCT = std::array<CARD_TYPE,4>;
  
  typedef struct HandRanking {
    RANKING_TYPE hand_rank_low{RANKING_TYPE(-1)};
    RANKING_TYPE hand_rank_high{0};
    RANKING_TYPE hand_rank_high_backup{0};
    int id{};
  } HandRanking;

  // The size of each section in the ranking (e.g. for 1pair: card_rank | pairs | kickers, the size of each block ) 
  // We use 16 as the tests were written when this was 16 and I don't want to change it
  // But anything above NRANKS = 13 and below 64/3 = 21 should work equally well
  const int n_bits_per_block_ranking = 16; 

  // Base class for all evaluators
  class Evaluator {
    public:

      Evaluator() {}

      virtual std::string get_name() const { return "[NameNotSet]"; }

      // XXX Some useful info about the game XXX
      virtual bool has_ante() const { return false; }
      virtual bool has_bringin() const { return false; }
      virtual bool has_blinds() const { return false; }

      // Are suits relevant for high or low
      virtual bool suits_are_relevant() const { return true; }

      // This method is just thrown in here to be able to compute the probillity of getting certain hands
      // and show some extra info. We extract the principal rank, i.e. if high-card then highest kicker,
      // if two pairs the highest pair, if a full house the trips etc.
      virtual std::pair<int,int> extract_principal_ranks_of_scoring_class(const HandRanking & h) const {
        auto hlow = h.hand_rank_low;
        auto hhigh = h.hand_rank_high;
        int rank_low = 0, rank_high = 0;

        if(low_game()) {
          int index_low = BitOPS::get_highest_set_bit_index( hlow );
          hlow &= ~(RANKING_TYPE(1) << index_low);
          rank_low = BitOPS::get_highest_set_bit_index( hlow );
          rank_low = rank_low % n_bits_per_block_ranking;
        }

        if(high_game()) {
          int index_high = BitOPS::get_highest_set_bit_index( hhigh );
          hhigh &= ~(RANKING_TYPE(1) << index_high);
          rank_high = BitOPS::get_highest_set_bit_index( hhigh );
          rank_high = rank_high % n_bits_per_block_ranking;
        }

        return {rank_low, rank_high};
      }

      // Checks if the qualifier for low is attained
      virtual bool has_low(const HandRanking & h) const = 0;
      virtual bool low_game() const = 0;
      // Checks if the qualifier for high is attained
      virtual bool has_high(const HandRanking & h) const = 0;
      virtual bool high_game() const = 0;
      
      // Computes the hand strength of a hand
      virtual HandRanking compute_hand_ranking(const Card * cs, int ncards, const Card * community_cards = nullptr, int ncommunity_cards = 0) const = 0;
      
      // This method takes a scoring and outputs a readable string with what the hand is
      virtual std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & s) const = 0;
  
      virtual std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() { return {{},{}}; };
      virtual std::pair<int,int> get_lowest_scoring_class() const { return {0,0}; }
  };


  // Calls f(subset) for every k-card subset of the n cards cs[0..n-1] (n <= 52, k <= NCARDS_PER_HAND).
  // The subset is passed as a pointer to k cards. Used by the "best 5-card hand" evaluators.
  template<class F>
  inline void ForEachCardSubset(const Card *cs, int n, int k, F && f) {
    assert(k >= 0 and k <= NCARDS_PER_HAND and k <= n and n <= Card::NCARDS);
    std::array<int, NCARDS_PER_HAND> idx{};
    std::array<Card, NCARDS_PER_HAND> sub{};
    for(int i = 0; i < k; i++) idx[i] = i;
    while(true) {
      for(int i = 0; i < k; i++) sub[i] = cs[idx[i]];
      f(sub.data());
      int i = k - 1;
      while(i >= 0 and idx[i] == n - k + i) i--;
      if(i < 0) return;
      idx[i]++;
      for(int j = i + 1; j < k; j++) idx[j] = idx[j-1] + 1;
    }
  }

  // Calls f(five_cards) for every 5-card hand made of exactly nh cards from the hole and 5-nh cards from the board
  template<class F>
  inline void ForEachHoleBoardCombination(const Card *hole, int nhole, const Card *board, int nboard, int nh, F && f) {
    const int nb = NCARDS_PER_HAND - nh;
    ForEachCardSubset(hole, nhole, nh, [&](const Card *h) {
      std::array<Card, NCARDS_PER_HAND> hand_h{};
      for(int i = 0; i < nh; i++) hand_h[i] = h[i];
      ForEachCardSubset(board, nboard, nb, [&](const Card *b) {
        std::array<Card, NCARDS_PER_HAND> hand = hand_h;
        for(int i = 0; i < nb; i++) hand[nh + i] = b[i];
        f(hand.data());
      });
    });
  }

  // Fetch data from the duplicate-cards struct (see next method)
  inline CARD_TYPE & GetQuads(DUPLICATE_CARD_STRUCT & v) { return v[3]; }
  inline CARD_TYPE & GetTrips(DUPLICATE_CARD_STRUCT & v) { return v[2]; }
  inline CARD_TYPE & GetPairs(DUPLICATE_CARD_STRUCT & v) { return v[1]; }
  inline CARD_TYPE & GetUnpaired(DUPLICATE_CARD_STRUCT & v) { return v[0]; }

  // We locate quads,trips,pairs,unpaired by extracting the ranks for each suit
  // and then comparing them to check for overlap
  inline DUPLICATE_CARD_STRUCT LocateDuplicatedCards(const Card *cs, int n, bool ace_is_high = true) {
    // The implementation below is specific to 4 suits
    static_assert(Card::NSUITS == 4);

    // Extract the ranks for each suit
    auto rank_bits = combine_rank_bits_per_suit(cs,n);
    CARD_TYPE rank_bits_1 = rank_bits[0] | rank_bits[1];
    CARD_TYPE rank_bits_2 = rank_bits[2] | rank_bits[3];

    // Compare first two suits to locate pairs
    CARD_TYPE pairs1 = rank_bits[0] & rank_bits[1];
    CARD_TYPE nopair1 = rank_bits_1 - pairs1;

    // Compare next two suits to locate pairs
    CARD_TYPE pairs2 = rank_bits[2] & rank_bits[3];
    CARD_TYPE nopair2 = rank_bits_2 - pairs2;

    // Compare the unpaired cards above to locate pairs
    // and remove any pairs from unpaired
    CARD_TYPE pairs3 = nopair1 & nopair2;
    nopair1 -= pairs3; nopair2 -= pairs3;

    // Check for quads 
    CARD_TYPE quads = pairs1 & pairs2;
    // Remove any quads from the pairs
    pairs1 -= quads; pairs2 -= quads;

    // Check for trips (must be a pair + an unpaired)
    CARD_TYPE trips1 = (pairs1 & nopair2); 
    CARD_TYPE trips2 = (pairs2 & nopair1); 

    // Remove any trips from the pairs and unpaired
    pairs1 -= trips1; nopair2 -= trips1;
    pairs2 -= trips2; nopair1 -= trips2;

    // Gather all the data
    CARD_TYPE pairs = pairs1 | pairs2 | pairs3;
    CARD_TYPE trips = trips1 | trips2;
    CARD_TYPE unpaired = nopair1 | nopair2;

    // Sanity check
    assert( (unpaired | pairs | trips | quads) == (rank_bits_1 | rank_bits_2) );

    // Shift ace up
    if(ace_is_high) {
      shift_ace_to_high(unpaired);
      shift_ace_to_high(pairs);
      shift_ace_to_high(trips);
      shift_ace_to_high(quads);
    }

    return {unpaired, pairs, trips, quads};
  }
}

#endif
