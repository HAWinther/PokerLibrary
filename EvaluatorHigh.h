#ifndef EVALUATORHIGH_HEADER
#define EVALUATORHIGH_HEADER
#include <array>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <cassert>
#include <algorithm>
#include <utility>
#include <vector>

#include "Evaluator.h"
#include "BitOPS.h"
#include "Card.h"

namespace EVALUATORS {
    
  namespace HighPoker {

    //==========================================
    // For the hand-ranking
    //==========================================
    enum HandRankingHigh {
      HIGH_CARD = 2 * n_bits_per_block_ranking,
      ONE_PAIR, 
      TWO_PAIR,
      TRIPS, 
      STRAIGHT, 
      FLUSH,
      FULL_HOUSE,
      QUADS, 
      STRAIGHT_FLUSH
    };
    inline std::vector<std::string> HandRankingHighLabels {
      "HIGH_CARD", 
        "ONE_PAIR", 
        "TWO_PAIR", 
        "TRIPS",
        "STRAIGHT", 
        "FLUSH",
        "FULL_HOUSE", 
        "QUADS", 
        "STRAIGHT_FLUSH"
    };

    // We check for a flush and return the ranks in the flush suit. 0 means no flush is found
    // We don't care about storing the specific suit of the flush as this is irrelevant
    // We also implicitly assume here that there can only be *1* possible flush (i.e. n < 10)
    inline CARD_TYPE LocateFlush(const Card * cs, int n, bool ace_is_high = true) {
      static_assert(NCARDS_PER_HAND == 5);
      assert(n < 2 * NCARDS_PER_HAND);

      // Special fast case for n=5
      if(n == NCARDS_PER_HAND) {
        CARD_TYPE res = cs[0].get_card_bits();
        for(int i = 1; i < NCARDS_PER_HAND; i++)
          res &= cs[i].get_card_bits();
        if(res > 0){
          CARD_TYPE res = combine_rank_bits(cs,n);
          if(ace_is_high and (res % 2 == 1)) shift_ace_to_high(res);
          return res;
        }
        return 0;
      }

      // Count the suits
      std::array<int,Card::NSUITS> counts{};
      bool ok = false;
      for(int i = 0; i < n; i++) {
        auto suit =  cs[i].get_suit();
        auto & c = counts[ suit ];
        if(++c == NCARDS_PER_HAND) ok = true;
      }
      if(not ok) return 0;

      // Extract the ranks
      auto rank_bits = combine_rank_bits_per_suit(cs,n);
      for(int i = 0; i < Card::NSUITS; i++) {
        if(BitOPS::count_set_bits(rank_bits[i]) >= NCARDS_PER_HAND) {
          if(ace_is_high and (rank_bits[i] % 2 == 1)) shift_ace_to_high(rank_bits[i]);
          return BitOPS::extract_n_highest_bits(rank_bits[i], NCARDS_PER_HAND);
        }
      }
      return 0;
    }

    // Locate the *largest* possible straight in a set of rank bits (ace in bit 0) by doing a sliding window search
    // 0 means no str8 is found
    inline CARD_TYPE LocateStraightInRankBits(CARD_TYPE rank_bits, bool ace_is_high = true, bool ace_is_low = true) {
      static_assert(NCARDS_PER_HAND == 5);

      // Deal with the cases of A2345 and TJQKA being allowed straights
      const bool has_ace = rank_bits & 1;
      if(has_ace) {
        if(ace_is_high) rank_bits |= (CARD_TYPE(1) << Card::NRANKS);
        if(not ace_is_low) rank_bits &= ~CARD_TYPE(1);
      }

      // Make the masks for A2345 and TJQKA
      const CARD_TYPE mask_ace_to_five = (1+2+4+8+16);
      CARD_TYPE mask = mask_ace_to_five << (Card::NRANKS - NCARDS_PER_HAND + 1);

      // Do a sliding window search where we start with TJQKA (00111110...0) and end up with A2345 (00...011111)
      // If the window has k cards missing then no window shifted down by less than k can be complete
      while(mask >= mask_ace_to_five) {
        CARD_TYPE overlap = mask & rank_bits;
        int count = BitOPS::count_set_bits(overlap);
        if(count == NCARDS_PER_HAND) return mask;
        mask >>= (NCARDS_PER_HAND - count);
      }
      return 0;
    }

