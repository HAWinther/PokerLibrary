# Poker Equity Lab

Dependency-free JavaScript showdown equity engine. It runs in Node.js or a
browser Web Worker. Every supported game is available in the page’s Game
selector and through the engine API.

## Games

| Game ID | Player slots | Board slots | High | Low |
| --- | ---: | ---: | --- | --- |
| `holdem` | 2 | 5 | Best five of seven | None |
| `omaha` | 4 | 5 | Exactly two hole cards and three board cards | None |
| `omaha_hilo` | 4 | 5 | Omaha high | Ace-to-five, eight-or-better |
| `stud` | 7 | 0 | Best five of seven | None |
| `razz` | 7 | 0 | None | Best five ace-to-five; no qualifier |
| `stud_hilo` | 7 | 0 | Best five of seven | Ace-to-five, eight-or-better |
| `omaha4_doubleboard` | 4 | 2 × 5 | Exactly two hole cards on each board | None |
| `omaha5_doubleboard` | 5 | 2 × 5 | Exactly two hole cards on each board | None |
| `omaha6_doubleboard` | 6 | 2 × 5 | Exactly two hole cards on each board | None |
| `triple_draw27` | 5 | 0 | None | Deuce-to-seven; three policy-driven draws |
| `razz27` | 7 | 0 | None | Best five deuce-to-seven |
| `stud_hilo_regular` | 7 | 0 | Best five of seven | Ace-to-five, no qualifier |
| `omaha5` | 5 | 5 | Exactly two hole cards and three board cards | None |
| `omaha6` | 6 | 5 | Exactly two hole cards and three board cards | None |
| `omaha5_hilo` | 5 | 5 | Omaha high | Ace-to-five, eight-or-better |
| `omaha6_hilo` | 6 | 5 | Omaha high | Ace-to-five, eight-or-better |
| `ostfold_razz` | 7 | 0 | None | Ace-to-five after the all-seven club shift |

Two through six players. High and low are evaluated independently, so they
may use different five-card subsets, including different hole-card pairs
in Omaha Hi-Lo. For ace-to-five low, aces are low and straights/flushes are ignored.
Omaha Hi-Lo and Stud/8 require five distinct ranks of eight or lower.
Stud Hi-Lo regular (`stud_hilo_regular`) has no low qualifier: the best
ace-to-five low always receives half the pot, including paired lows if
necessary. Its high and low subsets are independent. Razz has no qualifier:
even a paired hand can win if every opponent has a worse hand.

In Hi-Lo, half the pot goes to high and half to qualifying low. If no player
qualifies for low, high takes the whole pot. Each side splits equally among
tied winners. This accounts for scoops, quartering, and multiway fractions.

## Razz variants and Østfold Razz

`razz` uses ace-to-five lowball. `razz27` chooses the best five of seven
using deuce-to-seven rankings: aces high, straights and flushes penalized,
A2345 not a straight, no low qualifier. Both award the whole pot to low.

For the custom `ostfold_razz` rule:

1. Deal all seven physical cards for a player.
2. Count clubs across **all seven**, including cards that will not make the
   best five.
3. Shift every rank down by that count in the cycle A,2,3,...,Q,K; A wraps
   down to K. Suits do not change.
4. Select the best five-card ace-to-five low from the transformed seven.

For two clubs, A→Q, 2→K, 3→A, 4→2, ..., K→J. The club count is computed
independently for each player on every completed deal. Original physical
cards still determine blockers and deck uniqueness. Transformed ranks do
not remove additional physical cards from the deck. Pairs remain pairs
under the global cyclic shift; straights and flushes are ignored as in Razz.

Example: Ac 2c 3h 4d 5s 6h 7d has two clubs. Transformed ranks are
Q,K,A,2,3,4,5; its best low is a wheel even though neither club is among the
winning five. `ostfoldRanks(hand)` exposes the seven transformed ranks,
using A=1,...,K=13, for diagnostics. It assumes seven complete valid cards.

