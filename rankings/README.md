# Precomputed starting-hand rankings

Each file ranks every starting-hand class of a game by its equity against one random hand (all-in before any
cards are dealt), computed with `tools/rank_hands`. Load one with
`STARTINGHANDS::LoadAndRegister("rankings/holdem.csv")` (this also enables `top25%` in ranges), or use
`LoadOrComputeRanking`, which computes and saves a file when it is missing.

| File | Game | Classes | Showdowns per class | Std. error |
|---|---|---|---|---|
| `holdem.csv` | Texas hold'em | 169 | 10,000,000 | ~0.015% |
| `omaha.csv` | Omaha high | 16432 | 200,000 | ~0.1% |
| `omaha8.csv` | Omaha hi-lo 8 or better | 16432 | 200,000 | ~0.1% |
| `stud.csv` | 7-card stud (first 3 cards) | 1755 | 1,000,000 | ~0.05% |
| `razz.csv` | Razz (first 3 cards) | 455 | 1,000,000 | ~0.05% |
| `stud8.csv` | Stud hi-lo 8 or better (first 3 cards) | 1755 | 1,000,000 | ~0.05% |

Hands whose equities differ by less than about two standard errors may be in either order (e.g. AQs and 77 in
hold'em differ by 0.02%). To recompute with more precision or against more opponents:

```sh
./build/rank_hands omaha --trials 1000000 --out rankings/omaha.csv
./build/rank_hands holdem --opponents 2 --out rankings/holdem_3way.csv
```