    // Locate the *largest* possible straight among the cards
    // 0 means no str8 is found
    inline CARD_TYPE LocateStraight(const Card *cs, int n, bool ace_is_high = true, bool ace_is_low = true) {
      return LocateStraightInRankBits(combine_rank_bits(cs,n), ace_is_high, ace_is_low);
    }

    // Locate the *largest* possible straight-draw by doing a sliding window search
    // The return-value is the longest streak we have (i.e. 5 means we found a straight)
    inline int LocateStraightDraw(const Card *cs, int n, bool ace_is_high = true, bool ace_is_low = true) {
      static_assert(NCARDS_PER_HAND == 5);
      CARD_TYPE rank_bits = combine_rank_bits(cs,n);

      // Deal with the cases of A2345 and TJQKA being allowed straights
      const bool has_ace = rank_bits & 1;
      if(has_ace) {
        if(ace_is_high) rank_bits |= (CARD_TYPE(1) << Card::NRANKS);
        if(not ace_is_low) rank_bits &= ~CARD_TYPE(1);
      }

      // Make the masks for A2345 and TJQKA
      const CARD_TYPE mask_ace_to_five = (1+2+4+8+16);
      CARD_TYPE mask = mask_ace_to_five << (Card::NRANKS - NCARDS_PER_HAND + 1);

      // Do a sliding window search where we start with TJQKA (00111110...0) and end up with A2345 (00...011111)
      int longest = 0;
      while(mask >= mask_ace_to_five) {
        // Compute the overlap with the mask and count how bit it is 
        CARD_TYPE overlap = mask & rank_bits;
        int count = BitOPS::count_set_bits(overlap);
        longest = std::max(count, longest);
        if(longest == NCARDS_PER_HAND) return NCARDS_PER_HAND;
        // Shift the mask down
        mask >>= longest - count + 1;
      }
      return longest;
    }

    inline int LongestFlushDraw(const Card * cs, int n) {
      auto suit_count = get_suit_count(cs, n);
      int longest = 0;
      for(int i = 0; i < Card::NSUITS; i++) {
        longest = std::max(longest, suit_count[i]);
      }
      return longest;
    }

    // Locates the *largest* possible straight flush
    // 0 means no str8-flush is found
    // The straight must be made from cards of the *same* suit (the flush suit)
    inline CARD_TYPE LocateStraightFlush(const Card *cs, int n, bool ace_is_high = true, bool ace_is_low = true) {
      auto rank_bits = combine_rank_bits_per_suit(cs,n);
      CARD_TYPE best = 0;
      for(int i = 0; i < Card::NSUITS; i++) {
        if(BitOPS::count_set_bits(rank_bits[i]) >= NCARDS_PER_HAND)
          best = std::max(best, LocateStraightInRankBits(rank_bits[i], ace_is_high, ace_is_low));
      }
      return best;
    }

