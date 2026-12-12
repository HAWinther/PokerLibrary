# Badugi showdown engine

Select `badugi` and a card-pool size from 4 to 7. The engine completes unknown cards without replacement, then selects the best playable subset of at most four cards. The subset must have distinct ranks and distinct suits. More playable cards win before any rank comparison; among equal-size subsets, compare ranks from highest downward, with aces low. Suits never break ties, and straights do not count against the hand. A-2-3-4 in four suits is the best four-card hand.

The standard rules were checked against PokerStars' published Badugi rules: https://www.pokerstars.com/poker/games/badugi/. Standard Badugi has four cards; 5–7-card pools here are a deliberate best-subset extension for future mixed games. This mode computes showdown equity for the completed pool; it does not simulate Badugi draws or betting.

## Reusable APIs

```js
const Poker = require('./dist/engine.js');

// Card IDs: suit * 13 + rank index, suits shdc, ranks 23456789TJQKA.
const best = Poker.bestBadugi([12, 0, 25, 27, 41]);
// { score, cards, ranks, count }; ranks are ace-low, highest first.
const score = Poker.badugi([12, 0, 25, 27, 41]);
// Higher scores are better. These pure functions accept 1–7 known cards.

const result = Poker.calculate({
  game: 'badugi',
  handSize: 7, // 4, 5, 6 or 7; omitted => largest input length, minimum 4.
  hands: [[12, 13], [25]], // Omitted/null slots are random.
  dead: [],
  samples: 10000,
  seed: 42
});
```

The global `handSize` applies to every player. It defaults to four unless a longer input pool implies five, six or seven. Extra unknown slots are padded. `evaluate`, `rank`, `showdown`, validation, exact completion enumeration, Monte Carlo, seeded simulation and fractional pot shares all support Badugi. At most six players compete for the same physical deck.

`bestBadugi` checks all eligible subsets rather than greedily keeping the lowest card of each suit. For example, with As 2s Ah 3d 4c, the best hand uses 2s Ah 3d 4c: keeping As would lose a playable card. This pure evaluator can later be called independently of the Razz evaluator when settling a mixed-game pot; no Razzdugi game or split rule has been added yet.

Run `node tests/badugi.cjs`. It compares 2,000 random 4–7-card pools against an independent one-card-per-suit oracle, and checks the greedy-selection trap, ties, cardinality priority, exact runouts, invalid inputs, card-pool inference and six-player sampling.
