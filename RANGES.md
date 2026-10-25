# Range syntax

A range is a list of **clauses separated by commas**, optionally followed by `|` and **dead cards**:

```
QQ+,AKs,AKo | As Kd
```

A hand (combo) is in the range if it matches at least one clause and contains none of the dead cards.
Clauses can be standard shorthand (`AKs`), a top percentage (`top25%`) or the general syntax (`AxKx`).
Ranges are expanded with `RANGE::GenericRange::generate_range(range, ncards)`, where `ncards` is the
number of cards in a hand (2 for hold'em, 4 for Omaha, ...). If a clause describes fewer cards than
`ncards`, the remaining cards can be anything: in Omaha, `AA` means "every hand containing two aces".

## Standard shorthand

| Clause | Meaning | Combos (hold'em) |
|---|---|---|
| `AA` | pocket aces | 6 |
| `KK+` | KK and better: KK, AA | 12 |
| `99-` | 99 and lower: 99, 88, ..., 22 | 48 |
| `TT-77` | TT, 99, 88, 77 | 24 |
| `AK` | ace-king, all suits | 16 |
| `AKs` / `AKo` | ace-king suited / offsuit | 4 / 12 |
| `A2s+` | A2s, A3s, ..., AKs (the kicker goes up to one below the top card) | 48 |
| `KTo+` | KTo, KJo, KQo | 36 |
| `QJ+` | QJ (the kicker is already one below the top card) | 16 |
| `K9-` | K9, K8, ..., K2 | 128 |
| `A5s-A2s` | A5s, A4s, A3s, A2s | 16 |
| `KQo-K9o` | KQo, KJo, KTo, K9o | 48 |

The ace is high in the shorthand. With more than 2 cards per hand, `AKs` means "contains an ace and a king of
the same suit" and `AKo` "contains an ace and a king of different suits".

## Top X% of hands

| Clause | Meaning |
|---|---|
| `top25%` | the best 25% of all starting hands (combos) |
| `top10-25%` | the hands between the best 10% and the best 25% |

These need a starting-hand ranking for the number of cards in the hand (see `StartingHands.h`):

```cpp
STARTINGHANDS::LoadAndRegister("rankings/holdem.csv");        // precomputed: equity vs a random hand
RANGE::GenericRange r;
r.generate_range("top25%|AsKd", 2);                           // combine with dead cards and other clauses
```

The hands are ranked by class (`AKs`, `AKo`, ...), and the class that crosses the boundary is included, so
`top25%` in hold'em is 334 combos (25.2%). `Ranking::top(percent, Boundary::AtMost)` or `Boundary::Nearest`
give the other conventions.

## General syntax

The general syntax describes each card of the hand. The order of the cards does not matter: a hand matches
if *some* ordering of its cards matches the clause.

### Cards

| Symbol | Meaning |
|---|---|
| `A K Q J T 9 ... 2` | a card of that rank |
| `As`, `Kh`, `Td`, `2c` | a specific card |
| `*` | any card |
| `B` | a big card: J, Q, K or A |
| `M` | a medium card: 7, 8, 9 or T |
| `L` | a low card: A, 2, ..., 8 |
| `K+` | a card of rank K or higher (K, A) |
| `9-` | a card of rank 9 or lower (9, ..., 2 and A as a low card) |
| `K+h`, `9-s` | ... of a specific suit |

So `K+K` is "a king and a card of rank K or higher" (KK, AK), and `KsA` is "the king of spades and an ace".

### Unspecified suits: `w`, `x`, `y`, `z`

Cards with the same letter have the same suit; cards with different letters have different suits.

| Clause | Meaning | Combos (hold'em) |
|---|---|---|
| `AxKx` | suited AK | 4 |
| `AxKy` | offsuit AK | 12 |
| `xx` | any two suited cards | 312 |
| `AxAyKxKy` (Omaha) | double-suited AAKK | 6 |

A suit letter on its own means "any card of that suit": `xx` is the same as `*x*x`.

### No pairs: `{...}`

All cards inside curly brackets have different ranks: `{**}` is every non-paired hold'em hand (1248),
`{A234}` (Omaha) is every hand with an A, 2, 3 and 4.

### Spans: `[...~...]`, `[...+]`, `[...-]`

Move all the cards in the brackets up or down **together**:

| Clause | Meaning | Combos (hold'em) |
|---|---|---|
| `[65~T9]` | 65, 76, 87, 98, T9 | 80 |
| `[T9~65]` | the same (either direction) | 80 |
| `[22+]` | every pair | 78 |
| `[65+]` | 65, 76, ..., AK | 144 |
| `[65-]` | 65, 54, 43, 32, 2A | 80 |
| `[JT98~5432]` (Omaha) | 5432, 6543, ..., JT98 | 1792 |

Every card that moves must move by the same number of steps; `[A2~54]` is rejected (A→5 is 4 steps, 2→4 is 2)
and should be written `[2A~54]` (A2, 32, 43, 54).

## Changes from earlier versions

Before the standard shorthand was added, some clauses meant something else. To get the old meaning, write:

| Old clause | Old meaning | Now write |
|---|---|---|
| `KK+` | a K and a card K or higher (KK, AK) | `K+K` |
| `AKs` | an A and the K of spades | `KsA` |
| `22+` | a 2 and a card 2 or higher (every hand with a 2) | `2+2` |
| `99-` | a 9 and a card 9 or lower | `9-9` |
| `AK+` | an A and a card K or higher (AK, AA) | `K+A` |

`M` used to include the ace by mistake; it is now 7-T only.
