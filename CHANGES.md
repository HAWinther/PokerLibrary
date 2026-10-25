# Bug-fix release

All evaluators are now checked against brute force: `TestsBruteForce.h`, run from `TESTS::RunAllTests()`.
Build the tests with `g++ -std=c++20 -O2 run_tests.cpp -o run_tests && ./run_tests` (about 10 s).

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