    // Compute the hand-ranking
    // For the return value a larger value always means a better hand
    inline RANKING_TYPE ComputeRankingHigh(const Card *cs, int n, bool ace_is_high = true, bool ace_is_low = true) {
      RANKING_TYPE ranking{};
      const int shift = n_bits_per_block_ranking;
      constexpr bool verbose = not true;

      if(verbose) {
        CARD_TYPE rank_bits = combine_rank_bits(cs,n);
        std::cout << "Ranks: " << BitOPS::to_bit_string(rank_bits) << "\n";
      }

      // Check for straight-flush and also flush
      CARD_TYPE f = LocateFlush(cs, n, ace_is_high);
      if(f > 0) {
        CARD_TYPE sf = LocateStraightFlush(cs, n, ace_is_high, ace_is_low);
        if(sf > 0) {
          if(verbose) std::cout << "StraightFlush\n";
          ranking = (RANKING_TYPE(1) << STRAIGHT_FLUSH) | sf;
          return ranking;
        } else {
          // If we have a flush then we cannot have quads or a full-house (n<8)
          // so we can do the flush check here
          if(verbose) std::cout << "Flush\n";
          assert(n <= 7);
          ranking = (RANKING_TYPE(1) << FLUSH) | f;
          return ranking;
        }
      }

      // Fetch information about pairs etc.
      auto d = LocateDuplicatedCards(cs, n, ace_is_high);

      // Quads
      if(GetQuads(d) > 0) {
        if(verbose) std::cout << "Quads\n";
        CARD_TYPE quads = BitOPS::extract_n_highest_bits( GetQuads(d), 1);
        // If we have 7 cards then we might have a trips and a quads or quads and a pair
        CARD_TYPE kicker = BitOPS::extract_n_highest_bits( ( GetUnpaired(d) | GetPairs(d) | GetTrips(d) ), NCARDS_PER_HAND - 4);
        ranking = (RANKING_TYPE(1) << QUADS) | (RANKING_TYPE(quads) << shift) | RANKING_TYPE(kicker);
        return ranking;
      }

      // Full-house
      if(GetTrips(d) > 0) {
        CARD_TYPE trips = BitOPS::extract_n_highest_bits( GetTrips(d), 1);
        // If two trips then add the second trips as a pair
        GetPairs(d) |= (GetTrips(d) - trips);
        if(GetPairs(d) > 0) {
          if(verbose) std::cout << "FullHouse\n";
          CARD_TYPE pair = BitOPS::extract_n_highest_bits( GetPairs(d), 1);
          ranking = (RANKING_TYPE(1) << FULL_HOUSE) | (RANKING_TYPE(trips) << shift) | (RANKING_TYPE(pair));
          return ranking;
        }
      }

      // Straight
      CARD_TYPE s = LocateStraight(cs, n, ace_is_high, ace_is_low);
      if(s > 0) {
        if(verbose) std::cout << "Straight\n";
        ranking = (RANKING_TYPE(1) << STRAIGHT) | RANKING_TYPE(s);
        return ranking;
      }

      // Now that the straight is out of the way we can do high-card
      if(GetTrips(d) == 0 and GetPairs(d) == 0) {
        if(verbose) std::cout << "HighCard\n";
        CARD_TYPE kickers = BitOPS::extract_n_highest_bits( GetUnpaired(d), NCARDS_PER_HAND);
        ranking = (RANKING_TYPE(1) << HIGH_CARD) | RANKING_TYPE(kickers);
        return ranking;
      }

      // Trips
      if(GetTrips(d) > 0) {
        if(verbose) std::cout << "Trips\n";
        CARD_TYPE trips = BitOPS::extract_n_highest_bits( GetTrips(d), 1);
        CARD_TYPE kickers = BitOPS::extract_n_highest_bits( GetUnpaired(d), NCARDS_PER_HAND-3);
        ranking = (RANKING_TYPE(1) << TRIPS) | (RANKING_TYPE(trips) << shift) | RANKING_TYPE(kickers);
        return ranking;
      }

      // Pairs
      int pair_count = BitOPS::count_set_bits( GetPairs(d) );
      if(pair_count >= 2) {
        if(verbose) std::cout << "TwoPairs\n";
        // Two pairs+ Add ranks of smallest pairs in unpaired
        CARD_TYPE pairs = BitOPS::extract_n_highest_bits( GetPairs(d), 2);
        GetPairs(d) -= pairs; GetUnpaired(d) |= GetPairs(d);
        CARD_TYPE kickers = BitOPS::extract_n_highest_bits( GetUnpaired(d), NCARDS_PER_HAND - 2*2);
        ranking = (RANKING_TYPE(1) << TWO_PAIR) | (RANKING_TYPE(pairs) << shift) | RANKING_TYPE(kickers);
        return ranking;
      } else {
        // One pair
        if(verbose) std::cout << "OnePair\n";
        CARD_TYPE pair = BitOPS::extract_n_highest_bits( GetPairs(d), 1);
        CARD_TYPE kickers = BitOPS::extract_n_highest_bits( GetUnpaired(d), NCARDS_PER_HAND - 2);
        ranking = (RANKING_TYPE(1) << ONE_PAIR) | (RANKING_TYPE(pair) << shift) | RANKING_TYPE(kickers);
        return ranking;
      }
    }

