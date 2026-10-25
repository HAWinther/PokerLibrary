#ifndef TESTS_BRUTEFORCE_HEADER
#define TESTS_BRUTEFORCE_HEADER

//=====================================================================================
// Brute-force regression tests for the evaluators.
//
// 1) Exhaustive 5-card tests: every one of the 2,598,960 five-card hands is ranked by
//    a simple, independent reference evaluator (written from the rules, sharing no code
//    with the library) and we check that the library orders all hands identically
//    (same winner, same ties). Badugi is checked exhaustively for 4 and 5 cards.
//
// 2) Random "best legal 5-card hand" tests: for 6/7-card games, Omaha (2 from hand +
//    3 from board, 4-6 hole cards, 3-5 board cards) and the hi/lo evaluators we compare
//    the library to the best over all legal 5-card subsets, ranked by the (now verified)
//    5-card evaluator.
//
// 3) An end-to-end equity check: Monte Carlo ComputeEquity vs exact enumeration.
//
// Every test throws std::runtime_error with the offending hand on failure.
//=====================================================================================

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Card.h"
#include "EvaluatorHigh.h"
#include "EvaluatorA5Lowball.h"
#include "Evaluator27Lowball.h"
#include "EvaluatorOmaha.h"
#include "EvaluatorBadugi.h"
#include "EvaluatorHighLow.h"
#include "Useful.h"
#include "Utils.h"
#include "StartingHands.h"
#include <cstdio>
#include "Equity.h"
#include "Showdown.h"

namespace TESTS {
  namespace BruteForce {

    using CARDS::Card;
    using EVALUATORS::RANKING_TYPE;

    //=================================================================
    // Small helpers
    //=================================================================
    inline std::string HandString(const Card *cs, int n) {
      std::string s;
      for(int i = 0; i < n; i++) s += cs[i].get_card_string() + (i + 1 < n ? " " : "");
      return s;
    }

    inline void Fail(const std::string & test, const std::string & msg) {
      throw std::runtime_error("Test Failed: BruteForce::" + test + " : " + msg);
    }

    // Value of a card for the reference evaluators: 2..14 with the ace high, 1..13 with the ace low
    inline int RefValue(const Card & c, bool ace_high) {
      const int r = c.get_rank(); // 0 = A, 1 = 2, ..., 12 = K
      if(r == 0) return ace_high ? 14 : 1;
      return r + 1;
    }

    // Groups the card values by multiplicity: sorted by (count desc, value desc)
    // e.g. K K 7 7 2 -> {(2,13),(2,7),(1,2)}
    inline std::vector<std::pair<int,int>> RefGroups(const std::array<int,5> & v) {
      std::array<int,15> count{};
      for(int x : v) count[x]++;
      std::vector<std::pair<int,int>> g;
      for(int x = 14; x >= 1; x--) if(count[x] > 0) g.push_back({count[x], x});
      std::stable_sort(g.begin(), g.end(), [](auto & a, auto & b){ return a.first > b.first; });
      return g;
    }

    // Packs a category and up to 5 tie-break values into an integer (lexicographic order)
    inline uint64_t RefPack(int category, const std::vector<int> & tiebreak) {
      uint64_t key = category;
      for(int i = 0; i < 5; i++) key = key * 16 + (i < int(tiebreak.size()) ? tiebreak[i] : 0);
      return key;
    }

    //=================================================================
    // Reference evaluator: 5-card high poker (larger key = better hand)
    // wheel_is_straight = false gives the 2-7 lowball ordering (A is only high, A2345 is no straight)
    //=================================================================
    inline uint64_t RefHigh5(const Card *cs, bool wheel_is_straight) {
      std::array<int,5> v;
      for(int i = 0; i < 5; i++) v[i] = RefValue(cs[i], true);
      bool flush = true;
      for(int i = 1; i < 5; i++) flush = flush and cs[i].get_suit() == cs[0].get_suit();
      auto g = RefGroups(v);
      int straight_top = 0;
      if(g.size() == 5) {
        std::array<int,5> s = v;
        std::sort(s.begin(), s.end());
        if(s[4] - s[0] == 4) straight_top = s[4];
        else if(wheel_is_straight and s[0] == 2 and s[1] == 3 and s[2] == 4 and s[3] == 5 and s[4] == 14) straight_top = 5;
      }
      std::vector<int> tb;
      for(auto & p : g) tb.push_back(p.second);
      if(straight_top and flush)              return RefPack(8, {straight_top});
      if(g[0].first == 4)                     return RefPack(7, tb);
      if(g[0].first == 3 and g[1].first == 2) return RefPack(6, tb);
      if(flush)                               return RefPack(5, tb);
      if(straight_top)                        return RefPack(4, {straight_top});
      if(g[0].first == 3)                     return RefPack(3, tb);
      if(g[0].first == 2 and g[1].first == 2) return RefPack(2, tb);
      if(g[0].first == 2)                     return RefPack(1, tb);
      return RefPack(0, tb);
    }

    //=================================================================
    // Reference evaluator: 5-card A-5 lowball (smaller key = better hand)
    // Straights and flushes don't count, the ace is low.
    //=================================================================
    inline uint64_t RefA5Low5(const Card *cs) {
      std::array<int,5> v;
      for(int i = 0; i < 5; i++) v[i] = RefValue(cs[i], false);
      auto g = RefGroups(v);
      std::vector<int> tb;
      for(auto & p : g) tb.push_back(p.second);
      int category = 0;
      if(g[0].first == 4) category = 5;
      else if(g[0].first == 3 and g[1].first == 2) category = 4;
      else if(g[0].first == 3) category = 3;
      else if(g[0].first == 2 and g[1].first == 2) category = 2;
      else if(g[0].first == 2) category = 1;
      return RefPack(category, tb);
    }

