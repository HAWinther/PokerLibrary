#ifndef EQUITY_HEADER
#define EQUITY_HEADER

//=====================================================================================
// Equity engine
//
//   auto r = EQUITY::CalculateEquity<EvaluatorHighPoker, 2, 5>(
//                {EQUITY::HandSpec::Cards("AsAh"), EQUITY::HandSpec::Range("KK,QQ", 2)}, "Kd7c2s");
//   r.players[0].equity, r.players[0].std_error, r.exact, ...
//
// - Each player is a HandSpec: a fixed hand, a partly known hand (the rest is dealt at random),
//   a random hand, or a range (one of its combos, uniformly).
// - Hands that share a card are never dealt together: a deal with a collision is rejected as a whole,
//   so every valid combination of hands is equally likely.
// - If every player's hand is complete (fixed or a range) and the number of showdowns is small,
//   the result is computed exactly by enumerating all hands and boards. Otherwise Monte Carlo,
//   with the standard error of each equity.
// - Runs on several threads, deterministic for a given seed and number of threads.
// - Draw games: give n_drawing_rounds and one DrawingStrategy per player.
//=====================================================================================

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "Card.h"
#include "DrawingStrategy.h"
#include "Evaluator.h"
#include "Range.h"
#include "Showdown.h"

namespace EQUITY {

  using CARDS::Card;
  using EVALUATORS::HandRanking;

  constexpr int MAX_PLAYERS = 23;

  // Mask with the bit of a card set (bit i = Card(i), same as the range masks)
  inline uint64_t CardBit(const Card & c) { return uint64_t(1) << (c.get_rank() + Card::NRANKS * c.get_suit()); }

  // "AsKd" or "As Kd" (any number of cards, also "") -> mask. Throws on duplicates or bad cards.
  inline uint64_t CardsToMask(const std::string & cards) {
    std::string s;
    for(char c : cards) if(c != ' ') s += c;
    if(s.size() % 2 != 0) throw std::runtime_error("Cannot read cards [" + cards + "]");
    uint64_t mask = 0;
    for(size_t i = 0; i < s.size(); i += 2) {
      const uint64_t bit = CardBit(Card(s.substr(i, 2)));
      if(mask & bit) throw std::runtime_error("Card " + s.substr(i, 2) + " appears twice in [" + cards + "]");
      mask |= bit;
    }
    return mask;
  }

  inline std::string MaskToString(uint64_t mask) {
    std::string s;
    for(uint64_t m = mask; m; m &= m - 1) s += Card(std::countr_zero(m)).get_card_string();
    return s;
  }

  //=====================================================================================
  // What we know about a player's hand
  //=====================================================================================
  struct HandSpec {
    std::vector<uint64_t> combos;   // non-empty: the hand is one of these (uniformly)
    uint64_t known = 0;             // otherwise: these cards are known and the rest are dealt at random
    std::string label;              // for printing

    // A fixed or partly known hand ("AsKd", "As", or "" for a random hand)
    static HandSpec Cards(const std::string & cards) {
      HandSpec h;
      h.known = CardsToMask(cards);
      h.label = cards == "" ? "random" : cards;
      return h;
    }
    // A range in the GenericRange syntax with ncards cards per hand
    static HandSpec Range(const std::string & range, int ncards) {
      RANGE::GenericRange r;
      r.generate_range(range, ncards);
      return FromRange(r, range);
    }
    static HandSpec FromRange(const RANGE::GenericRange & r, const std::string & label = "range") {
      HandSpec h;
      h.combos = r.get_range_masks();
      if(h.combos.empty()) throw std::runtime_error("The range [" + label + "] is empty");
      h.label = label;
      return h;
    }
  };

  struct EquityOptions {
    int64_t trials = 1000000;               // Monte Carlo showdowns
    bool allow_exact = true;                // enumerate exactly when it is cheap enough
    int64_t max_exact_showdowns = 5000000;  // ... i.e. at most this many showdowns
    int threads = 0;                        // 0 = all hardware threads
    uint64_t seed = 0;                      // 0 = random seed
    int n_drawing_rounds = 0;               // draw games
    std::vector<std::shared_ptr<STRATEGY::DrawingStrategy>> strategies; // one per player for draw games
  };

