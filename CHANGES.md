# Bug-fix release

All evaluators are now checked against brute force: `TestsBruteForce.h`, run from `TESTS::RunAllTests()`.
Run the tests with CMake (`ctest`) or see the README (about 15 s).

## Evaluator bugs fixed (with how often they were wrong, from 200,000 random hands)
- **Hold'em / 7-card high (0.17%)**: `LocateStraightFlush` looked for a straight across all cards
  instead of only the flush suit. A flush plus an offsuit straight was scored as a straight flush.
- **Omaha high (0.84% of heads-up showdowns had the wrong winner)**: rewritten as "best of
  (2 from hand x 3 from board)". This fixes missing straight flushes, quads with no rank and the wrong kicker,
  full houses with the wrong trips, and kicker encoding. Now supports 4-6 hole cards and 3-5 board cards.
- **Omaha low (1.3%)**: didn't always find the best low. Now a fast exact search.
- **2-7 lowball with 6-7 cards (0.12%)**: could build a flush. Now the best of all 5-card subsets.
- `LocateStraightDraw`: ace condition was reversed.

## Speed
Added `HighPoker::FastRankingHigh5`, a table-driven 5-card evaluator built from `ComputeRankingHigh`
(identical values, verified on all 2,598,960 hands). Omaha and 2-7 use it.
Omaha high runs at about 1.5 M hands/s (the old, incorrect version ran at about 4.7 M/s).

## Other bugs fixed
- `Range.h`: out-of-bounds read when the range string has no `|`.
- `Range.h`/`Utils.h`: pairs appeared twice in ranges (`AcAd` and `AdAc`), so in mixed ranges like
  `AA,AK` pairs were sampled twice as often as they should be.
- `ComputeEquityRanges`: on a card collision, the whole deal is now re-sampled. Before, only the colliding
  player was re-sampled, which biased the hand distributions.
- `GenericRange::get_random_element`: no longer creates and seeds a new RNG on every call.
- `Game`: folded players no longer count for "does anyone qualify for low/high", and a no-qualifier refund
  is split only between players still in the hand. Removed `exit(1)` and the unconditional printing.
  Removed `get_hand_rankings()`, which used a field that doesn't exist.
- `Player`: printing or getting the string of a partly dealt or folded hand no longer reads empty cards.
- `Range.h`: `atleast_n_suited` looped over the wrong count; `double_paired` used rank indices instead of bits.
- `BitOPS.h`: `1 << index` was an `int` shift (undefined for 64-bit types). `get_highest_set_bit_index` now uses `std::bit_width`.
- `Card.h`: assertions that were always true (`or` -> `and`); error messages now show the character.
- `Deck.h`: `USG_PCG` typo and invalid `pcg32` initialiser syntax.
- `Utils.h`: `GenerateAllCombinations` reserved 0 elements.

## Header hygiene
- Every header now compiles on its own (missing standard includes added; `Useful.h` includes `Range.h`).
- Free functions and globals are `inline`, so the library can be included from more than one `.cpp` file.
- Fixed invalid test cases that used the same card twice; re-enabled the straight-flush and 6-card Omaha tests.
  Corrected 5 Omaha expected values that encoded the old bugs.

# Range generation rewrite

`GenericRange::generate_range` no longer builds every ordering of every N-card hand
(6.5 million vectors and about 370 MB for N=4; impossible for N=5 or 6). It now does a depth-first
search over the positions, trying only the cards each position allows. It checks the `w/x/y/z` suit
groups while placing cards, and visits interchangeable positions in increasing order only, so each hand
is found once. The output is identical to the old generator: `TestsBruteForce.h` compares the two on 52
range strings, using the old algorithm kept as `generate_range_reference()`.