    //=================================================================
    // Reference evaluator: Badugi with the ace low (smaller key = better hand)
    // Best = most cards with distinct ranks *and* distinct suits, then the lowest cards
    // (compared from the highest card down).
    //=================================================================
    inline uint64_t RefBadugi(const Card *cs, int n) {
      uint64_t best = ~uint64_t(0);
      for(int mask = 1; mask < (1 << n); mask++) {
        int ranks = 0, suits = 0, size = 0;
        bool ok = true;
        for(int i = 0; i < n and ok; i++) {
          if(not (mask >> i & 1)) continue;
          const int r = 1 << cs[i].get_rank(), s = 1 << cs[i].get_suit();
          ok = not (ranks & r) and not (suits & s);
          ranks |= r; suits |= s; size++;
        }
        if(not ok) continue;
        // Same encoding as the library: category bit (16 + 4 - size), then the rank bits
        best = std::min(best, (uint64_t(1) << (16 + 4 - size)) | uint64_t(ranks));
      }
      return best;
    }

    //=================================================================
    // Checks that the library ordering equals the reference ordering
    // over a list of (reference key, library value) pairs.
    // lib_larger_is_better / ref_larger_is_better give the direction of each.
    //=================================================================
    template<class GETHAND>
    inline void CheckSameOrdering(const std::string & test, std::vector<std::pair<uint64_t,RANKING_TYPE>> & v,
        bool same_direction, GETHAND && describe) {
      std::vector<uint32_t> idx(v.size());
      for(uint32_t i = 0; i < idx.size(); i++) idx[i] = i;
      std::sort(idx.begin(), idx.end(), [&](uint32_t a, uint32_t b){ return v[a].first < v[b].first; });
      for(size_t k = 1; k < idx.size(); k++) {
        const auto & a = v[idx[k-1]];
        const auto & b = v[idx[k]];
        bool ok;
        if(a.first == b.first) ok = (a.second == b.second);
        else ok = same_direction ? (a.second < b.second) : (a.second > b.second);
        if(not ok)
          Fail(test, "ordering differs from the reference for [" + describe(idx[k-1]) + "] vs [" + describe(idx[k]) + "]");
      }
    }

    //=================================================================
    // 1) Exhaustive tests over all 5-card hands
    //=================================================================
    inline void TestExhaustiveFiveCardHands() {
      std::cout << "BruteForce: exhaustive 5-card tests (2,598,960 hands per evaluator)\n";
      std::vector<std::array<Card,5>> hands;
      hands.reserve(2598960);
      for(int a = 0; a < 52; a++) for(int b = a+1; b < 52; b++) for(int c = b+1; c < 52; c++)
        for(int d = c+1; d < 52; d++) for(int e = d+1; e < 52; e++)
          hands.push_back({Card(a), Card(b), Card(c), Card(d), Card(e)});
      auto describe = [&](uint32_t i){ return HandString(hands[i].data(), 5); };

      std::vector<std::pair<uint64_t,RANKING_TYPE>> v(hands.size());

      // High poker (A2345 is a straight)
      for(size_t i = 0; i < hands.size(); i++)
        v[i] = {RefHigh5(hands[i].data(), true), EVALUATORS::HighPoker::ComputeRankingHigh(hands[i].data(), 5, true, true)};
      CheckSameOrdering("HighPoker 5 cards", v, true, describe);

      // The table-driven fast evaluator must give exactly the same values
      for(size_t i = 0; i < hands.size(); i++) {
        const Card *cs = hands[i].data();
        if(EVALUATORS::HighPoker::FastRankingHigh5(cs, true) != EVALUATORS::HighPoker::ComputeRankingHigh(cs, 5, true, true))
          Fail("FastRankingHigh5 (ace low)", describe(i));
        if(EVALUATORS::HighPoker::FastRankingHigh5(cs, false) != EVALUATORS::HighPoker::ComputeRankingHigh(cs, 5, true, false))
          Fail("FastRankingHigh5 (no wheel)", describe(i));
      }

      // 2-7 lowball (A is high only, A2345 is no straight). Lower library value = better = lower reference key.
      for(size_t i = 0; i < hands.size(); i++)
        v[i] = {RefHigh5(hands[i].data(), false), EVALUATORS::DueceToSevenLowball::ComputeRanking27Lowball(hands[i].data(), 5)};
      CheckSameOrdering("27Lowball 5 cards", v, true, describe);

      // A-5 lowball, no qualifier (smaller = better for both)
      for(size_t i = 0; i < hands.size(); i++)
        v[i] = {RefA5Low5(hands[i].data()), EVALUATORS::A5Lowball::ComputeRankingA5Lowball(hands[i].data(), 5)};
      CheckSameOrdering("A5Lowball 5 cards", v, true, describe);

      // A-5 lowball with an 8-or-better qualifier: qualifies iff 5 distinct ranks all <= 8,
      // and a qualifying hand keeps its unqualified value
      for(size_t i = 0; i < hands.size(); i++) {
        const Card *cs = hands[i].data();
        int ranks = 0; bool all_low = true;
        for(int k = 0; k < 5; k++) { ranks |= 1 << cs[k].get_rank(); all_low = all_low and cs[k].get_rank() < 8; }
        const bool qualifies = all_low and std::popcount(unsigned(ranks)) == 5;
        const auto q = EVALUATORS::A5Lowball::ComputeRankingA5Lowball(cs, 5, 8);
        const auto expected = qualifies ? EVALUATORS::A5Lowball::ComputeRankingA5Lowball(cs, 5) : RANKING_TYPE(-1);
        if(q != expected) Fail("A5Lowball 8-qualifier", HandString(cs, 5));
      }

      // Badugi with 5 cards (exact encoding matches the reference)
      for(size_t i = 0; i < hands.size(); i++) {
        if(EVALUATORS::Badugi::ComputeRankingBadugi(hands[i].data(), 5, false) != RefBadugi(hands[i].data(), 5))
          Fail("Badugi 5 cards", describe(i));
      }

      // Badugi with 4 cards (all 270,725 hands)
      for(int a = 0; a < 52; a++) for(int b = a+1; b < 52; b++) for(int c = b+1; c < 52; c++) for(int d = c+1; d < 52; d++) {
        std::array<Card,4> cs{Card(a), Card(b), Card(c), Card(d)};
        if(EVALUATORS::Badugi::ComputeRankingBadugi(cs.data(), 4, false) != RefBadugi(cs.data(), 4))
          Fail("Badugi 4 cards", HandString(cs.data(), 4));
      }
      std::cout << "BruteForce: exhaustive 5-card tests passed\n";
    }