    //============================================================
    // Fast table-driven high evaluators.
    //
    // They return exactly the same values as ComputeRankingHigh (the tables are built *from* it at
    // first use; TestsBruteForce.h checks all 5-card hands and random 6/7-card hands):
    //   FastRankingHigh5(cs, ace_is_low)     5 cards
    //   FastRankingHigh(cs, n, ace_is_low)   5-7 cards (hold'em, stud), falls back to ComputeRankingHigh otherwise
    // ace_is_low = true: A2345 is a straight (normal high poker); false: the 2-7 lowball ordering.
    //
    // Internally a hand value is a dense 16-bit index (all distinct values sorted), which keeps the
    // tables small; `values` maps the index back to the RANKING_TYPE.
    //   - flush[rank bits]          best flush / straight flush among the ranks of one suit (>= 5 ranks)
    //   - rank_count[k][hash]       a k-card hand without a flush, by its rank counts (k = 5..7)
    //   - product hash              a 5-card hand without a flush, by the product of one prime per rank
    //                               (products combine: Omaha multiplies a 2-card and a 3-card product)
    //   - low27[k][hash]            2-7 lowball: best (lowest) 5 of k = 5..7 cards without a flush
    //============================================================
    struct PartialHand {
      CARD_TYPE rank_bits{0};
      CARD_TYPE suit_bits{~CARD_TYPE(0)};
      uint32_t product{1};
    };

    inline constexpr std::array<uint32_t, Card::NRANKS> RANK_PRIMES{2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41};

    inline PartialHand MakePartialHand(const Card *cs, int n) {
      PartialHand p;
      for(int i = 0; i < n; i++) {
        p.rank_bits |= cs[i].get_rank_bits();
        p.suit_bits &= cs[i].get_suit_bits();
        p.product *= RANK_PRIMES[cs[i].get_rank()];
      }
      return p;
    }

    inline PartialHand CombinePartialHands(const PartialHand & a, const PartialHand & b) {
      return {CARD_TYPE(a.rank_bits | b.rank_bits), CARD_TYPE(a.suit_bits & b.suit_bits), a.product * b.product};
    }

    struct HighTables {
      static constexpr int NBITS = 1 << Card::NRANKS;
      static constexpr int HASH_BITS = 14;
      static constexpr int MAXK = 7;

      std::vector<RANKING_TYPE> values;                          // dense index -> ranking
      std::vector<uint16_t> flush;                               // [NBITS]
      std::vector<uint32_t> product_key;                         // [1 << HASH_BITS], 0 = empty
      std::vector<uint16_t> product_value;
      std::array<std::vector<uint16_t>, MAXK + 1> rank_count;    // [k][hash], k = 5..7
      std::array<std::vector<uint16_t>, MAXK + 1> low27;         // only for ace_is_low = false

      // Omaha: non-flush value of (2 ranks) + (3 ranks), indexed [pair_index][triple_index]
      std::array<std::array<uint8_t, Card::NRANKS>, Card::NRANKS> pair_index{};
      std::vector<uint16_t> triple_index;                        // [13*13*13]
      static constexpr int NPAIRS = Card::NRANKS * (Card::NRANKS + 1) / 2;          // 91
      static constexpr int NTRIPLES = Card::NRANKS * (Card::NRANKS + 1) * (Card::NRANKS + 2) / 6; // 455
      std::vector<uint16_t> pair_triple;                         // [NPAIRS * NTRIPLES]

      static uint32_t product_slot(uint32_t product) { return (product * 2654435761u) >> (32 - HASH_BITS); }