| Range | Old | New |
|---|---|---|
| 4 cards, `AA**`, `{A234}`, `AxKx**`, ... | 0.6-0.9 s, ~370 MB | < 0.01 s, ~1 MB |
| 4 cards, `*` (all 270,725 hands) | 1.9 s | 0.03 s |
| 5 cards, `*` (all 2,598,960 hands) | not feasible | 0.5 s, 55 MB |
| 6 cards, `AA****` (1.2 M combos) | not feasible | 0.2 s, 29 MB |
| 6 cards, `xxyyzz` (1.9 M combos) | not feasible | 2.0 s, 64 MB |

## Storage / API
- Combos are stored as 52-bit card masks: `get_range_masks()`, `size()`, `mask_to_string()`.
- `get_random_element()` still returns the hand string (same format as before).
- `get_range_vec()` now returns a `const&` and builds the strings on first use. `get_range_map()` is built
  on demand, and every count is 1. Before, the count was the number of card orderings that matched,
  which nothing used.

## Range bugs fixed
- Spans written high-to-low, like `[T9~65]`, `[AK~QJ]` or `[987~543]`, silently gave an **empty** range.
  Both directions now work and give the same result.
- Spans where the cards move by different numbers of steps, like `[A2~54]` (A->5 is 4 steps, 2->4 is 2),
  silently dropped hands (48 of 64). They now throw an error explaining the problem; `[2A~54]` gives A2, 32, 43, 54.
- Calling `generate_range` twice on the same object merged the new range into the old one. It now replaces it.
- Removed the debug printing that ran on every span (`For {..} pos = ...` and the rank dumps).

# Equity engine (Equity.h)

`EQUITY::CalculateEquity` / `EQUITY::CalculateRangeEquity` replace the simulation loops in `Useful.h`:

- Players can be fixed hands, partly known hands, random hands or ranges, with an optional fixed board.
  Hands that would share a card are never dealt together (the whole deal is rejected), so every valid
  combination is equally likely.
- **Exact** when every hand is complete and there are at most `max_exact_showdowns` (5 M) showdowns,
  e.g. two fixed hold'em hands preflop (1.7 M boards), any ranges on the flop, 3-way Omaha preflop.
- Otherwise **Monte Carlo** on all cores, deterministic for a given `seed`, with the standard error of each equity.
- Returns an `EquityResult` (equity, standard error, high/low win and tie rates) instead of printing; `PrintEquity` prints it.
- Draw games: `n_drawing_rounds` plus one `DrawingStrategy` per player.

`GAMEPLAY::ComputeEquity` and `ComputeEquityRanges` keep their signatures and printed report but now run on
the engine (`verbose` is ignored).

Speed (2-core machine): hold'em heads-up 3.8 M showdowns/s per thread (was 2.3 M/s); range vs range
6-9x faster; heads-up preflop with fixed hands is exact in 0.3 s.

## Bugs fixed
- **Draw games with fixed or partly known hands were wrong** (e.g. Badugi As2h3d vs Kc with 3 draws: 73.7%
  instead of 78.2%). After a draw, the old loop started the next hand from whatever cards the strategy had
  left in the "fixed" positions. This also affected `ProbabillityOfGettingRank` for draw games, which is fixed too.
- **Hi/lo games with a high qualifier (Archie)**: a hand that did not qualify for high was stored as the
  largest value and so *won* the high half against a qualifying hand. Pot splitting is now in `Showdown.h`,
  used by both `Game` and the engine, and only qualifying hands can win a half.

# Faster evaluators

Table-driven evaluators that return exactly the same values as the reference evaluators (the tables are
built from them at first use, in a few milliseconds):