  struct PlayerResult {
    double equity = 0;        // average share of the pot
    double std_error = 0;     // standard error of the equity (0 if exact)
    double win_high = 0;      // fraction of showdowns where the player wins the whole high half alone
    double tie_high = 0;      // ... shares the high half
    double win_low = 0;       // ... wins the whole low half alone
    double tie_low = 0;       // ... shares the low half
    std::string label;
  };

  struct EquityResult {
    std::vector<PlayerResult> players;
    int64_t showdowns = 0;
    bool exact = false;
    std::string game;
    std::string board;
  };

  namespace detail {

    // Card(i) for i = 0..51, precomputed (constructing a Card from its index needs a division)
    inline const std::array<Card, Card::NCARDS> & CardTable() {
      static const std::array<Card, Card::NCARDS> table = [] {
        std::array<Card, Card::NCARDS> t;
        for(int i = 0; i < Card::NCARDS; i++) t[i] = Card(i);
        return t;
      }();
      return table;
    }

    // Fast unbiased-enough bounded random number (bias < n / 2^64)
    inline uint64_t RandomBelow(std::mt19937_64 & rng, uint64_t n) {
      return uint64_t((static_cast<unsigned __int128>(rng()) * n) >> 64);
    }

    struct Accumulator {
      int64_t n = 0;
      std::array<double, MAX_PLAYERS> share{}, share2{}, win_high{}, tie_high{}, win_low{}, tie_low{};

      void add(int nplayers, const double * total, const double * low, const double * high) {
        n++;
        for(int i = 0; i < nplayers; i++) {
          share[i] += total[i];
          share2[i] += total[i] * total[i];
          win_high[i] += high[i] == 1.0;
          tie_high[i] += high[i] > 0.0 and high[i] < 1.0;
          win_low[i] += low[i] == 1.0;
          tie_low[i] += low[i] > 0.0 and low[i] < 1.0;
        }
      }
      void merge(const Accumulator & o) {
        n += o.n;
        for(int i = 0; i < MAX_PLAYERS; i++) {
          share[i] += o.share[i]; share2[i] += o.share2[i];
          win_high[i] += o.win_high[i]; tie_high[i] += o.tie_high[i];
          win_low[i] += o.win_low[i]; tie_low[i] += o.tie_low[i];
        }
      }
    };

    // Evaluates all players for one deal and adds the result. cards[p] = NCARDS hole cards followed by the board.
    template<class EVALUATOR, int NCARDS, int NCOMMUNITY>
    inline void Showdown(const EVALUATOR & eval, int nplayers,
        std::array<std::array<Card, NCARDS + NCOMMUNITY>, MAX_PLAYERS> & cards, Accumulator & acc) {
      std::array<HandRanking, MAX_PLAYERS> rankings;
      std::array<bool, MAX_PLAYERS> active{};   // zero-initialised only to silence a GCC 11 false warning
      std::array<double, MAX_PLAYERS> total, low, high;
      for(int p = 0; p < nplayers; p++) {
        rankings[p] = eval.compute_hand_ranking(cards[p].data(), NCARDS, cards[p].data() + NCARDS, NCOMMUNITY);
        active[p] = true;
      }
      SHOWDOWN::SplitPot(eval, rankings.data(), active.data(), nplayers, total.data(), low.data(), high.data());
      acc.add(nplayers, total.data(), low.data(), high.data());
    }

    // Runs worker(0..nthreads-1) on nthreads threads and rethrows the first exception
    template<class F>
    inline void RunThreads(int nthreads, F && worker) {
      std::vector<std::thread> pool;
      std::vector<std::exception_ptr> errors(nthreads);
      auto guarded = [&](int t) { try { worker(t); } catch(...) { errors[t] = std::current_exception(); } };
      for(int t = 1; t < nthreads; t++) pool.emplace_back(guarded, t);
      guarded(0);
      for(auto & th : pool) th.join();
      for(auto & e : errors) if(e) std::rethrow_exception(e);
    }

    inline uint64_t Binomial(int n, int k) {
      if(k < 0 or k > n) return 0;
      uint64_t r = 1;
      for(int i = 1; i <= k; i++) r = r * (n - k + i) / i;
      return r;
    }
  }