      explicit HighTables(bool ace_is_low) {
        const auto & H = GetRankCountHash();
        // 1) Compute all raw values
        std::vector<RANKING_TYPE> raw_flush(NBITS, 0);
        for(int bits = 0; bits < NBITS; bits++) {
          const int n = std::popcount(unsigned(bits));
          if(n < NCARDS_PER_HAND or n > MAXK) continue;
          std::vector<Card> cs;
          for(int r = 0; r < Card::NRANKS; r++) if(bits >> r & 1) cs.push_back(Card(r, Card::SPADES));
          raw_flush[bits] = ComputeRankingHigh(cs.data(), n, true, ace_is_low);
        }
        std::array<std::vector<RANKING_TYPE>, MAXK + 1> raw_count, raw_low27;
        std::vector<std::pair<uint32_t, RANKING_TYPE>> raw_product;
        for(int k = NCARDS_PER_HAND; k <= MAXK; k++) {
          raw_count[k].assign(H.size(k), 0);
          if(not ace_is_low) raw_low27[k].assign(H.size(k), 0);
          ForEachRankCount(k, [&](const std::array<int, Card::NRANKS> & counts) {
            auto cs = RepresentativeHand(counts);
            const uint32_t h = H.hash(counts, k);
            raw_count[k][h] = ComputeRankingHigh(cs.data(), k, true, ace_is_low);
            if(k == NCARDS_PER_HAND) {
              uint32_t product = 1;
              for(int r = 0; r < Card::NRANKS; r++) for(int c = 0; c < counts[r]; c++) product *= RANK_PRIMES[r];
              raw_product.push_back({product, raw_count[k][h]});
            }
            if(not ace_is_low) {
              RANKING_TYPE best = RANKING_TYPE(-1);
              ForEachCardSubset(cs.data(), k, NCARDS_PER_HAND, [&](const Card *five) {
                best = std::min(best, ComputeRankingHigh(five, NCARDS_PER_HAND, true, false)); });
              raw_low27[k][h] = best;
            }
          });
        }
        // 2) Dense indices: every value is the value of some 5-card hand
        for(auto v : raw_flush) if(v) values.push_back(v);
        for(auto & t : raw_count) values.insert(values.end(), t.begin(), t.end());
        std::sort(values.begin(), values.end());
        values.erase(std::unique(values.begin(), values.end()), values.end());
        if(values.size() > 65535) throw std::runtime_error("HighTables: too many distinct values");
        auto dense = [&](RANKING_TYPE v) {
          return uint16_t(std::lower_bound(values.begin(), values.end(), v) - values.begin());
        };
        // 3) The tables
        flush.assign(NBITS, 0);
        for(int bits = 0; bits < NBITS; bits++) if(raw_flush[bits]) flush[bits] = dense(raw_flush[bits]);
        for(int k = NCARDS_PER_HAND; k <= MAXK; k++) {
          rank_count[k].resize(raw_count[k].size());
          for(size_t i = 0; i < raw_count[k].size(); i++) rank_count[k][i] = dense(raw_count[k][i]);
          if(not ace_is_low) {
            low27[k].resize(raw_low27[k].size());
            for(size_t i = 0; i < raw_low27[k].size(); i++) low27[k][i] = dense(raw_low27[k][i]);
          }
        }
        product_key.assign(1 << HASH_BITS, 0);
        product_value.assign(1 << HASH_BITS, 0);
        for(auto & [product, v] : raw_product) {
          uint32_t slot = product_slot(product);
          while(product_key[slot] != 0) slot = (slot + 1) & ((1 << HASH_BITS) - 1);
          product_key[slot] = product;
          product_value[slot] = dense(v);
        }

        // Omaha pair x triple table (combinations with 5 of a rank cannot occur and stay 0)
        int np = 0;
        for(int a = 0; a < Card::NRANKS; a++) for(int b = a; b < Card::NRANKS; b++) pair_index[a][b] = pair_index[b][a] = np++;
        triple_index.assign(Card::NRANKS * Card::NRANKS * Card::NRANKS, 0);
        int nt = 0;
        std::vector<std::array<int,3>> triples;
        for(int a = 0; a < Card::NRANKS; a++) for(int b = a; b < Card::NRANKS; b++) for(int c = b; c < Card::NRANKS; c++) {
          // every ordering of the three ranks maps to the same triple
          const int r[3] = {a, b, c};
          for(int i = 0; i < 3; i++) for(int j = 0; j < 3; j++) for(int k = 0; k < 3; k++)
            if(i != j and j != k and i != k) triple_index[(r[i] * Card::NRANKS + r[j]) * Card::NRANKS + r[k]] = nt;
          triples.push_back({a, b, c});
          nt++;
        }
        pair_triple.assign(NPAIRS * NTRIPLES, 0);
        for(int a = 0; a < Card::NRANKS; a++) for(int b = a; b < Card::NRANKS; b++) {
          for(int t = 0; t < NTRIPLES; t++) {
            std::array<int, Card::NRANKS> counts{};
            counts[a]++; counts[b]++;
            for(int x : triples[t]) counts[x]++;
            bool valid = true;
            for(int c : counts) valid = valid and c <= 4;
            if(not valid) continue;
            uint32_t product = RANK_PRIMES[a] * RANK_PRIMES[b];
            for(int x : triples[t]) product *= RANK_PRIMES[x];
            pair_triple[pair_index[a][b] * NTRIPLES + t] = by_product(product);
          }
        }
      }