## Double-board bomb pots

Use `boards: [board1, board2]`, with up to five cards per board, instead of
`board`. Missing slots on either board are random.
Each board awards half the pot, split among tied winners on that board.
Exactly two hole cards and three cards from that board must be used. Hole
pairs may differ between boards. All hole cards, dead cards, and both boards
share a single deck; a card can appear only once across the whole scenario.
The bomb-pot ante/no-preflop-betting format does not change showdown equity.
These variants are high only.

```js
const bomb = calculate({
  game: 'omaha6_doubleboard',
  hands: [Array(6).fill(null), Array(6).fill(null)],
  boards: [Array(5).fill(null), Array(5).fill(null)],
  dead: [], samples: 10000, seed: 12
});
```

Each player's `boardEquity`, `boardWin`, and `boardTie` are two-element
arrays. `boardEquity[j]` is expected share of that board's half, on a 0..1
scale. Total equity is their average. `scoop` is the probability of winning
both boards outright. `quarter` includes winning one quarter of the pot
through a tie on one board. `highEquity` equals total equity; the aggregate
`highWin`/`highTie` indicate full/partial pot awards. Use the per-board fields
for actual board ranking ties. `showdown()` also returns the two board
outcomes in `boards`, each containing scores, winner indices, and shares.

## 2–7 Triple Draw and keep rules

Aces are always high. Straights and flushes count against low, and A2345 is
an ace-high hand rather than a straight. The best hand is an unsuited 75432.
Every player has five current-hand slots, no board, and up to three draws.

```js
const draw = calculate({
  game: 'triple_draw27',
  hands: [
    [0, 14, 28, 44, 24], // 2s 3h 4d 7c Kh
    [13, 27, 42, 6, 23] // 2h 3d 5c 8s Qh
  ],
  dead: [],
  startDraw: 1,
  drawRules: [
    [{maxRank: 8}, {maxRank: 8}, {maxRank: 9}],
    [{maxRank: 7}, {maxRank: 8}, {strategy: 'pat'}]
  ],
  samples: 50000, seed: 42
});
```

`drawRules[player][draw - 1]` applies **before that numbered draw**, on the
actual hand held then, including cards received on earlier draws. Each
player has three policies, indexed by the three absolute draw numbers.
`startDraw` is 1, 2, or 3 for the next draw to simulate, or 4 for showdown.
Earlier numbered policies are skipped; `hands` must describe the current
hand before `startDraw`. Known prior discards may be placed in `dead` if they
are to stay permanently excluded; the engine does not infer previous muck
or discard histories when starting midway through a hand.

| Policy | Behavior |
| --- | --- |
| `{strategy: 'threshold', maxRank: x}` | Keep ranks ≤ x, one card per rank; discard duplicates and higher ranks |
| `{strategy: 'lowdraw', maxRank: x}` | Same, also break a made straight or flush |
| `{strategy: 'pat'}` | Keep all five cards, even a pair, when explicitly requested |
| `{strategy: 'discardAll'}` | Discard all five |

Default: `lowdraw` with `maxRank: 8` before every draw for every player.
`maxRank` is 2..14 (T=10, J=11, Q=12, K=13, A=14). All threshold-based
policies discard duplicate ranks, retaining one representative card of
each rank. Among valid subsets, the heuristic prioritizes the number of
kept cards, lower ranks, then mixed suits. It does not solve optimal poker
strategy or estimate betting/fold decisions. A pat instruction explicitly
overrides threshold/pair-removal behavior.

Initial unknown cards are sampled before drawing. Players draw in listed
order. Replacement cards occupy discarded slots. The live stub and discard
pile persist through all three draws. When the stub has too few eligible
cards for a player, discards are recycled (PokerStars-style rules); no
player can redraw a specific card they previously discarded. Dead cards
remain permanently excluded. Impossible draws with too many blocked/dead
cards throw rather than discard unfavorable trials or report biased equity.
Unseen burns are marginalized. This reshuffle convention is explicit because
live-house procedures can differ.