  //=====================================================================================
  // The equity calculation
  //=====================================================================================
  template<class EVALUATOR, int NCARDS, int NCOMMUNITY>
  EquityResult CalculateEquity(const std::vector<HandSpec> & hands, const std::string & board = "",
      const EquityOptions & options = {}) {

    const int nplayers = hands.size();
    if(nplayers < 1 or nplayers > MAX_PLAYERS) throw std::runtime_error("CalculateEquity: 1 to " + std::to_string(MAX_PLAYERS) + " players");
    if(nplayers * NCARDS + NCOMMUNITY > Card::NCARDS) throw std::runtime_error("CalculateEquity: not enough cards in the deck for this many players");

    const uint64_t board_mask = CardsToMask(board);
    const int nboard_known = std::popcount(board_mask);
    if(nboard_known > NCOMMUNITY) throw std::runtime_error("CalculateEquity: the board [" + board + "] has too many cards");
    const int nboard_missing = NCOMMUNITY - nboard_known;

    // Board cards in a fixed order (the known ones first)
    std::array<Card, NCOMMUNITY + 1> board_known{};
    {
      int k = 0;
      for(uint64_t m = board_mask; m; m &= m - 1) board_known[k++] = detail::CardTable()[std::countr_zero(m)];
    }

    // Validate the hands
    for(int p = 0; p < nplayers; p++) {
      const auto & h = hands[p];
      if(h.combos.empty()) {
        if(std::popcount(h.known) > NCARDS) throw std::runtime_error("Player " + std::to_string(p+1) + " has more than " + std::to_string(NCARDS) + " cards");
        if(h.known & board_mask) throw std::runtime_error("Player " + std::to_string(p+1) + " has a card that is on the board");
        for(int q = 0; q < p; q++)
          if(hands[q].combos.empty() and (hands[q].known & h.known)) throw std::runtime_error("Players " + std::to_string(q+1) + " and " + std::to_string(p+1) + " share a card");
      } else {
        for(uint64_t c : h.combos)
          if(std::popcount(c) != NCARDS) throw std::runtime_error("Player " + std::to_string(p+1) + ": range combos must have " + std::to_string(NCARDS) + " cards");
      }
    }
    const bool draw_game = options.n_drawing_rounds > 0;
    if(draw_game and int(options.strategies.size()) != nplayers)
      throw std::runtime_error("CalculateEquity: a draw game needs one drawing strategy per player");

    int nthreads = options.threads > 0 ? options.threads : int(std::max(1u, std::thread::hardware_concurrency()));
    uint64_t seed = options.seed;
    if(seed == 0) seed = (uint64_t(std::random_device{}()) << 32) ^ std::random_device{}();

    EquityResult result;
    result.game = EVALUATOR().get_name();
    result.board = board;
    std::vector<detail::Accumulator> acc(nthreads);

    //=========================================================
    // Exact enumeration: all players complete, no draws, few enough showdowns
    //=========================================================
    bool all_complete = true;
    double max_tuples = 1.0;
    for(auto & h : hands) {
      if(h.combos.empty() and std::popcount(h.known) != NCARDS) all_complete = false;
      max_tuples *= h.combos.empty() ? 1.0 : double(h.combos.size());
    }
    const double boards_per_tuple = double(detail::Binomial(Card::NCARDS - nboard_known - nplayers * NCARDS, nboard_missing));
    const bool exact = options.allow_exact and all_complete and not draw_game
      and max_tuples * boards_per_tuple <= double(options.max_exact_showdowns);

    if(exact) {
      // All valid (non-colliding) combinations of hands
      std::vector<std::array<uint64_t, MAX_PLAYERS>> tuples;
      std::array<uint64_t, MAX_PLAYERS> current{};
      auto enumerate = [&](auto && self, int p, uint64_t used) -> void {
        if(p == nplayers) { tuples.push_back(current); return; }
        if(hands[p].combos.empty()) {
          if(used & hands[p].known) return;
          current[p] = hands[p].known;
          self(self, p + 1, used | hands[p].known);
          return;
        }
        for(uint64_t c : hands[p].combos) {
          if(used & c) continue;
          current[p] = c;
          self(self, p + 1, used | c);
        }
      };
      enumerate(enumerate, 0, board_mask);
      if(tuples.empty()) throw std::runtime_error("CalculateEquity: the hands/ranges always share a card");

      auto worker = [&](int t) {
        const EVALUATOR eval;
        const auto & card_table = detail::CardTable();
        std::array<std::array<Card, NCARDS + NCOMMUNITY>, MAX_PLAYERS> cards;
        std::array<Card, Card::NCARDS> rest;
        for(size_t i = t; i < tuples.size(); i += nthreads) {
          uint64_t used = board_mask;
          for(int p = 0; p < nplayers; p++) {
            int k = 0;
            for(uint64_t m = tuples[i][p]; m; m &= m - 1) cards[p][k++] = card_table[std::countr_zero(m)];
            if constexpr(NCOMMUNITY > 0) for(int b = 0; b < nboard_known; b++) cards[p][NCARDS + b] = board_known[b];
            used |= tuples[i][p];
          }
          int nrest = 0;
          for(uint64_t m = ~used & ((uint64_t(1) << Card::NCARDS) - 1); m; m &= m - 1) rest[nrest++] = card_table[std::countr_zero(m)];
          EVALUATORS::ForEachCardSubset(rest.data(), nrest, nboard_missing, [&](const Card * extra) {
            if constexpr(NCOMMUNITY > 0)
              for(int p = 0; p < nplayers; p++)
                for(int b = 0; b < nboard_missing; b++) cards[p][NCARDS + nboard_known + b] = extra[b];
            detail::Showdown<EVALUATOR, NCARDS, NCOMMUNITY>(eval, nplayers, cards, acc[t]);
          });
        }
      };
      detail::RunThreads(nthreads, worker);
    }

    //=========================================================
    // Monte Carlo
    //=========================================================
    else {
      std::atomic<bool> impossible{false};
      auto worker = [&](int t) {
        const EVALUATOR eval;
        const auto & card_table = detail::CardTable();
        std::mt19937_64 rng(seed + 0x9E3779B97F4A7C15ull * uint64_t(t + 1));
        const int64_t ntrials = options.trials / nthreads + (t < options.trials % nthreads ? 1 : 0);
        std::array<std::array<Card, NCARDS + NCOMMUNITY>, MAX_PLAYERS> cards;
        std::array<uint64_t, MAX_PLAYERS> hand;
        std::array<Card, Card::NCARDS> deck;
        int ndeck = 0;
        uint64_t deck_used = ~uint64_t(0);   // the known cards the deck was built for (none yet)
        std::vector<Card> discards;

        for(int64_t trial = 0; trial < ntrials; trial++) {
          // 1) The hands from the ranges / known cards; reject the whole deal if two hands collide
          uint64_t used = board_mask;
          for(int attempt = 0; ; attempt++) {
            if(attempt == 100000) { impossible = true; return; }
            used = board_mask;
            bool ok = true;
            for(int p = 0; p < nplayers and ok; p++) {
              const auto & h = hands[p];
              hand[p] = h.combos.empty() ? h.known : h.combos[detail::RandomBelow(rng, h.combos.size())];
              ok = (used & hand[p]) == 0;
              used |= hand[p];
            }
            if(ok) break;
          }

          // 2) The rest of the deck, dealt with a partial Fisher-Yates shuffle. The deck only has to be rebuilt
          //    when the known cards change (e.g. a new combo from a range): a partial shuffle leaves it a
          //    permutation of the same cards, which is all the next shuffle needs.
          if(used != deck_used or draw_game) {
            ndeck = 0;
            for(uint64_t m = ~used & ((uint64_t(1) << Card::NCARDS) - 1); m; m &= m - 1) deck[ndeck++] = card_table[std::countr_zero(m)];
            deck_used = used;
          }
          int top = 0;
          auto deal = [&]() -> Card {
            if(top == ndeck) {
              // Out of cards (only possible in draw games): reshuffle the discards
              if(discards.empty()) throw std::runtime_error("CalculateEquity: ran out of cards");
              ndeck = 0; top = 0;
              for(auto & c : discards) deck[ndeck++] = c;
              discards.clear();
            }
            const int j = top + int(detail::RandomBelow(rng, ndeck - top));
            std::swap(deck[top], deck[j]);
            return deck[top++];
          };

          for(int p = 0; p < nplayers; p++) {
            int k = 0;
            for(uint64_t m = hand[p]; m; m &= m - 1) cards[p][k++] = card_table[std::countr_zero(m)];
            while(k < NCARDS) cards[p][k++] = deal();
          }
          if constexpr(NCOMMUNITY > 0) {
            for(int b = 0; b < nboard_known; b++)
              for(int p = 0; p < nplayers; p++) cards[p][NCARDS + b] = board_known[b];
            for(int b = nboard_known; b < NCOMMUNITY; b++) {
              const Card c = deal();
              for(int p = 0; p < nplayers; p++) cards[p][NCARDS + b] = c;
            }
          }

          // 3) Draws
          if(draw_game) {
            discards.clear();
            for(int round = 0; round < options.n_drawing_rounds; round++) {
              for(int p = 0; p < nplayers; p++) {
                int keep = NCARDS;
                options.strategies[p]->apply_drawing_strategy(round, cards[p].data(), NCARDS, keep);
                for(int k = keep; k < NCARDS; k++) discards.push_back(cards[p][k]);
                for(int k = keep; k < NCARDS; k++) cards[p][k] = deal();
              }
            }
          }

          detail::Showdown<EVALUATOR, NCARDS, NCOMMUNITY>(eval, nplayers, cards, acc[t]);
        }
      };
      detail::RunThreads(nthreads, worker);
      if(impossible) throw std::runtime_error("CalculateEquity: could not deal non-overlapping hands from the ranges (100000 attempts)");
    }

    // Combine
    detail::Accumulator total;
    for(auto & a : acc) total.merge(a);
    result.exact = exact;
    result.showdowns = total.n;
    result.players.resize(nplayers);
    const double n = double(std::max<int64_t>(total.n, 1));
    for(int p = 0; p < nplayers; p++) {
      auto & r = result.players[p];
      r.label = hands[p].label;
      r.equity = total.share[p] / n;
      const double var = std::max(0.0, total.share2[p] / n - r.equity * r.equity);
      r.std_error = exact ? 0.0 : std::sqrt(var / n);
      r.win_high = total.win_high[p] / n;
      r.tie_high = total.tie_high[p] / n;
      r.win_low = total.win_low[p] / n;
      r.tie_low = total.tie_low[p] / n;
    }
    return result;
  }