      // 5-card hand without a flush, by the product of its rank primes
      uint16_t by_product(uint32_t product) const {
        uint32_t slot = product_slot(product);
        while(product_key[slot] != product) {
          assert(product_key[slot] != 0); // every valid 5-card product is in the table
          slot = (slot + 1) & ((1 << HASH_BITS) - 1);
        }
        return product_value[slot];
      }

      uint16_t five(const PartialHand & p) const {
        return p.suit_bits ? flush[p.rank_bits] : by_product(p.product);
      }
    };

    inline const HighTables & GetHighTables(bool ace_is_low) {
      static const HighTables tables_ace_low(true);    // thread-safe one-time initialisation
      static const HighTables tables_no_wheel(false);
      return ace_is_low ? tables_ace_low : tables_no_wheel;
    }

    inline RANKING_TYPE FastRankingHigh5(const Card *cs, bool ace_is_low = true) {
      const auto & T = GetHighTables(ace_is_low);
      return T.values[T.five(MakePartialHand(cs, NCARDS_PER_HAND))];
    }

    // Rank counts and per-suit rank bits of a hand
    struct HandShape {
      std::array<uint8_t, Card::NRANKS> counts{};
      std::array<CARD_TYPE, Card::NSUITS> suit_ranks{};
      explicit HandShape(const Card *cs, int n) {
        for(int i = 0; i < n; i++) {
          counts[cs[i].get_rank()]++;
          suit_ranks[cs[i].get_suit()] |= cs[i].get_rank_bits();
        }
      }
      // Rank bits of a suit with >= 5 cards, or 0 (with <= 9 cards at most one suit can have 5)
      CARD_TYPE flush_ranks() const {
        for(auto r : suit_ranks) if(std::popcount(r) >= NCARDS_PER_HAND) return r;
        return 0;
      }
    };

    // High hand of 5-7 cards (other sizes fall back to ComputeRankingHigh)
    inline RANKING_TYPE FastRankingHigh(const Card *cs, int n, bool ace_is_low = true) {
      if(n < NCARDS_PER_HAND or n > HighTables::MAXK) return ComputeRankingHigh(cs, n, true, ace_is_low);
      const auto & T = GetHighTables(ace_is_low);
      HandShape shape(cs, n);
      // With at most 7 cards a flush beats every hand without one (quads/full house need too many other suits)
      if(CARD_TYPE f = shape.flush_ranks()) return T.values[T.flush[f]];
      return T.values[T.rank_count[n][GetRankCountHash().hash(shape.counts, n)]];
    }

