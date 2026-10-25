#ifndef SHOWDOWN_HEADER
#define SHOWDOWN_HEADER

#include <cassert>
#include <cstdint>

#include "Evaluator.h"

namespace SHOWDOWN {

  using EVALUATORS::HandRanking;
  using EVALUATORS::RANKING_TYPE;

  //=====================================================================================
  // Splits the pot between the players at a showdown.
  //
  // rankings[i] / active[i] for i < nplayers. Inactive (folded) players get nothing.
  // Writes each player's share of the whole pot to total[i], and the share of the low and the
  // high half (each in [0,1]) to low[i] and high[i].
  //
  // Rules (as in Game before, with the qualifier bug fixed):
  //  - Only hands that qualify (eval.has_low / eval.has_high) can win that half. The best low is the
  //    smallest hand_rank_low, the best high the largest hand_rank_high; ties split the half equally.
  //  - If both a low and a high qualify the pot is split 50/50, otherwise the qualifying side takes it all.
  //  - If nobody qualifies for either, the pot is split equally between the active players.
  //=====================================================================================
  template<class EVALUATOR>
  inline void SplitPot(const EVALUATOR & eval, const HandRanking * rankings, const bool * active, int nplayers,
      double * total, double * low, double * high) {

    bool any_low = false, any_high = false;
    RANKING_TYPE best_low = RANKING_TYPE(-1), best_high = 0;
    for(int i = 0; i < nplayers; i++) {
      total[i] = low[i] = high[i] = 0.0;
      if(not active[i]) continue;
      if(eval.has_low(rankings[i])) {
        if(not any_low or rankings[i].hand_rank_low < best_low) best_low = rankings[i].hand_rank_low;
        any_low = true;
      }
      if(eval.has_high(rankings[i])) {
        if(not any_high or rankings[i].hand_rank_high > best_high) best_high = rankings[i].hand_rank_high;
        any_high = true;
      }
    }

    if(not any_low and not any_high) {
      int nactive = 0;
      for(int i = 0; i < nplayers; i++) nactive += active[i];
      for(int i = 0; i < nplayers; i++) if(active[i]) total[i] = 1.0 / nactive;
      return;
    }

    const double factor_low = any_low ? (any_high ? 0.5 : 1.0) : 0.0;
    const double factor_high = any_high ? (any_low ? 0.5 : 1.0) : 0.0;

    if(any_low) {
      int nwinners = 0;
      for(int i = 0; i < nplayers; i++)
        nwinners += active[i] and eval.has_low(rankings[i]) and rankings[i].hand_rank_low == best_low;
      for(int i = 0; i < nplayers; i++) {
        if(active[i] and eval.has_low(rankings[i]) and rankings[i].hand_rank_low == best_low) {
          low[i] = 1.0 / nwinners;
          total[i] += factor_low * low[i];
        }
      }
    }
    if(any_high) {
      int nwinners = 0;
      for(int i = 0; i < nplayers; i++)
        nwinners += active[i] and eval.has_high(rankings[i]) and rankings[i].hand_rank_high == best_high;
      for(int i = 0; i < nplayers; i++) {
        if(active[i] and eval.has_high(rankings[i]) and rankings[i].hand_rank_high == best_high) {
          high[i] = 1.0 / nwinners;
          total[i] += factor_high * high[i];
        }
      }
    }
  }
}

#endif