  // Convenience: hands as strings ("AsKd", "As", "" = random)
  template<class EVALUATOR, int NCARDS, int NCOMMUNITY>
  EquityResult CalculateEquity(const std::vector<std::string> & hands, const std::string & board = "",
      const EquityOptions & options = {}) {
    std::vector<HandSpec> specs;
    for(auto & h : hands) specs.push_back(HandSpec::Cards(h));
    return CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY>(specs, board, options);
  }

  // Convenience: every player is a range
  template<class EVALUATOR, int NCARDS, int NCOMMUNITY>
  EquityResult CalculateRangeEquity(const std::vector<std::string> & ranges, const std::string & board = "",
      const EquityOptions & options = {}) {
    std::vector<HandSpec> specs;
    for(auto & r : ranges) specs.push_back(HandSpec::Range(r, NCARDS));
    return CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY>(specs, board, options);
  }

  // Prints a result
  inline void PrintEquity(const EquityResult & r, bool high_game = true, bool low_game = false, std::ostream & out = std::cout) {
    out << "==============================================================================\n";
    out << "Equity " << r.game << (r.board.empty() ? "" : "  board [" + r.board + "]")
        << "  (" << (r.exact ? "exact, " : "Monte Carlo, ") << r.showdowns << " showdowns)\n";
    for(auto & p : r.players) {
      out << "  " << std::left << std::setw(20) << p.label << std::right << std::fixed << std::setprecision(2)
          << std::setw(7) << 100 * p.equity << " %";
      if(not r.exact) out << "  +- " << std::setprecision(3) << 100 * p.std_error << " %";
      out << std::setprecision(2);
      if(high_game) out << "   high win " << 100 * p.win_high << " % tie " << 100 * p.tie_high << " %";
      if(low_game) out << "   low win " << 100 * p.win_low << " % tie " << 100 * p.tie_low << " %";
      out << "\n";
      out.unsetf(std::ios::fixed);
    }
    out << "==============================================================================\n";
  }
}

#endif