    //=================================================================
    // 1b) Exhaustive 7-card test: the table-driven FastRankingHigh against ComputeRankingHigh
    //     for all 133,784,560 seven-card hands (multithreaded, a few seconds)
    //=================================================================
    inline void TestExhaustiveSevenCardHigh() {
      std::cout << "BruteForce: exhaustive 7-card test of FastRankingHigh (133,784,560 hands)\n";
      const int nthreads = std::max(1u, std::thread::hardware_concurrency());
      std::vector<std::string> failures(nthreads);
      EVALUATORS::HighPoker::GetHighTables(true); // build the tables once before the threads start
      auto work = [&](int t) {
        std::array<Card,52> C;
        for(int i = 0; i < 52; i++) C[i] = Card(i);
        for(int a = t; a < 52; a += nthreads) for(int b = a+1; b < 52; b++) for(int c = b+1; c < 52; c++)
        for(int d = c+1; d < 52; d++) for(int e = d+1; e < 52; e++) for(int f = e+1; f < 52; f++) for(int g = f+1; g < 52; g++) {
          std::array<Card,7> h{C[a], C[b], C[c], C[d], C[e], C[f], C[g]};
          if(EVALUATORS::HighPoker::FastRankingHigh(h.data(), 7, true) != EVALUATORS::HighPoker::ComputeRankingHigh(h.data(), 7, true, true)) {
            failures[t] = HandString(h.data(), 7);
            return;
          }
        }
      };
      std::vector<std::thread> pool;
      for(int t = 1; t < nthreads; t++) pool.emplace_back(work, t);
      work(0);
      for(auto & th : pool) th.join();
      for(auto & f : failures) if(not f.empty()) Fail("FastRankingHigh 7 cards", f);
      std::cout << "BruteForce: exhaustive 7-card test passed\n";
    }

    //=================================================================
    // 2) Random tests against "best legal 5-card hand"
    //=================================================================
    inline std::vector<Card> RandomCards(std::mt19937 & rng, int n) {
      std::array<int,52> deck;
      for(int i = 0; i < 52; i++) deck[i] = i;
      std::vector<Card> cs;
      for(int i = 0; i < n; i++) {
        std::uniform_int_distribution<int> d(i, 51);
        std::swap(deck[i], deck[d(rng)]);
        cs.push_back(Card(deck[i]));
      }
      return cs;
    }

    inline RANKING_TYPE BestHigh(const Card *cs, int n, bool ace_low) {
      RANKING_TYPE best = 0;
      EVALUATORS::ForEachCardSubset(cs, n, 5, [&](const Card *f){
        best = std::max(best, EVALUATORS::HighPoker::ComputeRankingHigh(f, 5, true, ace_low)); });
      return best;
    }
    inline RANKING_TYPE Best27(const Card *cs, int n) {
      RANKING_TYPE best = RANKING_TYPE(-1);
      EVALUATORS::ForEachCardSubset(cs, n, 5, [&](const Card *f){
        best = std::min(best, EVALUATORS::HighPoker::ComputeRankingHigh(f, 5, true, false)); });
      return best;
    }
    inline RANKING_TYPE BestA5(const Card *cs, int n, int qualifier) {
      RANKING_TYPE best = RANKING_TYPE(-1);
      EVALUATORS::ForEachCardSubset(cs, n, 5, [&](const Card *f){
        best = std::min(best, EVALUATORS::A5Lowball::ComputeRankingA5Lowball(f, 5, qualifier)); });
      return best;
    }