| Evaluator | Before | Now |
|---|---|---|
| 7-card high (hold'em, stud) `FastRankingHigh` | 77 ns | 36 ns |
| 2-7 lowball, 7 cards | 419 ns | 48 ns |
| Omaha high | 690 ns | 188 ns |
| Omaha low (8) | 158 ns | 106 ns |

- A hand without a flush is looked up by a perfect hash of its rank counts (`RankCountHash`), flushes by the
  rank bits of the suit. Values are stored as 16-bit indices into the sorted list of all hand values.
- Omaha: a [rank pair] x [rank triple] table for the 60 hand/board combinations, plus a separate pass for flushes.
- `EvaluatorHighPoker` and the hi/lo evaluators use `FastRankingHigh`; `ComputeRankingHigh` stays as the reference.
- The equity engine reuses the deck between deals with the same known cards.
  Hold'em equity: 4.9 M showdowns/s per thread (the original code did 2.3 M/s).
- New test: all 133,784,560 seven-card hands, `FastRankingHigh` vs `ComputeRankingHigh` (about 8 s on 2 cores).

# Range syntax: standard shorthand and documentation

- Standard hold'em shorthand now has its usual meaning: `KK+` (KK, AA), `99-`, `TT-77`, `AKs`, `AKo`, `A2s+`,
  `KTo+`, `A5s-A2s`, `KQo-K9o`, `K9-`. It is translated into the general syntax (e.g. `AKs` -> `AxKx`), so it
  also works for Omaha ("contains a suited AK").
- **Changed meanings:** `KK+`, `AKs`, `22+`, `99-` and `AK+` used to mean something else; RANGES.md lists how to
  write the old meanings (e.g. the old `KK+` is `K+K`).
- `M` (medium card) no longer includes the ace.
- RANGES.md documents the whole syntax, with combo counts that are checked by the tests.

# Cleanup

- **Starting hands (`Utils.h`)**: one generic generator (`generate_all_hands`, `CanonicalHandString`) replaces the
  hand-written 1-4 card versions. The old 4-card version produced only 14716 of the 16432 distinct Omaha
  starting hands.
- **`find_best_hands_evolution`** looked dealt hands up by their literal string ("7d2c") in a table of canonical
  strings ("7s2h"), so 94% of hold'em hands were never recognized and those players folded. It now uses the
  canonical form.
- **`find_best_hands_random`** runs on the equity engine (all cores) and returns the results.
- **`DrawingStrategy`**: the default strategy now stands pat (before, `Game` threw away the whole hand);
  `MAX_RANK_TO_KEEP_ARRAY` no longer overflows after 3 drawing rounds; `ProbabillityOfGettingRank` checks for a
  real strategy before simulating instead of after.
- No compiler warnings with GCC and Clang (`-Wall -Wextra`, optimized and debug). CI treats warnings as errors
  on Linux (`-DPOKER_WERROR=ON`). The tests also compile every template function.
- `Card::rank_labels` / `suit_labels` are `std::string_view` (`constexpr std::string` does not compile on older toolchains).
- The range parser no longer prints "Warning: range string was corrected" (only with `-DDEBUG`).
- `CardCombos.h`: card-combination helpers moved out of `Utils.h` (breaks an include cycle).

# Starting-hand rankings and top X% ranges

- `StartingHands.h`: ranks every starting-hand class of any game by equity against random hands
  (`ComputeRanking<Evaluator, start cards, hand cards, board cards>`), with save/load to CSV,
  `top(percent)`, `top_combos`, `band_combos`, `top_names` and three boundary rules.
- `LoadOrComputeRanking<...>(path)`: reads the saved ranking if it matches the game, otherwise computes, saves and
  registers it, so the computation only runs once.
- Range syntax: `top25%` and `top10-25%` use the registered ranking for the hand size
  (`STARTINGHANDS::LoadAndRegister("rankings/holdem.csv")`).
- `tools/rank_hands`: computes rankings for holdem, omaha, omaha8, omaha5, stud, razz, stud8 and badugi.
- Tests: hold'em ranking against known values (AA 85.2%, top 5 = AA-TT, 32o last), boundaries, save/load, ranges.

# CFR solver

- `CFR.h`: generic range-vector CFR+ solver for two-player zero-sum games with private hands; exact best
  response / exploitability; save/load (with a check that the file belongs to the same game); optional buckets.
- `CFRToyGames.h`: Kuhn and Leduc poker; the solver reproduces their known values (-1/18 and -0.0856).
- `RazzCFR.h`: heads-up limit razz, third street, rest of the hand settled by equity; exact rank-based deal
  probabilities; configurable stakes; 3-card equity table in `data/razz3_equity.bin`.
- `tools/cfr_razz`: solve, evaluate, query and play. 1000 iterations take about a minute and reach an
  exploitability of about 0.00001 small bets per hand.
- Tests in `TestsCFR.h`.

# Monte Carlo CFR and razz with 4th-street betting

- `MCCFR.h`: external-sampling Monte Carlo CFR for large games (state interface, card abstraction through the
  information-set function, lock-free multithreaded tables, save/load), best-response training with greedy
  policies for an approximate exploitability, policy evaluation over sampled deals.
- `MCCFRToyGames.h`: Kuhn and Leduc in state form; MCCFR converges to their known values.
- `RazzMCCFR.h`: heads-up limit razz with betting on 3rd and 4th street (5th-7th dealt out): exact third-street
  information sets, fourth street abstracted by equity buckets against the opponent's board
  (`data/razz4_equity.bin`); suit-based bring-in, best board acts first on 4th.
- `tools/cfr_razz34`: solve, evaluate, query and play.

# Full heads-up limit razz (3rd to 7th street)
- `RazzFullMCCFR.h`: the whole game with betting on every street (big bets from fifth street), the
  board-order rule for who acts first, and a card/betting abstraction for fifth to seventh street
  (`LateEquityTable`, built from 100M simulated deals into `data/razz_late_equity.bin`). 9.1M information sets.
- `MCCFR.h`: regret-based pruning (Pluribus-style; a 7-10x speedup on full razz), action-sampled
  evaluation (`sample_actions`; seconds instead of minutes for big games), standard errors of the
  best-response gains.
- `tools/cfr_razz_full.cpp`: solve (with `--minutes` and `--resume`), evaluate, compare, query (any street),
  play and selfplay.
- A 1-billion-iteration solve (54 min on 2 cores) beats a 50M-iteration one by 0.023 small bets/hand; a
  trained best response finds no gain against it. Details in CFR.md.

# Measuring exploitability, and a finer razz abstraction
- `BestResponse.h`: Monte Carlo best response by policy iteration (validated against an exact best response on
  Leduc), any responder abstraction; `cfr_razz_full br`, and `compare` across abstractions.
- Razz abstraction v2 (now the default): more buckets, made-low and dead-card features on 5th/6th street. Half
  as exploitable as v1 at the same solve time, and +0.007 small bets/hand head-to-head. Details in CFR.md.
- The explorer and trainer pages understand v2 exports (the JS engine was re-checked against C++).

# Seventh street solved on the fly
- `RazzSubgame.h`: seventh street as an exact subgame for both players' blueprint ranges (vector CFR+, exact card
  removal); `razz_engine.js` has the same solver (checked against C++). The blueprint's seventh-street play is
  exploitable by about 0.49 small bets per seventh-street hand; the solve brings that to about 0.003.
- The trainer and the explorer use it on seventh street.
- Convergence experiments: discounting for the whole run is best (0.0124); no pruning on 7th street does not pay.

# Sixth street solved on the fly
- `RazzSubgame6.h` (and `SixthStreet` in `razz_engine.js`, checked against it): sixth and seventh street as one
  exact subgame. The blueprint gives away about 0.43 small bets per sixth-street hand; 40-50 iterations bring that
  to about 0.015. Both subgame solvers now use Discounted CFR.
- The trainer and the explorer solve from sixth street on, in a Web Worker.

# Repository cleanup
- The browser pages (trainer, hand explorer, third-street charts) and their JavaScript engine moved to their own
  repository, razz_explorer; `tools/solve_razz.sh` exports to it and rebuilds its pages when it is next to this one.
- `results/razz_v2_long_run/`: the log and the exploitability measurements of a 4-hour solve (11.2B iterations).
- Strategy files go in `strategies/` (not tracked).