Pending draws always use Monte Carlo, since subsequent keeps depend on
sampled intermediate hands. `method: 'exact'` rejects pending draws.
With `startDraw: 4`, final unknown-card enumeration uses the usual exact
budget. `stats[i].drawCounts` contains mean replacement counts for the three
numbered draws. Top-level `reshuffles` is the mean reshuffle count per trial.

`chooseKeep(hand, policy)` returns zero-based kept positions for a complete
five-card hand. `simulateDraw(scenario)` runs one seeded deal, returning
`initialHands`, final `hands`, `drawCounts`, `reshuffles`, and a `draws` trace
with draw number, player index, kept positions, discarded/drawn cards, and
the player's resulting hand. These diagnostics make strategy comparisons
reproducible.

## Partial hands: one card versus one card

```js
const result = calculate({
  game: 'razz',
  hands: [[0], [20]], // 2s versus 9h; six random cards for each player
  samples: 50000,
  seed: 42
});
```

`hands: [[], []]` means two fully random hands. You can specify different
numbers of known cards for different players, including a complete hand
against a completely unknown hand. Missing cards are sampled jointly from
the remaining deck without replacement, respecting all known hands, boards,
and dead cards. This is final-showdown equity conditional on the supplied
cards, not odds of winning the next street or a betting strategy.

In the page, choose Razz and press **Load example** for a single 2s versus
a single 9h, then **Calculate equity**. Leave the other twelve slots as `?`.
Use **Set unknown** to clear an individual slot or **Clear hand** for a player.

`normalizeScenario(scenario)` returns a validated copy with every omitted
slot explicitly padded to `null`, board arrays filled to their game sizes,
and omitted dead cards set to an empty array. It preserves known card
positions. `validate`, `calculate`, `showdown`, and `simulateDraw` all apply
this normalization. `showdown` continues to require completely known cards
and rejects a scenario that contains any random slots after normalization.

## Node.js API

```js
const { calculate } = require('./dist/engine.js');

const omaha = calculate({
  game: 'omaha_hilo',
  hands: [[12, 0, 24, 37], [25, 13, 10, 35]],
  board: [40, 28, 19, 11, 50],
  dead: []
});
// As 2s Kh Kd versus Ah 2h Qs Jd on 3c 4d 8h Ks Kc:
// high goes to player 1; both tie low. Equities are .75 and .25.
console.log(omaha.stats.map(player => player.equity));

const stud = calculate({
  game: 'stud_hilo',
  hands: [
    [12, 0, 1, 2, 11, 36, null], // As 2s 3s 4s Ks Qd, river unknown
    [25, 13, 14, 16, 37, 49, null] // Ah 2h 3h 5h Kd Qc, river unknown
  ],
  dead: [7, 8], // 9s Ts; board omitted for Stud/Razz
  samples: 50000,
  seed: 12345
});
console.log(stud);
```

Card IDs are `suit * 13 + rankIndex`. Suits: spades, hearts, diamonds,
clubs. Ranks: 2,3,4,5,6,7,8,9,T,J,Q,K,A. For example As=12, Ah=25.
Set any number of cards from zero to the game’s hand size. Short hands
are padded with random cards automatically; explicit `null` values also
represent random slots. The page starts with all cards random and reports
each hand’s set/random count. Switching games clears hands; “Clear hand”
clears just one player.
For Stud/Razz, known exposed and hidden cards both belong in that player's
seven-slot hand; unseen cards and future streets are `null`. Folded players'
known cards go in `dead`. There is no community board for these games: omit
`board` or pass `[]`. Single-board community games accept 0–5 board cards; omit `board` for
a fully random board. Double-board games accept two arrays of 0–5 cards;
omit `boards` to make both boards random. Omitted `dead` defaults to `[]`;
dead cards must be known. No input is mutated.