    inline void TestRandomBestOfSubsets(int ntries = 50000, unsigned seed = 2024) {
      std::cout << "BruteForce: random best-of-subsets tests (" << ntries << " hands per case)\n";
      std::mt19937 rng(seed);

      for(int t = 0; t < ntries; t++) {
        for(int n : {6, 7}) {
          auto c = RandomCards(rng, n);
          const std::string h = HandString(c.data(), n);
          if(EVALUATORS::HighPoker::ComputeRankingHigh(c.data(), n, true, true) != BestHigh(c.data(), n, true)) Fail("HighPoker " + std::to_string(n) + " cards", h);
          if(EVALUATORS::HighPoker::FastRankingHigh(c.data(), n, true) != EVALUATORS::HighPoker::ComputeRankingHigh(c.data(), n, true, true)) Fail("FastRankingHigh " + std::to_string(n) + " cards", h);
          if(EVALUATORS::HighPoker::FastRankingHigh(c.data(), n, false) != EVALUATORS::HighPoker::ComputeRankingHigh(c.data(), n, true, false)) Fail("FastRankingHigh (no wheel) " + std::to_string(n) + " cards", h);
          if(EVALUATORS::HighPoker::ComputeRankingHigh(c.data(), n, true, false) != BestHigh(c.data(), n, false)) Fail("HighPoker (no wheel) " + std::to_string(n) + " cards", h);
          if(EVALUATORS::DueceToSevenLowball::ComputeRanking27Lowball(c.data(), n) != Best27(c.data(), n)) Fail("27Lowball " + std::to_string(n) + " cards", h);
          if(EVALUATORS::A5Lowball::ComputeRankingA5Lowball(c.data(), n) != BestA5(c.data(), n, Card::NRANKS+1)) Fail("A5Lowball " + std::to_string(n) + " cards", h);
          if(EVALUATORS::A5Lowball::ComputeRankingA5Lowball(c.data(), n, 8) != BestA5(c.data(), n, 8)) Fail("A5Lowball 8-qualifier " + std::to_string(n) + " cards", h);
        }

        // Flush-heavy hands (5-7 cards of one suit among 7) for the table-driven evaluators
        {
          std::array<int,52> deck; for(int i = 0; i < 52; i++) deck[i] = i;
          const int suit = t % 4, nsuited = 5 + t % 3;
          std::vector<int> suited, other;
          for(int i = 0; i < 52; i++) (i / 13 == suit ? suited : other).push_back(i);
          std::shuffle(suited.begin(), suited.end(), rng);
          std::shuffle(other.begin(), other.end(), rng);
          std::vector<Card> c;
          for(int i = 0; i < nsuited; i++) c.push_back(Card(suited[i]));
          for(int i = nsuited; i < 7; i++) c.push_back(Card(other[i]));
          const std::string h = HandString(c.data(), 7);
          if(EVALUATORS::HighPoker::FastRankingHigh(c.data(), 7, true) != BestHigh(c.data(), 7, true)) Fail("FastRankingHigh flush 7 cards", h);
          if(EVALUATORS::DueceToSevenLowball::ComputeRanking27Lowball(c.data(), 7) != Best27(c.data(), 7)) Fail("27Lowball flush 7 cards", h);
        }

        // Stud8 evaluator class (7 cards, high + 8-or-better low)
        {
          auto c = RandomCards(rng, 7);
          EVALUATORS::HighLow::EvaluatorHighA5Low<8,0> e;
          auto r = e.compute_hand_ranking(c.data(), 7);
          if(r.hand_rank_high != BestHigh(c.data(), 7, true) or r.hand_rank_low != BestA5(c.data(), 7, 8))
            Fail("EvaluatorHighA5Low<8,0> 7 cards", HandString(c.data(), 7));
        }

        // Omaha (2 from the hand, 3 from the board) for 4-6 hole cards and 3-5 board cards
        for(int nhole : {4, 5, 6}) {
          for(int nboard : {3, 4, 5}) {
            if(nboard != 5 and nhole != 4) continue;
            auto c = RandomCards(rng, nhole + nboard);
            const Card *hole = c.data(), *board = c.data() + nhole;
            RANKING_TYPE best_high = 0, best_low = RANKING_TYPE(-1), best_low_nq = RANKING_TYPE(-1);
            EVALUATORS::ForEachHoleBoardCombination(hole, nhole, board, nboard, 2, [&](const Card *f){
              best_high = std::max(best_high, EVALUATORS::HighPoker::ComputeRankingHigh(f, 5, true, true));
              best_low = std::min(best_low, EVALUATORS::A5Lowball::ComputeRankingA5Lowball(f, 5, 8));
              best_low_nq = std::min(best_low_nq, EVALUATORS::A5Lowball::ComputeRankingA5Lowball(f, 5));
            });
            const std::string h = "hand " + HandString(hole, nhole) + " | board " + HandString(board, nboard);
            if(EVALUATORS::Omaha::ComputeRankingOmaha(hole, nhole, board, nboard) != best_high) Fail("Omaha high", h);
            if(EVALUATORS::Omaha::ComputeRankingOmahaLow(hole, nhole, board, nboard, 8) != best_low) Fail("Omaha low (8)", h);
            if(EVALUATORS::Omaha::ComputeRankingOmahaLow(hole, nhole, board, nboard, Card::NRANKS+1) != best_low_nq) Fail("Omaha low (no qualifier)", h);
          }
        }
      }
      std::cout << "BruteForce: random best-of-subsets tests passed\n";
    }

    //=================================================================
    // 3) End-to-end: Monte Carlo equity (Game + Deck + evaluator) vs exact enumeration
    //=================================================================
    inline double ExactHoldemEquity(const std::string & h1, const std::string & h2) {
      auto a = CARDS::CreateCards(h1.substr(0,2) + " " + h1.substr(2,2));
      auto b = CARDS::CreateCards(h2.substr(0,2) + " " + h2.substr(2,2));
      std::vector<Card> rest;
      for(int i = 0; i < 52; i++) {
        Card c(i);
        bool used = false;
        for(auto & x : a) used = used or x.get_card_bits() == c.get_card_bits();
        for(auto & x : b) used = used or x.get_card_bits() == c.get_card_bits();
        if(not used) rest.push_back(c);
      }
      double share = 0.0; long nboards = 0;
      EVALUATORS::ForEachCardSubset(rest.data(), rest.size(), 5, [&](const Card *bd){
        std::array<Card,7> ca{a[0], a[1], bd[0], bd[1], bd[2], bd[3], bd[4]};
        std::array<Card,7> cb{b[0], b[1], bd[0], bd[1], bd[2], bd[3], bd[4]};
        auto ra = EVALUATORS::HighPoker::ComputeRankingHigh(ca.data(), 7);
        auto rb = EVALUATORS::HighPoker::ComputeRankingHigh(cb.data(), 7);
        share += ra > rb ? 1.0 : (ra == rb ? 0.5 : 0.0);
        nboards++;
      });
      return share / nboards;
    }