    inline std::string HandEvaluationToStringHighPoker(RANKING_TYPE ranking) {
      RANKING_TYPE block_mask = (1 << (n_bits_per_block_ranking)) - 1;
      RANKING_TYPE lowest_bits = ranking & block_mask;
      RANKING_TYPE middle_bits = (ranking & (block_mask << n_bits_per_block_ranking)) >> n_bits_per_block_ranking;;
      [[maybe_unused]] RANKING_TYPE high_bits = (ranking & (block_mask << 2*n_bits_per_block_ranking)) >> 2*n_bits_per_block_ranking;

#ifdef DEBUG
      std::cout << "Ranking to string:\n";
      std::cout << BitOPS::to_bit_string(ranking) << "\n";
      std::cout << BitOPS::to_bit_string(block_mask) << "\n";
      std::cout << BitOPS::to_bit_string(block_mask << n_bits_per_block_ranking) << "\n";
      std::cout << BitOPS::to_bit_string(block_mask << 2*n_bits_per_block_ranking) << "\n";
      std::cout << BitOPS::to_bit_string(lowest_bits) << "\n";
      std::cout << BitOPS::to_bit_string(middle_bits) << "\n";
      std::cout << BitOPS::to_bit_string(high_bits) << "\n";
#endif

      std::string s;
      switch(BitOPS::get_highest_set_bit_index(ranking)) {
        case STRAIGHT_FLUSH: 
          {
            CARD_TYPE ranks = lowest_bits;
            s = "Straight Flush " + FromCardBitsToCardString(ranks);
            break;
          }
        case QUADS: 
          {
            CARD_TYPE quads  = middle_bits;
            CARD_TYPE kicker = lowest_bits;
            s = "Four of a Kind (" + FromCardBitsToCardString(quads) + "s) with " + FromCardBitsToCardString(kicker) + " kicker";
            break;
          }
        case FULL_HOUSE: 
          {
            CARD_TYPE trips = middle_bits;
            CARD_TYPE pair  = lowest_bits;
            s = "Full House (" + FromCardBitsToCardString(trips) + "s) full of (" + FromCardBitsToCardString(pair) + "s)";
            break;
          }
        case FLUSH: 
          {
            CARD_TYPE ranks = lowest_bits;
            s = "Flush (" + FromCardBitsToCardString(ranks) + ") high";
            break;
          }
        case STRAIGHT: 
          {
            CARD_TYPE ranks = lowest_bits;
            s = "Straight (" + FromCardBitsToCardString(ranks) + ") high";
            break;
          }
        case TRIPS: 
          {
            CARD_TYPE trips = middle_bits;
            CARD_TYPE kickers = lowest_bits;
            s = "Three of a Kind of (" + FromCardBitsToCardString(trips) + "s) with (" + FromCardBitsToCardString(kickers) + ") kickers";
            break;
          }
        case TWO_PAIR:
          {
            CARD_TYPE pairs  = middle_bits;
            CARD_TYPE kicker = lowest_bits;
            s = "Two Pair (" + FromCardBitsToCardString(pairs) + ") with (" + FromCardBitsToCardString(kicker) + ") kicker";
            break;
          }
        case ONE_PAIR:
          {
            CARD_TYPE pair    = middle_bits;
            CARD_TYPE kickers = lowest_bits;
            s = "Pair of (" + FromCardBitsToCardString(pair) + "s) with (" + FromCardBitsToCardString(kickers) + ") kickers";
            break;
          }
        case HIGH_CARD:
          {
            CARD_TYPE kickers = lowest_bits;
            s = "High cards (" + FromCardBitsToCardString(kickers) + ")";
            break;
          }
        default: 
          {
            throw std::runtime_error("Evaluator::Not a valid scoring!");
            break;
          }
      }
      return s;
    }

    //============================================================
    // This class deals with 5cd-draw, HoldEM, Stud, ...
    //============================================================
    class EvaluatorHighPoker : public Evaluator {
      public:
      
        std::string get_name() const override { return "[HighPoker]"; }

        std::pair<std::string,std::string> HandEvaluationToString(const HandRanking & h) const override {
          return {"", HandEvaluationToStringHighPoker(h.hand_rank_high)};
        }

        HandRanking compute_hand_ranking(const Card * cs, int n, const Card * community_cards = nullptr, const int ncommunity_cards = 0) const override {
          HandRanking h;
          h.id = 0; 
          h.hand_rank_low = 0;
          // NB: If we have community cards then we assume the caller has placed them right behind the player cards
          // so that we don't have to do stuff
          if(community_cards != nullptr)
            h.hand_rank_high = FastRankingHigh(cs, n + ncommunity_cards, true);
          else
            h.hand_rank_high = FastRankingHigh(cs, n, true);
          return h;
        }
      