All unknowns are uniformly random without replacement across the entire
table, conditional on the known cards. Up/down card visibility does not
change that distribution. The engine does not infer ranges from betting or
opponents' exposed cards. Unseen burns and folded cards are implicitly
marginalized rather than explicitly removed.

### Calculation controls

`calculate(scenario, onProgress?)` accepts:

| Input | Default | Meaning |
| --- | --- | --- |
| `method` | `auto` | `auto`, `exact`, or `montecarlo` |
| `samples` | 50000 | Monte Carlo deals, integer 1–2000000 |
| `seed` | Unseeded | Optional unsigned 32-bit integer for reproducibility |

`auto` enumerates every distinct completion when there are at most 50,000;
otherwise it samples. Pending Triple Draw rounds always use Monte Carlo. `exact` throws above this limit; it never silently
samples. `montecarlo` always samples. Fully known showdowns are one exact
completion. Unknown cards within a single hand or board are enumerated as
unordered combinations because their order cannot affect showdown. The
card sets assigned to different players remain distinct. Each combination
has equal probability because it represents the same number of ordered
deals. Late-street Stud/Razz calculations and unknown hole cards can also
be exact when they fit the budget.

`onProgress` receives fractions in 0..1 and finishes at 1. The core call is
synchronous. `dist/worker.js` isolates it from the browser UI thread; the
worker accepts a scenario and posts `{progress}`, `{result}`, or `{error}`.
Terminate the worker to cancel. The worker supports all engine games.

### Results

Returns `{ exact, total, lowAwarded, stats }`. `total` is the number of
completions evaluated or Monte Carlo samples. `lowAwarded` is the fraction
of deals awarding a low pot (always 1 in low-only games and no-qualifier
Stud Hi-Lo, 0 in high-only games).
All statistics below are fractions, not percentages.

| Per-player statistic | Meaning |
| --- | --- |
| `equity` | Expected fraction of the entire pot |
| `highEquity`, `lowEquity` | Expected contributions from each side; sum to `equity` |
| `scoop`, `win` | Probability of winning the entire pot alone; these are aliases |
| `tie` | Probability of receiving a positive share smaller than the whole pot |
| `quarter` | Probability of receiving exactly one quarter of the entire pot |
| `highWin`, `highTie` | Sole high winner / tied high winner probabilities |
| `lowWin`, `lowTie` | Sole low winner / tied low winner probabilities |
| `lowQualify` | Probability of making a qualifying low (always 1 in low-only/no-qualifier games) |
| `error` | Approximate 95% Monte Carlo margin for total equity; zero for exact results |

For compatibility, `win` and `tie` retain their high-only meanings. In
Hi-Lo, `tie` includes partial awards even when no hand ranking ties, e.g.
a sole high winner receiving half the pot. Use `highTie`/`lowTie` to measure
actual hand ties. A scoop may also occur because no opponent qualifies for
low. `highWin` and `lowWin` are not mutually exclusive.

Equities sum to 1 across players. High/low equity fields are fractions of
the whole pot, not conditional fractions of that half. If no low qualifies,
all equity is high equity. In Razz all equity is low equity. The error uses
the per-deal total pot share so it includes covariance between high and low.
It uses a normal approximation and can be unreliable with very small samples
or rare outcomes; a zero empirical margin is not proof of certainty.

### Other exports

- `GAMES`: frozen game definitions (`name`, `handSize`, `boardSize`, `high`, `low`), plus `boardCount`, `draw`, `lowball`, `lowQualifier`, or `clubShift` for applicable variants.
- `EXACT_LIMIT`: the 50,000-completion exact-enumeration budget.
- `normalizeScenario(scenario)`: return a padded validated copy without mutating input.
- `validate(scenario)`: normalize then throw for invalid games, sparse/malformed inputs,
  invalid or duplicate cards, insufficient deck capacity, and bad controls.
- `showdown(scenario)`: validated fully known showdown; returns player
  `{high, low}` scores, high/low winner indices, per-side shares, and total shares.