    // Exact equity of range vs range on a flop, by plain enumeration (independent of Equity.h)
    inline double ExactHoldemRangeEquityOnFlop(const std::string & r1, const std::string & r2, const std::string & flop) {
      RANGE::GenericRange a, b;
      a.generate_range(r1, 2);
      b.generate_range(r2, 2);
      auto board = CARDS::CreateCards(flop.substr(0,2) + " " + flop.substr(2,2) + " " + flop.substr(4,2));
      double share = 0.0; long n = 0;
      for(uint64_t ma : a.get_range_masks()) for(uint64_t mb : b.get_range_masks()) {
        uint64_t used = ma | mb;
        for(auto & c : board) used |= uint64_t(1) << (c.get_rank() + 13 * c.get_suit());
        if(std::popcount(used) != 7) continue;   // collision
        std::vector<Card> ca, cb, rest;
        for(int i = 0; i < 52; i++) {
          if(ma >> i & 1) ca.push_back(Card(i));
          if(mb >> i & 1) cb.push_back(Card(i));
          if(not (used >> i & 1)) rest.push_back(Card(i));
        }
        for(size_t x = 0; x < rest.size(); x++) for(size_t y = x + 1; y < rest.size(); y++) {
          std::vector<Card> ha = ca, hb = cb;
          for(auto & c : board) { ha.push_back(c); hb.push_back(c); }
          ha.push_back(rest[x]); ha.push_back(rest[y]); hb.push_back(rest[x]); hb.push_back(rest[y]);
          auto ra = EVALUATORS::HighPoker::ComputeRankingHigh(ha.data(), 7), rb = EVALUATORS::HighPoker::ComputeRankingHigh(hb.data(), 7);
          share += ra > rb ? 1.0 : (ra == rb ? 0.5 : 0.0);
          n++;
        }
      }
      return share / n;
    }

    // Badugi with 3 draws, by the simplest possible simulation (fresh deck every hand), independent of Equity.h
    inline double SimpleBadugiDrawEquity(const std::string & h1, const std::string & h2, int ntries, unsigned seed) {
      std::mt19937_64 rng(seed);
      STRATEGY::DrawingStrategyBadugiFiducial s;
      auto a0 = CARDS::CreateCards(h1), b0 = CARDS::CreateCards(h2);
      double share = 0;
      for(int t = 0; t < ntries; t++) {
        std::vector<Card> deck;
        for(int i = 0; i < 52; i++) {
          Card c(i); bool used = false;
          for(auto & x : a0) used = used or x.get_card_bits() == c.get_card_bits();
          for(auto & x : b0) used = used or x.get_card_bits() == c.get_card_bits();
          if(not used) deck.push_back(c);
        }
        std::shuffle(deck.begin(), deck.end(), rng);
        size_t top = 0;
        std::array<Card,4> a, b;
        int k = 0; for(auto & c : a0) a[k++] = c; while(k < 4) a[k++] = deck[top++];
        k = 0; for(auto & c : b0) b[k++] = c; while(k < 4) b[k++] = deck[top++];
        for(int round = 0; round < 3; round++) {
          int keep;
          s.apply_drawing_strategy(round, a.data(), 4, keep); for(int i = keep; i < 4; i++) a[i] = deck[top++];
          s.apply_drawing_strategy(round, b.data(), 4, keep); for(int i = keep; i < 4; i++) b[i] = deck[top++];
        }
        auto ra = EVALUATORS::Badugi::ComputeRankingBadugi(a.data(), 4, false), rb = EVALUATORS::Badugi::ComputeRankingBadugi(b.data(), 4, false);
        share += ra < rb ? 1.0 : (ra == rb ? 0.5 : 0.0);
      }
      return share / ntries;
    }

    inline void CheckClose(const std::string & test, double value, double expected, double tolerance) {
      if(std::fabs(value - expected) > tolerance)
        Fail(test, "got " + std::to_string(value) + ", expected " + std::to_string(expected) + " (tolerance " + std::to_string(tolerance) + ")");
    }

