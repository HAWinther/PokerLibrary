# ICM calculator

Open `/icm.html`, or follow **ICM calculator** from the hand-equity page.

## Methods

- 1–10 players: exact dynamic programming over all subsets of remaining players,
  using ordinary floating-point arithmetic. Every possible finishing order is
  represented; this is not Monte Carlo.
- 11–4,000 players: an independent implementation of **DE-ICM Algorithm 1**,
  Wataru Inariba (GTO Wizard), October 2026, arXiv:2610.06028v1.
  It uses deterministic quadrature and is labeled **near-exact**, not exact.

DE-ICM settings follow Appendix C: normalize stacks by 20 times the largest
stack, sort ascending, use exp-exp nodes `t = exp(x - exp(-x))` on
`[-3.75,27.5)`. Grid steps are 1/8 up to 50 players, 1/16 up to 200,
1/32 up to 1,000, and 1/64 up to 4,000. Ahead probabilities use `-expm1(-s*t)`.
The shared full Poisson-binomial polynomial is divided by each player's
factor, forwards for q >= 1/2 and backwards otherwise, with the published
coefficient clamp. The backward pass starts from degree n even if only a few
places pay. The result is restored to the original player order.

Supported stack ratios are at most 1e9:1. Active stacks must be strictly
positive. The small-field solver is also an independent reference for
checking DE-ICM. No GTO Wizard product code or service is used.

Sources:

- [DE-ICM paper](https://arxiv.org/abs/2610.06028)
- [PokerStars nine-player Sit & Go payouts](https://www.pokerstars.com/poker/learn/lesson/an-introduction/)
- [2026 WSOP Main Event final-nine payouts](https://www.wsop.com/news/wsop-updates-2026-the-main-event-bubble-set-to-pop-today/)

## Stack entry and local file imports

Known stacks may be pasted or imported from a `.txt`, `.csv`, or `.json`
file, up to 2 MB and 4,000 players. Files are read locally with File.text(),
not uploaded to a server. Formats include:

```text
5000
3000
2000
```

```csv
name,stack
Hans,5000
Alice,3000
Bob,2000
```

Numeric lists separated by spaces, commas or semicolons are accepted, as are
JSON arrays of numbers or `{name,stack}` objects. UTF-8 BOMs, empty lines,
and lines beginning with `#` are handled. Use decimal points and no thousands
separators. Imported names are displayed as text, not HTML.

The file handler validates before replacing the current list. After import,
Known stacks is selected and the player count and method are shown. For a
field exceeding nine players, choose custom payouts or the MTT research
preset; the sourced Sit & Go and WSOP presets cover at most nine remaining.

## Generated fields

Enter remaining player count N, your stack / field average r, distribution,
and seed. Average stack is normalized to 1, total chips to N, hero to r,
and opponents sum to N-r. Opponents may be equal, or lognormal with sigma
0.35 (narrow), 0.85 (moderate) or 1.4 (wide), then rescaled to conserve chips.
The generation is seeded and reproducible. These spreads are assumptions,
not empirically fitted tournament distributions. One generated field is
solved per run; the result is not averaged across possible fields. The
CSV export provides every generated stack and ICM value, even when the UI
shows only the first 100 rows.

## Payouts

Custom payouts are amounts listed from first place downward. Zeroes for unpaid
places may be omitted. They must be non-negative and non-increasing, with a
positive first prize. If more payouts are supplied than players remaining,
already-awarded lower places are excluded; the top N values are not rescaled.
ICM values conserve the sum of the remaining payouts.

Available presets:

- PokerStars nine-player Sit & Go: 50/30/20, scaled to the entered pool.
- WSOP 2026 Main Event final nine: published ratios, scaled to the entered
  pool. This is not a full-field payout structure.
- DE-ICM paper Appendix E research model: pay the top ceil(15% of ORIGINAL
  entrants), with weights proportional to rank^-0.8, normalized to the
  entered original pool. This is explicitly a model, not a live operator
  schedule. Original entrants cannot be fewer than players remaining.

Presets are sourced snapshots and do not fetch a live tournament lobby.
Changes to preset pool or original entrant count regenerate the preset.
Custom amounts are not rescaled by the prize-pool field.

## Results and API

`require('./dist/icm-engine.js')` exports:

- `exact(stacks, prizes, onProgress?)`
- `deICM(stacks, prizes, onProgress?)`
- `calculate(stacks, prizes, onProgress?)`: selects exact up to ten, DE-ICM above
- `generateField(N, heroRatio, spread?, seed?)`
- `parseStacks(text)`, `parsePayouts(text)`, `modelPayouts(entries,pool)`
- `validate(stacks,prizes)` and `MAX_PLAYERS`

Results include method, paid-place count, remaining pool, and player rows
with chip share, ICM equity, prize share, linear chip EV, first-place and
cash probabilities, and paid-place probabilities. Probability columns must
sum to one and equities must sum to the remaining pool. Violations above
1e-7 cause a numerical error rather than returning a misleading result.
These conservation checks are diagnostics, not a rigorous bound on every
individual probability's relative error.

The browser uses a separate Worker and supports cancellation. Node calls are
synchronous. All inputs are preserved. Results can be downloaded as CSV;
spreadsheet formula prefixes in imported names are escaped on export.

ICM is expected prize money under a model. It does not account for skill,
position, future blinds, bounties, or betting decisions. Generated-field
uncertainty is separate from DE-ICM's numerical accuracy.

## Verification

```sh
node tests/icm.cjs
node tests/icm-import.cjs
```

Tests compare exact DP and DE-ICM to an independent finishing-order recursion,
then check equal stacks, linear and flat prizes, first/two-place closed forms,
stack ratios up to 1e9, scale invariance, prize conservation, seeded fields,
and text/CSV/JSON parsing. Import-handler tests execute the actual async
file callback for 10/12-player files and malformed/oversized files, including
mode switching and calculation of the loaded full field.

The earlier implementation was checked in a browser for both modes, and a
4,000-player winner-take-all calculation agreed with its closed form to
floating-point precision (about 34 seconds in the test environment). A browser
file-chooser test was interrupted; the application file callback is covered
by the tests above.
