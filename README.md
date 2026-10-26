# PokerLibrary

A header-only C++20 library for poker hand evaluation, ranges and equity simulations.

- **Evaluators**: high poker (hold'em, stud, draw), Omaha (4-6 cards, high and 8-or-better low),
  A-5 lowball (razz), 2-7 lowball, Badugi and hi/lo combinations (stud8, Archie, Dramaha).
- **Ranges**: standard shorthand (`QQ+,A2s+,KQo`) plus a general syntax for any game (suit patterns `AxAyKxKy`,
  spans `[65~T9]`, card classes, dead cards), expanded to all matching combos. See [RANGES.md](RANGES.md).
- **Equity**: Monte Carlo equity of hands or ranges, with an optional fixed board, for any of the games.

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

`MCCFR.h` (Monte Carlo CFR with regret-based pruning) and `cfr_razz_full` solve **full heads-up limit razz**
(betting on every street, card abstraction from fourth street on):

```sh
./build/cfr_razz_full solve --iterations 1000000000 --out razz.mccfr   # about an hour on 2 cores
./build/cfr_razz_full query --strategy razz.mccfr --down A3 --up 2 --opp-up K
./build/cfr_razz_full play --strategy razz.mccfr
```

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
| `CFR.h`, `CFRToyGames.h`, `RazzCFR.h`, `MCCFR.h`, `MCCFRToyGames.h`, `RazzMCCFR.h`, `RazzFullMCCFR.h`, `CFR.md`, `tools/cfr_razz*.cpp`, `data/` | the CFR solvers, Kuhn/Leduc, razz (third street exact; 3rd+4th; all streets), the razz equity tables |
| `Tests.h`, `TestsBruteForce.h`, `TestsCFR.h`, `tests/` | the tests |

## Tests

`TestsBruteForce.h` checks the library against independent brute-force references:

- every one of the 2,598,960 five-card hands for high, 2-7, A-5 (with and without the 8 qualifier) and Badugi,
- random 6/7-card hands, Omaha hands (2 from the hand + 3 from the board) and the hi/lo evaluators against
  the best legal 5-card hand,
- Monte Carlo equity against exact enumeration,
- the range generator against the original brute-force generator, and the range shorthand,
- the starting-hand classes (169 hold'em, 16432 Omaha hands).

See `CHANGES.md` for the history of fixes.