    inline void TestEquityAgainstExact(int ntries = 400000) {
      std::cout << "BruteForce: equity engine vs exact enumeration and independent simulations\n";
      using EVALUATORS::HighPoker::EvaluatorHighPoker;
      EQUITY::EquityOptions mc;
      mc.allow_exact = false;
      mc.trials = ntries;
      mc.seed = 12345;

      // Fixed hands preflop: the engine's exact mode must equal the reference to rounding, Monte Carlo within 5 sigma
      for(auto hands : std::vector<std::pair<std::string,std::string>>{ {"AsAh","KsKh"}, {"AhKh","7c2d"}, {"Td9d","8c8s"} }) {
        const double exact = ExactHoldemEquity(hands.first, hands.second);
        const std::string name = "Equity " + hands.first + " vs " + hands.second;
        auto r = EQUITY::CalculateEquity<EvaluatorHighPoker, 2, 5>(std::vector<std::string>{hands.first, hands.second});
        if(not r.exact) Fail(name, "expected exact enumeration");
        CheckClose(name + " (exact)", r.players[0].equity, exact, 1e-12);
        CheckClose(name + " (exact, sums to 1)", r.players[0].equity + r.players[1].equity, 1.0, 1e-12);
        auto m = EQUITY::CalculateEquity<EvaluatorHighPoker, 2, 5>(std::vector<std::string>{hands.first, hands.second}, "", mc);
        CheckClose(name + " (Monte Carlo)", m.players[0].equity, exact, 5 * m.players[0].std_error + 1e-9);
        std::cout << "  " << hands.first << " vs " << hands.second << ": exact " << exact << ", Monte Carlo "
                  << m.players[0].equity << " +- " << m.players[0].std_error << "\n";
      }

      // Ranges on a flop: exact (engine) vs exact (plain enumeration), and Monte Carlo
      for(auto c : std::vector<std::array<std::string,3>>{ {"AA","KK","Kd7c2s"}, {"AxKx,QQ","JJ,AK","Ah9h2c"} }) {
        const double exact = ExactHoldemRangeEquityOnFlop(c[0], c[1], c[2]);
        const std::string name = "Range equity " + c[0] + " vs " + c[1] + " on " + c[2];
        auto r = EQUITY::CalculateRangeEquity<EvaluatorHighPoker, 2, 5>({c[0], c[1]}, c[2]);
        if(not r.exact) Fail(name, "expected exact enumeration");
        CheckClose(name + " (exact)", r.players[0].equity, exact, 1e-12);
        auto m = EQUITY::CalculateRangeEquity<EvaluatorHighPoker, 2, 5>({c[0], c[1]}, c[2], mc);
        CheckClose(name + " (Monte Carlo)", m.players[0].equity, exact, 5 * m.players[0].std_error + 1e-9);
        std::cout << "  " << c[0] << " vs " << c[1] << " on " << c[2] << ": exact " << exact << ", Monte Carlo " << m.players[0].equity << "\n";
      }

      // Omaha hi-lo, 3 players on a flop: exact vs Monte Carlo, and shares sum to 1
      {
        std::vector<std::string> hands{"As2s3h4h", "KdKcQdQc", "9h8h7c6c"};
        auto r = EQUITY::CalculateEquity<EVALUATORS::Omaha::EvaluatorOmahaHighLow, 4, 5>(hands, "5d6sJc");
        auto m = EQUITY::CalculateEquity<EVALUATORS::Omaha::EvaluatorOmahaHighLow, 4, 5>(hands, "5d6sJc", mc);
        double sum = 0;
        for(int p = 0; p < 3; p++) {
          sum += r.players[p].equity;
          CheckClose("Omaha hi-lo player " + std::to_string(p+1), m.players[p].equity, r.players[p].equity, 5 * m.players[p].std_error + 1e-9);
        }
        CheckClose("Omaha hi-lo shares", sum, 1.0, 1e-9);
      }

      // Draw game (Badugi, 3 draws) vs the simplest possible simulation
      {
        auto s = std::make_shared<STRATEGY::DrawingStrategyBadugiFiducial>();
        EQUITY::EquityOptions draw = mc;
        draw.n_drawing_rounds = 3;
        draw.strategies = {s, s};
        auto m = EQUITY::CalculateEquity<EVALUATORS::Badugi::EvaluatorBadugi, 4, 0>(std::vector<std::string>{"As2h3d", "Kc"}, "", draw);
        const int nref = 400000;
        const double ref = SimpleBadugiDrawEquity("As 2h 3d", "Kc", nref, 777);
        const double sigma = std::sqrt(m.players[0].std_error * m.players[0].std_error + ref * (1 - ref) / nref);
        CheckClose("Badugi draw equity", m.players[0].equity, ref, 5 * sigma);
        std::cout << "  Badugi As2h3d vs Kc (3 draws): engine " << m.players[0].equity << ", simple simulation " << ref << "\n";
      }

      // Qualifiers: a hand that does not qualify for high can never win the high half
      {
        EVALUATORS::HighLow::EvaluatorHighA5Low<8,6> archie;  // high needs a pair of 6s or better
        auto no_pair = CARDS::CreateCards("Ks Qh 9d 7c 4s 3h 2d");  // high card only: no high; 9-7-4-3-2: no 8-low
        auto nines = CARDS::CreateCards("9s 9h Kd Qc Js Th 8d");    // pair of 9s qualifies for high, no low
        std::array<EVALUATORS::HandRanking,2> r{archie.compute_hand_ranking(no_pair.data(), 7), archie.compute_hand_ranking(nines.data(), 7)};
        std::array<bool,2> active{true, true};
        std::array<double,2> total, low, high;
        SHOWDOWN::SplitPot(archie, r.data(), active.data(), 2, total.data(), low.data(), high.data());
        if(high[0] != 0.0 or high[1] != 1.0) Fail("Qualifier", "a non-qualifying hand won (part of) the high half");
        CheckClose("Qualifier total", total[0] + total[1], 1.0, 1e-12);
      }
      std::cout << "BruteForce: equity tests passed\n";
    }