- `evaluate(hand, board, game)`: low-level `{high, low}` scores; `null` means
  inactive side or no qualifying low. Assumes valid complete cards.
- `five(cards)`: standard five-card high score.
- `deuceSevenFive(cards)`: five-card deuce-to-seven score, higher is better.
- `ostfoldRanks(hand)`: transformed seven-card ranks (A=1..K=13), counting all physical clubs.
- `chooseKeep`, `simulateDraw`: keep-policy selection and a one-deal draw trace, described above.
- `lowFive(cards, qualifier = null)`: ace-to-five low score; with qualifier
  `8`, returns `null` for a nonqualifying hand.
- `rank(hand, board, game)`: high score for high/Hi-Lo games, low score for Razz.

All numeric evaluator scores use **higher = better**, including low scores.
Low and high scores are separate scales and must not be compared to each other.
Low-level evaluators assume validated complete hands; use `showdown` at input
boundaries.

## Tests

```sh
node tests/engine.cjs
node tests/variants.cjs
node tests/exhaustive.cjs
node tests/worker.cjs
node tests/bomb-draw.cjs
node tests/more-variants.cjs
node tests/ui-scenarios.cjs
node tests/partial-hands.cjs
```

The exhaustive test checks every one of the 2,598,960 five-card hands against
independent high, ace-to-five and deuce-to-seven category counts, 6,175 distinct ace-to-five low ranks,
and 57,344 eight-or-better qualifying combinations. Variant tests cover
Razz ordering including pairs, qualifiers, independent high/low selection,
Omaha card-use constraints, scoops, quartering, multiway ties, no-low deals,
exact Stud river enumeration, deck exhaustion, input immutability,
reproducibility, Monte Carlo agreement with exact results, six-player
simulations for every game, and the Web Worker messaging contract. Bomb-pot/draw tests cover shared-deck blocking across boards, all hole-card pairs, quartering, per-draw thresholds, duplicate-rank removal, exact versus Monte Carlo benchmarks, seeded draw traces, and forced reshuffles. Additional tests check 2–7 Razz, no-qualifier Stud Hi-Lo, 5/6-card Omaha High/Hi-Lo, Østfold rank wrapping and clubs outside the best five, unknown-card club-count changes against an independent oracle, and the UI switch/example/reset payloads for all supported games.

## Rule references

- [Omaha Hi-Lo](https://www.pokerstars.com/poker/games/omaha/high-low/)
- [Seven-card Stud Hi-Lo](https://www.pokerstars.com/poker/games/stud/high-low/)
- [Razz](https://www.pokerstars.com/poker/games/razz/)
- [Double-board bomb pots](https://www.pokerstars.com/poker/learn/news/what-is-a-bomb-pot-in-poker/)
- [2–7 Triple Draw](https://www.pokerstars.com/poker/games/draw/2-7/)
- [Draw reshuffles](https://www.pokerstars.com/poker/games/draw/reshuffle/)

## Scope

Equity assumes all listed players reach showdown and compete for one equal
pot. Cash EV, betting/fold probabilities, unequal investments, side pots,
rake, hand ranges, odd-chip rounding, and Stud's deck-exhaustion shared
seventh-card fallback are not implemented. Scenarios requiring more than
52 simultaneous cards are rejected. The current page exposes every game;
visual refinement remains separate from the calculation engine. Browser QA
verified empty initial hands, the one-card Razz example, a completed
10,000-deal calculation, and per-player clearing. Partial-hand tests cover
every known-card count in all supported games, board padding, duplicate checks,
deck capacity, exact enumeration, Triple Draw, and seeded equivalence
between short and explicitly padded inputs.


## Badugi and latest ranges

Badugi supports showdown equity with a 4–7-card pool and exports pure `badugi` and `bestBadugi` evaluators for future mixed games. See [BADUGI.md](BADUGI.md). Hold’em, Stud variants, Razz variants and all Omaha variants support ranges; percentage sources and syntax limits are documented in [RANGES.md](RANGES.md).