        std::pair<std::vector<std::string>,std::vector<std::string>> get_ranking_labels() override { return {{},HandRankingHighLabels}; };
        std::pair<int,int> get_lowest_scoring_class() const override { return {0, HIGH_CARD}; }

        bool has_low(const HandRanking & /*h*/) const override { return false; };
        bool has_high(const HandRanking & /*h*/) const override { return true; };
        bool low_game() const override { return false; }
        bool high_game() const override { return true; }
    };
  }
}

namespace TESTS {

  using namespace CARDS;
  using namespace EVALUATORS::HighPoker;

  namespace HighPoker {

    inline void TestEvaluatorHigh() {

      std::cout << "\n===============================================================\n";
      std::cout << "Running evaluator high tests\n";
      std::cout << "===============================================================\n";

      auto test_case = [](std::string cards_str, std::string result_str, bool ace_low = true, bool ace_high = true) {
        std::vector<Card> cs = CreateCards(cards_str);
        auto f = ComputeRankingHigh(cs.data(), cs.size(), ace_high, ace_low);
        std::cout << "EvaluatorHigh test Cards [" << cards_str << "]\n";
        std::cout << "Got evaluation " << std::setw(20) << f << " Bits: " << BitOPS::to_bit_string(f) << "\n";
        if(BitOPS::to_bit_string(f) != result_str) {
          std::cout << "Error got " << BitOPS::to_bit_string(f) << "\n";
          std::cout << "Expected  " << result_str << std::endl;
          throw std::runtime_error("Test Failed: TestEvaluatorHigh");
        }
        std::cout << HandEvaluationToStringHighPoker(f) << std::endl;
        std::cout << "\n";
      };

      test_case("As 2s 3s 4s 5s 6s",
          "0000000000000000000000010000000000000000000000000000000000111110", true, true);
      test_case("As 2s 3s 4s 5s",   
          "0000000000000000000000010000000000000000000000000000000000011111", true, true);
      test_case("As Ac Ah Ad 5d",   
          "0000000000000000000000001000000000100000000000000000000000010000", true, true);
      test_case("As Ac Ah Ad 2d",    
          "0000000000000000000000001000000000100000000000000000000000000010", true, true);
      test_case("Ks Kc Kd 6s 6c",   
          "0000000000000000000000000100000000010000000000000000000000100000", true, true);
      test_case("Ks Kc Kd 4s 4c",    
          "0000000000000000000000000100000000010000000000000000000000001000", true, true);
      test_case("Js Jc Jd Qs Qc",  
          "0000000000000000000000000100000000000100000000000000100000000000", true, true);
      test_case("As 2s 3s 4s 5s",  
          "0000000000000000000000000010000000000000000000000010000000011110", false, true);
      test_case("2s 4s 8s Ts Qs Ks", 
          "0000000000000000000000000010000000000000000000000001101010001000", true, true);
      test_case("2s 3s 4c 5d 6h 8h", 
          "0000000000000000000000000001000000000000000000000000000000111110", true, true);
      test_case("2s 2c 2d 3d 4h 6h",
          "0000000000000000000000000000100000000000000000100000000000101000", true, true);
      test_case("2s 2c 3d 3h 4h 6h", 
          "0000000000000000000000000000010000000000000001100000000000100000", true, true);
      test_case("2s 2c 3d 4h 5h 8h", 
          "0000000000000000000000000000001000000000000000100000000010011000", true, true);
      test_case("2s 4c 6d 8h 9s Qs", 
          "0000000000000000000000000000000100000000000000000000100110101000", true, true);
      
      // Boardway and not broadway (if ace is not high)
      test_case("As Kc Qd Jh Ts 2s", 
          "0000000000000000000000000001000000000000000000000011111000000000", true, true);
      test_case("As Kc Qd Jh Ts 2s", 
          "0000000000000000000000000000000100000000000000000001111000000010", true, false);
    }

  }
}
#endif