    //=================================================================
    // 4) Range generation: the fast search must give exactly the same combos as the
    //    brute-force reference (every ordering of every hand), plus a few known counts
    //=================================================================
    inline void TestRangeCombos(bool include_four_card_ranges = true) {
      std::cout << "BruteForce: range generation vs brute-force reference\n";
      const std::vector<std::pair<std::string,size_t>> counts {
        {"AA", 6}, {"AA|", 6}, {"AA|As", 3}, {"AA,AK", 22}, {"AxAy,AxKy", 18}, {"AxKx", 4}, {"AK", 16},
        {"[65~T9]", 80}, {"[T9~65]", 80}, {"[2A~54]", 64}, {"[22+]", 78},
        // standard shorthand
        {"KK+", 12}, {"22+", 78}, {"TT-77", 24}, {"77-TT", 24}, {"99-", 48}, {"AKs", 4}, {"AKo", 12}, {"KAs", 4},
        {"A2s+", 48}, {"ATo+", 48}, {"QJ+", 16}, {"KTs+", 12}, {"A5s-A2s", 16}, {"KQo-K9o", 48}, {"K9-", 128},
        {"AKs,AKo", 16}, {"AA,KK|As", 9}, {"QQ+,AKs", 22},
        // old meanings, written in the general syntax
        {"K+K", 22}, {"KsA", 4}, {"M", 696}, {"B", 696}, {"L", 1136}
      };
      for(auto & [range, expected] : counts) {
        RANGE::GenericRange r;
        r.generate_range(range, 2);
        if(r.get_range_vec().size() != expected)
          Fail("Range " + range, "got " + std::to_string(r.get_range_vec().size()) + " combos, expected " + std::to_string(expected));
      }

      std::vector<std::pair<int,std::string>> cases {
        {2,"AA"}, {2,"AK"}, {2,"AxKx"}, {2,"AxKy"}, {2,"AA,KK,QQ|Ac"}, {2,"KK+"}, {2,"AK+"}, {2,"T+T+"}, {2,"[22+]"},
        {2,"[65~T9]"}, {2,"[T9~65]"}, {2,"[AK-]"}, {2,"[65-]"}, {2,"{AK}"}, {2,"BB"}, {2,"LL"}, {2,"MM"}, {2,"B*"},
        {2,"*h*h"}, {2,"A*"}, {2,"Ah*"}, {2,"xx"}, {2,"xy"}, {2,"AxKx,QQ"}, {2,"*"}, {2,"9-9-"}, {2,"AA|AhAs"},
        {3,"AA*"}, {3,"AxAyKx"}, {3,"[543~987]"}, {3,"[987~543]"}, {3,"{A23}"}, {3,"B*L"}, {3,"AKQ"}, {3,"xxx"},
        {3,"AxKxQy"}, {3,"[AK2+]"}, {3,"*"}, {3,"xy*"}, {3,"L*x"}, {3,"{AK}x"}
      };
      if(include_four_card_ranges) {
        for(std::string r : {"AA**", "AxAy**", "{A234}", "A2**|Ac", "BBBB", "LLLL", "AxKxQyJy", "xxyy", "[JT98~5432]", "{A23}*", "AA,KK"})
          cases.push_back({4, r});
      }
      for(auto & [N, range] : cases) {
        RANGE::GenericRange fast, reference;
        fast.generate_range(range, N);
        auto expected = reference.generate_range_reference(range, N);
        if(fast.get_range_vec() != expected)
          Fail("Range " + range + " N=" + std::to_string(N), "fast generator gives " + std::to_string(fast.get_range_vec().size())
              + " combos, reference " + std::to_string(expected.size()));
      }

      // Shorthand ranges must equal their spelled-out versions
      for(auto [shorthand, explicit_range] : std::vector<std::pair<std::string,std::string>>{
          {"A2s+", "A2s,A3s,A4s,A5s,A6s,A7s,A8s,A9s,ATs,AJs,AQs,AKs"}, {"AKs", "AxKx"}, {"AKo", "AxKy"},
          {"88+", "88,99,TT,JJ,QQ,KK,AA"}, {"K9o-KJo", "K9o,KTo,KJo"} }) {
        RANGE::GenericRange a, b;
        a.generate_range(shorthand, 2);
        b.generate_range(explicit_range, 2);
        if(a.get_range_vec() != b.get_range_vec()) Fail("Range shorthand " + shorthand, "differs from " + explicit_range);
      }
      for(auto [range, n] : std::vector<std::pair<std::string,size_t>>{ {"AKs", 4894}, {"KK+", 13886} }) {
        RANGE::GenericRange r;
        r.generate_range(range, 4);
        if(r.size() != n) Fail("Range " + range + " (4 cards)", "got " + std::to_string(r.size()) + " combos, expected " + std::to_string(n));
      }
      for(std::string bad : {"AKs-QJs", "AAs", "TT-7"}) {
        bool threw = false;
        try { RANGE::GenericRange r; r.generate_range(bad, 2); } catch(std::runtime_error &) { threw = true; }
        if(not threw) Fail("Range " + bad, "invalid shorthand was accepted");
      }

      // Calling generate_range again on the same object replaces the range
      RANGE::GenericRange r;
      r.generate_range("AA", 2);
      r.generate_range("KK", 2);
      if(r.get_range_vec().size() != 6 or r.get_range_vec()[0][0] != 'K') Fail("Range regenerate", "old range was not replaced");

      // Invalid spans are rejected instead of silently dropping hands
      bool threw = false;
      try { RANGE::GenericRange bad; bad.generate_range("[A2~54]", 2); } catch(std::runtime_error &) { threw = true; }
      if(not threw) Fail("Range [A2~54]", "inconsistent span was accepted");
      std::cout << "BruteForce: range tests passed\n";
    }

    //=================================================================
    // 5) Starting hands up to suit isomorphism (Utils.h)
    //=================================================================
    inline void TestStartingHands() {
      std::cout << "BruteForce: starting hands up to suit isomorphism\n";
      const std::array<size_t,5> expected{0, 13, 169, 1755, 16432}, expected_ranks{0, 13, 91, 455, 1820};
      for(int n = 1; n <= 4; n++) {
        std::vector<std::string> hands, ranks;
        UTILS::generate_all_hands(hands, n, true, false);
        UTILS::generate_all_hands(ranks, n, true, true);
        if(hands.size() != expected[n] or ranks.size() != expected_ranks[n])
          Fail("Starting hands " + std::to_string(n) + " cards", "got " + std::to_string(hands.size()) + " / " + std::to_string(ranks.size()));
      }
      // Every 2-card hand maps to one of the 169 classes, with 6 pairs, 4 suited or 12 offsuit hands per class
      std::map<std::string,int> count;
      for(int a = 0; a < 52; a++) for(int b = a + 1; b < 52; b++) {
        std::array<Card,2> h{Card(a), Card(b)};
        count[UTILS::CanonicalHandString(h.data(), 2)]++;
      }
      if(count.size() != 169) Fail("Starting hands", "2-card classes");
      for(auto & [hand, c] : count) {
        const bool pair = hand[0] == hand[2], suited = hand[1] == hand[3];
        if(c != (pair ? 6 : suited ? 4 : 12)) Fail("Starting hands", hand + " has " + std::to_string(c) + " combos");
      }
      std::cout << "BruteForce: starting hand tests passed\n";
    }

