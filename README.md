# PokerLibrary

A header-only C++20 library for poker: hand evaluation for many games, ranges, equity, starting-hand rankings,
and game-theory solvers (CFR) that compute and analyse strategies, with heads-up and three-handed limit razz
as the worked example.

## What it can do

- **Evaluate hands** in high poker (hold'em, stud, draw), Omaha (4-6 cards, high and 8-or-better low),
  A-5 lowball (razz), 2-7 lowball, Badugi and hi/lo games (stud8, Archie, Dramaha), checked against brute force.
- **Work with ranges**: standard shorthand (`QQ+,A2s+,KQo`), a general syntax for any game (suit patterns
  `AxAyKxKy`, spans `[65~T9]`, card classes, dead cards) and top-X% ranges (`top25%`). See [RANGES.md](RANGES.md).
- **Compute equity** of hands or ranges, exactly or by Monte Carlo, with or without a board, for any game.
- **Rank starting hands** of any game by equity (precomputed rankings for hold'em, Omaha, stud, razz, stud8).
- **Solve games with CFR** ([CFR.md](CFR.md)):
  - an exact CFR+ solver (validated on Kuhn and Leduc poker), used for third-street razz;
  - Monte Carlo CFR for large games (pruning, discounting, any number of players, lock-free multi-threading);
  - **full heads-up limit razz**, all streets, with card abstractions (v1, v2, v3);
  - **sixth and seventh street solved exactly on the fly** for the players' actual ranges (subgame solving);
  - **three-handed limit razz** (rules for 2-7 players, a three-handed abstraction and solver);
  - **measuring how good a strategy is**: a Monte Carlo best response (a lower bound on exploitability, also
    across abstractions), head-to-head matches, and a breakdown of where a strategy loses.
- **Tools** (`tools/`): solve, query, play against and evaluate razz strategies from the command line; long
  solves with snapshots on a bigger machine (`tools/solve_razz.sh`).

The browser trainer, hand explorer and third-street charts built on these strategies are in the companion
repository **razz_explorer**.

## Using it

Add this folder to your include path (`-I path/to/PokerLibrary`) and compile with `-std=c++20`,
or from CMake:

```cmake
add_subdirectory(PokerLibrary)
target_link_libraries(my_program PRIVATE poker::pokerlib)
```

## Equity

```cpp
#include "Equity.h"
#include "EvaluatorHigh.h"
using EVALUATORS::HighPoker::EvaluatorHighPoker;

// Two fixed hands preflop: exact (1.7 M boards, ~0.3 s)
auto r = EQUITY::CalculateEquity<EvaluatorHighPoker, 2, 5>(std::vector<std::string>{"AsAh", "KsKh"});

// Range vs range on a flop, and a fixed hand vs a range with options
auto r2 = EQUITY::CalculateRangeEquity<EvaluatorHighPoker, 2, 5>({"AA,KK", "AKs,QQ"}, "Kd7c2s");
EQUITY::EquityOptions opt;
opt.trials = 5000000;   // Monte Carlo showdowns when exact enumeration is too expensive
opt.seed = 42;          // reproducible
auto r3 = EQUITY::CalculateEquity<EvaluatorHighPoker, 2, 5>(
    {EQUITY::HandSpec::Cards("AhKh"), EQUITY::HandSpec::Range("22+", 2)}, "", opt);

EQUITY::PrintEquity(r3);
double eq = r3.players[0].equity, err = r3.players[0].std_error;
```

The template parameters are the evaluator, the number of hole cards and the number of board cards
(e.g. `EvaluatorOmahaHighLow, 4, 5` or `EvaluatorBadugi, 4, 0` with `opt.n_drawing_rounds = 3` and one
drawing strategy per player in `opt.strategies`).

## Starting-hand rankings and top X% ranges

`StartingHands.h` ranks every starting-hand class of a game by its equity against a random hand (or several),
for any game: hold'em (169 classes), Omaha (16432), stud games by their first 3 cards, draw games with a strategy.

```cpp
#include "StartingHands.h"

// Read the ranking from the file, or compute and save it the first time (the computation then never reruns)
auto holdem = STARTINGHANDS::LoadOrComputeRanking<EvaluatorHighPoker, 2, 2, 5>("rankings/holdem.csv");
// (or just read a saved one: STARTINGHANDS::LoadAndRegister("rankings/holdem.csv"))
holdem.print(std::cout, 20);                            // rank, hand, combos, equity, cumulative %
std::cout << holdem.top_names(15) << "\n";              // "AA, KK, QQ, JJ, ..."
auto combos = holdem.top_combos(25);                    // card masks of the top 25%

// ... and use "top25%" in ranges and equity calculations
auto r = EQUITY::CalculateRangeEquity<EvaluatorHighPoker, 2, 5>({"top10%", "top40%"}, "Kd7c2s");

// Or compute a ranking (here: against 2 random opponents)
STARTINGHANDS::RankingOptions opt;
opt.opponents = 2;
auto ranking = STARTINGHANDS::ComputeRanking<EvaluatorHighPoker, 2, 2, 5>(opt);
```

Precomputed rankings (equity vs 1 random hand) are in `rankings/`. The `rank_hands` tool computes and saves new ones:

```sh
./build/rank_hands holdem --trials 10000000 --out rankings/holdem.csv
./build/rank_hands omaha --opponents 2 --trials 200000 --out rankings/omaha_3way.csv
```

Games: `holdem`, `omaha`, `omaha8`, `omaha5`, `stud`, `razz`, `stud8`, `badugi`.

## CFR solver

`CFR.h` is a generic CFR+ solver for two-player zero-sum games with private hands, validated on Kuhn and
Leduc poker. `RazzCFR.h` and the `cfr_razz` tool solve heads-up limit razz on third street (the rest of the
hand settled by equity) and let you query and play against the solution:

```sh
./build/cfr_razz solve --iterations 1000 --out razz3.cfr
./build/cfr_razz query --strategy razz3.cfr --up 2 --opp-up K --down A3
./build/cfr_razz play --strategy razz3.cfr
```

`MCCFR.h` (Monte Carlo CFR with regret-based pruning and discounting) and `cfr_razz_full` solve **full heads-up
limit razz** (betting on every street, card abstraction from fourth street on), measure the result and export it
for the razz_explorer pages:

```sh
./build/cfr_razz_full solve --minutes 110 --out razz.mccfr   # about 2 hours on 2 cores
./build/cfr_razz_full br --strategy razz.mccfr               # exploitability lower bound, and where it comes from
./build/cfr_razz_full query --strategy razz.mccfr --down A3 --up 2 --opp-up K
./build/cfr_razz_full play --strategy razz.mccfr
./build/cfr_razz_full export-explorer --strategy razz.mccfr --dir ../razz_explorer/data/strategy
```

`RazzSubgame.h` and `RazzSubgame6.h` solve seventh street, or sixth and seventh street, exactly for given ranges.
`RazzMulti.h`, `RazzMultiMCCFR.h` and `cfr_razz3` do three-handed razz:

```sh
./build/cfr_razz3 solve --minutes 480 --out razz3way.mccfr
./build/cfr_razz3 match --strategy razz3way.mccfr --vs callstation
./build/cfr_razz3 play --strategy razz3way.mccfr              # you against two bots
```

Strategy files (`*.mccfr`, hundreds of MB) are not kept in git; `strategies/` is a place for them.
`results/` has the logs of a long solve and its measurements.

See [CFR.md](CFR.md).

## Building and running the tests

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure      # ~15 s
```

Without CMake: `g++ -std=c++20 -O2 -I. tests/run_tests.cpp tests/second_translation_unit.cpp -o run_tests && ./run_tests`.

Use `-DPOKER_SANITIZE=ON` (with `-DCMAKE_BUILD_TYPE=Debug`) to run the tests under AddressSanitizer and
UndefinedBehaviorSanitizer. GitHub Actions runs GCC, Clang, the sanitizer build and macOS on every push.

## Files

| File | Contents |
|---|---|
| `Card.h`, `BitOPS.h`, `Deck.h` | cards (rank and suit bits), bit helpers, a deck |
| `Evaluator.h` | the evaluator interface, `HandRanking`, subset helpers, the rank-count hash |
| `EvaluatorHigh.h` | high poker (`ComputeRankingHigh` reference, `FastRankingHigh` tables) |
| `EvaluatorOmaha.h`, `EvaluatorA5Lowball.h`, `Evaluator27Lowball.h`, `EvaluatorBadugi.h`, `EvaluatorHighLow.h` | the other games |
| `Range.h`, `RANGES.md` | ranges and their syntax |
| `Equity.h`, `Showdown.h` | the equity engine and pot splitting |
| `StartingHands.h`, `rankings/`, `tools/rank_hands.cpp` | starting-hand rankings, precomputed rankings, the ranking tool |
| `Game.h`, `Player.h`, `DrawingStrategy.h` | a simple game simulator and drawing strategies for draw games |
| `Useful.h`, `Utils.h`, `CardCombos.h` | the original equity / probability functions and starting-hand searches |
| `CFR.h`, `CFRToyGames.h`, `MCCFR.h`, `MCCFRToyGames.h`, `CFR.md` | the CFR+ and Monte Carlo CFR solvers, Kuhn and Leduc poker |
| `RazzCFR.h`, `RazzMCCFR.h`, `RazzFullMCCFR.h`, `data/` | heads-up razz: third street exact; 3rd+4th street; all streets (abstractions v1-v3); the razz equity tables |
| `BestResponse.h` | Monte Carlo best response (exploitability lower bounds) and evaluation of strategies on states |
| `RazzSubgame.h`, `RazzSubgame6.h` | seventh street, and sixth plus seventh street, solved exactly for given ranges |
| `RazzMulti.h`, `RazzMultiMCCFR.h` | limit razz for 2-7 players (rules) and the three-handed abstraction |
| `tools/cfr_razz.cpp`, `tools/cfr_razz34.cpp`, `tools/cfr_razz_full.cpp`, `tools/cfr_razz3.cpp`, `tools/solve_razz.sh` | the razz command-line tools and the long-solve script |
| `results/` | logs of a 4-hour heads-up solve (11.2 billion iterations) and its exploitability measurements |
| `Tests.h`, `TestsBruteForce.h`, `TestsCFR.h`, `TestsRazzMulti.h`, `tests/` | the tests |

## Tests

`TestsBruteForce.h` checks the library against independent brute-force references:

- every one of the 2,598,960 five-card hands for high, 2-7, A-5 (with and without the 8 qualifier) and Badugi,
- random 6/7-card hands, Omaha hands (2 from the hand + 3 from the board) and the hi/lo evaluators against
  the best legal 5-card hand,
- Monte Carlo equity against exact enumeration,
- the range generator against the original brute-force generator, and the range shorthand,
- the starting-hand classes (169 hold'em, 16432 Omaha hands).

See `CHANGES.md` for the history of fixes.