    //=================================================================
    // 6) Starting-hand ranking (StartingHands.h) and "topX%" ranges
    //=================================================================
    inline void TestStartingHandRanking() {
      std::cout << "BruteForce: starting-hand ranking and topX% ranges\n";
      STARTINGHANDS::RankingOptions o;
      o.trials_per_hand = 50000;
      o.progress = false;
      auto r = STARTINGHANDS::ComputeRanking<EVALUATORS::HighPoker::EvaluatorHighPoker, 2, 2, 5>(o);

      if(r.hands.size() != 169 or r.total_combos != 1326) Fail("Ranking", "expected 169 classes and 1326 combos");
      const std::vector<std::string> best{"AA", "KK", "QQ", "JJ", "TT"};
      for(size_t i = 0; i < best.size(); i++)
        if(r.hands[i].name != best[i]) Fail("Ranking", "rank " + std::to_string(i+1) + " is " + r.hands[i].name + ", expected " + best[i]);
      bool worst_ok = false;
      for(size_t i = 166; i < 169; i++) worst_ok = worst_ok or r.hands[i].name == "32o";
      if(not worst_ok) Fail("Ranking", "32o is not among the 3 worst hands");
      CheckClose("Ranking AA vs random", r.hands[0].equity, 0.8520, 5 * r.hands[0].std_error + 5e-4);
      CheckClose("Ranking cumulative", r.hands.back().cumulative, 100.0, 1e-9);
      for(size_t i = 0; i < r.hands.size(); i++)
        if(r.class_combos[i].size() != size_t(r.hands[i].combos) or r.hands[i].combos != (r.hands[i].name.size() == 2 ? 6 : r.hands[i].name[2] == 's' ? 4 : 12))
          Fail("Ranking", "wrong number of combos for " + r.hands[i].name);

      // Boundaries: AA = 0.45%, AA+KK = 0.90%
      using STARTINGHANDS::Boundary;
      if(r.count_for_percent(0.5, Boundary::AtLeast) != 2 or r.count_for_percent(0.5, Boundary::AtMost) != 1
          or r.count_for_percent(0.5, Boundary::Nearest) != 1 or r.count_for_percent(0.8, Boundary::Nearest) != 2
          or r.count_for_percent(0.9049773756, Boundary::AtMost) != 2 or r.top_combos(100).size() != 1326 or not r.top_combos(0).empty())
        Fail("Ranking", "boundary rules");

      // Save / load
      const std::string path = "starting_hand_ranking_test.csv";
      r.save(path);
      auto l = STARTINGHANDS::Ranking::load(path);
      std::remove(path.c_str());
      if(l.hands.size() != r.hands.size() or l.top_combos(37) != r.top_combos(37) or l.hands[50].name != r.hands[50].name)
        Fail("Ranking", "save/load round trip");

      // LoadOrComputeRanking: computes and saves the first time, reads the file the second time
      {
        const std::string cache = "starting_hand_ranking_cache_test.csv";
        std::remove(cache.c_str());
        STARTINGHANDS::RankingOptions quick = o;
        quick.trials_per_hand = 2000;
        auto first = STARTINGHANDS::LoadOrComputeRanking<EVALUATORS::HighPoker::EvaluatorHighPoker, 2, 2, 5>(cache, quick);
        quick.seed = 999;   // a different seed would give a different ranking if it were recomputed
        auto second = STARTINGHANDS::LoadOrComputeRanking<EVALUATORS::HighPoker::EvaluatorHighPoker, 2, 2, 5>(cache, quick);
        std::remove(cache.c_str());
        for(size_t i = 0; i < first.hands.size(); i++)
          if(first.hands[i].hand != second.hands[i].hand or std::fabs(first.hands[i].equity - second.hands[i].equity) > 1e-9)
            Fail("LoadOrComputeRanking", "the second call did not read the saved ranking");
      }

      // Range syntax
      STARTINGHANDS::Register(l);
      RANGE::GenericRange g;
      g.generate_range("top25%", 2);
      if(g.get_range_masks() != r.top_combos(25)) Fail("Range top25%", "differs from Ranking::top_combos");
      g.generate_range("top10-25%", 2);
      if(g.get_range_masks() != r.band_combos(10, 25)) Fail("Range top10-25%", "differs from Ranking::band_combos");
      g.generate_range("top1%|As", 2);   // AA, KK, QQ (1% = 13.3 combos, the boundary class is included): 3 + 6 + 6 without As
      if(g.size() != 15) Fail("Range top1%|As", "got " + std::to_string(g.size()) + " combos");
      g.generate_range("top1%,AKs", 2);
      if(g.size() != 22) Fail("Range top1%,AKs", "got " + std::to_string(g.size()) + " combos");
      for(std::string bad : {"top101%", "top30-20%"}) {
        bool threw = false;
        try { g.generate_range(bad, 2); } catch(std::runtime_error &) { threw = true; }
        if(not threw) Fail("Range " + bad, "was accepted");
      }
      bool threw = false;
      try { RANGE::GenericRange h; h.generate_range("top10%", 3); } catch(std::runtime_error &) { threw = true; }
      if(not threw) Fail("Range top10% (3 cards)", "accepted without a registered ranking");
      std::cout << "BruteForce: starting-hand ranking tests passed\n";
    }

    inline void RunBruteForceTests(int ntries = 50000) {
      std::cout << "\n===============================================================\n";
      std::cout << "Running brute-force regression tests\n";
      std::cout << "===============================================================\n";
      TestExhaustiveFiveCardHands();
      TestExhaustiveSevenCardHigh();
      TestRandomBestOfSubsets(ntries);
      TestEquityAgainstExact();
      TestRangeCombos();
      TestStartingHands();
      TestStartingHandRanking();
    }
  }
}

#endif
