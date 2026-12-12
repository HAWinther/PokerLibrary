/* Poker equity engine. No DOM, network, or third-party dependencies.
 * Card IDs: suit * 13 + rank, suits = spades/hearts/diamonds/clubs,
 * ranks = 2..A. null represents an unknown card.
 */
(function (root) {
  'use strict';

  function combinations(n, k) {
    const result = [];
    function visit(chosen, start) {
      if (chosen.length === k) { result.push(chosen); return; }
      for (let i = start; i <= n - (k - chosen.length); i++) {
        visit([...chosen, i], i + 1);
      }
    }
    visit([], 0);
    return result;
  }

  const BOARD_TRIPLES = combinations(5, 3);
  const SEVEN_FIVES = combinations(7, 5);
  const OMAHA_PAIRS = {4: combinations(4, 2), 5: combinations(5, 2), 6: combinations(6, 2)};

  // Lexicographic hand score: category followed by rank kickers in base 15.
  // Higher wins. Categories 0..8: high card through straight flush.
  function five(cards) {
    const counts = Array(15).fill(0);
    const ranks = cards.map(c => c % 13 + 2).sort((a, b) => b - a);
    for (const rank of ranks) counts[rank]++;
    const flush = cards.every(c => Math.floor(c / 13) === Math.floor(cards[0] / 13));
    const unique = [...new Set(ranks)];
    if (unique[0] === 14) unique.push(1); // Ace can be low in a wheel.
    let straight = 0;
    for (let i = 0; i <= unique.length - 5; i++) {
      if (unique[i] - unique[i + 4] === 4) { straight = unique[i]; break; }
    }
    const groups = [];
    for (let rank = 14; rank >= 2; rank--) {
      if (counts[rank]) groups.push([counts[rank], rank]);
    }
    groups.sort((a, b) => b[0] - a[0] || b[1] - a[1]);
    const ordered = groups.map(g => g[1]);
    let value;
    if (flush && straight) value = [8, straight];
    else if (groups[0][0] === 4) value = [7, ...ordered];
    else if (groups[0][0] === 3 && groups[1][0] === 2) value = [6, ...ordered];
    else if (flush) value = [5, ...ranks];
    else if (straight) value = [4, straight];
    else if (groups[0][0] === 3) value = [3, ...ordered];
    else if (groups[0][0] === 2 && groups[1][0] === 2) value = [2, ...ordered];
    else if (groups[0][0] === 2) value = [1, ...ordered];
    else value = [0, ...ranks];
    while (value.length < 6) value.push(0);
    return value.reduce((score, rank) => score * 15 + rank, 0);
  }

  // Pure subset evaluator, reusable by mixed games. Aces low; suits never break ties.
  function bestBadugi(hand) {
    if (!Array.isArray(hand) || hand.length < 1 || hand.length > 7 || hand.some(c => !Number.isInteger(c) || c < 0 || c > 51) || new Set(hand).size !== hand.length) throw Error('Badugi evaluator accepts 1–7 distinct known cards.');
    let best = null;
    for (let mask = 1; mask < (1 << hand.length); mask++) {
      const cards = hand.filter((_, i) => mask & (1 << i)); if (cards.length > 4) continue;
      const ranks = cards.map(c => c % 13 === 12 ? 1 : c % 13 + 2);
      if (new Set(ranks).size !== cards.length || new Set(cards.map(c => Math.floor(c / 13))).size !== cards.length) continue;
      ranks.sort((a,b) => b-a); const padded = [...ranks, ...Array(4-ranks.length).fill(0)];
      const score = cards.length * 15 ** 4 - padded.reduce((v,r) => v*15+r, 0);
      if (!best || score > best.score) best = {score, cards: cards.slice(), ranks, count: cards.length};
    }
    return best;
  }
  const badugi = hand => bestBadugi(hand).score;

  const GAMES = Object.freeze(Object.fromEntries(Object.entries({
    holdem: {name: "Texas Hold'em", handSize: 2, boardSize: 5, high: true, low: false},
    omaha: {name: '4-card Omaha High', handSize: 4, boardSize: 5, high: true, low: false},
    omaha_hilo: {name: '4-card Omaha Hi-Lo 8-or-better', handSize: 4, boardSize: 5, high: true, low: true},
    stud: {name: 'Seven-card Stud', handSize: 7, boardSize: 0, high: true, low: false},
    badugi: {name: 'Badugi', handSize: 4, maxHandSize: 7, boardSize: 0, high: false, low: true, badugi: true},
    razz: {name: 'Razz', handSize: 7, boardSize: 0, high: false, low: true},
    stud_hilo: {name: 'Seven-card Stud Hi-Lo 8-or-better', handSize: 7, boardSize: 0, high: true, low: true},
    omaha4_doubleboard: {name: '4-card Omaha · Double-board bomb pot', handSize: 4, boardSize: 5, boardCount: 2, high: true, low: false},
    omaha5_doubleboard: {name: '5-card Omaha · Double-board bomb pot', handSize: 5, boardSize: 5, boardCount: 2, high: true, low: false},
    omaha6_doubleboard: {name: '6-card Omaha · Double-board bomb pot', handSize: 6, boardSize: 5, boardCount: 2, high: true, low: false},
    triple_draw27: {name: '2–7 Triple Draw', handSize: 5, boardSize: 0, high: false, low: true, draw: true},
    razz27: {name: '2–7 Razz', handSize: 7, boardSize: 0, high: false, low: true, lowball: '27'},
    stud_hilo_regular: {name: 'Stud Hi-Lo · No qualifier', handSize: 7, boardSize: 0, high: true, low: true, lowQualifier: null},
    omaha5: {name: '5-card Omaha High', handSize: 5, boardSize: 5, high: true, low: false},
    omaha6: {name: '6-card Omaha High', handSize: 6, boardSize: 5, high: true, low: false},
    omaha5_hilo: {name: '5-card Omaha Hi-Lo 8-or-better', handSize: 5, boardSize: 5, high: true, low: true},
    omaha6_hilo: {name: '6-card Omaha Hi-Lo 8-or-better', handSize: 6, boardSize: 5, high: true, low: true},
    ostfold_razz: {name: 'Østfold Razz', handSize: 7, boardSize: 0, high: false, low: true, clubShift: true}
  }).map(([id, rule]) => [id, Object.freeze(rule)])));

  function rules(game) {
    if (!Object.hasOwn(GAMES, game)) throw Error('Unsupported game: ' + String(game));
    return GAMES[game];
  }

  // Ace-to-five lowball. Higher scores are better, as with five().
  // Straights and flushes are ignored. Pairs still count against the hand.
  // With a qualifier, null means the five cards do not qualify for low.
  function lowFive(cards, qualifier = null) {
    const counts = Array(14).fill(0);
    const ranks = cards.map(c => c % 13 === 12 ? 1 : c % 13 + 2);
    for (const rank of ranks) counts[rank]++;
    const groups = [];
    for (let rank = 13; rank >= 1; rank--) {
      if (counts[rank]) groups.push([counts[rank], rank]);
    }
    if (qualifier !== null && (groups.length !== 5 || Math.max(...ranks) > qualifier)) return null;
    groups.sort((a, b) => b[0] - a[0] || b[1] - a[1]);
    let category = 0;
    if (groups[0][0] === 4) category = 5;
    else if (groups[0][0] === 3 && groups[1][0] === 2) category = 4;
    else if (groups[0][0] === 3) category = 3;
    else if (groups[0][0] === 2 && groups[1][0] === 2) category = 2;
    else if (groups[0][0] === 2) category = 1;
    const value = [category, ...groups.map(g => g[1])];
    while (value.length < 6) value.push(0);
    return 6 * 15 ** 5 - value.reduce((score, rank) => score * 15 + rank, 0);
  }

  // Deuce-to-seven: aces are high, straights/flushes count against low.
  // A2345 is ace-high rather than a straight (including the suited case).
  function deuceSevenFive(cards) {
    let score = five(cards);
    const ranks = cards.map(c => c % 13 + 2).sort((a, b) => b - a);
    if (ranks.join(',') === '14,5,4,3,2') {
      const flush = cards.every(c => Math.floor(c / 13) === Math.floor(cards[0] / 13));
      score = [flush ? 5 : 0, ...ranks].reduce((v, r) => v * 15 + r, 0);
    }
    return 9 * 15 ** 5 - score;
  }

  // Ranks in ace-to-five order (A=1,...,K=13). Count clubs across
  // all seven physical cards, then shift every rank before choosing five.
  function ostfoldRanks(hand) {
    const shift = hand.filter(c => Math.floor(c / 13) === 3).length;
    return hand.map(c => {
      const rank = c % 13 === 12 ? 1 : c % 13 + 2;
      return ((rank - 1 - shift) % 13 + 13) % 13 + 1;
    });
  }

  // Fully dealt, validated hands only. High and low select their best five
  // independently, including different hole-card pairs in Omaha Hi-Lo.
  function evaluate(hand, board, game) {
    const rule = rules(game);
    if (rule.badugi) return {high: null, low: badugi(hand)};
    if (rule.draw) return {high: null, low: deuceSevenFive(hand)};
    if (rule.clubShift) {
      const shifted = ostfoldRanks(hand);
      hand = hand.map((card, i) => Math.floor(card / 13) * 13 + (shifted[i] === 1 ? 12 : shifted[i] - 2));
    }
    let high = null, low = null;
    function consider(cards) {
      if (rule.high) high = Math.max(high ?? -1, five(cards));
      if (rule.low) {
        const qualifier = Object.hasOwn(rule, 'lowQualifier') ? rule.lowQualifier : (rule.high ? 8 : null);
        const score = rule.lowball === '27' ? deuceSevenFive(cards) : lowFive(cards, qualifier);
        if (score !== null) low = Math.max(low ?? -1, score);
      }
    }
    if (rule.boardSize && rule.handSize >= 4) {
      for (const pair of OMAHA_PAIRS[rule.handSize]) {
        for (const triple of BOARD_TRIPLES) {
          consider([hand[pair[0]], hand[pair[1]], ...triple.map(i => board[i])]);
        }
      }
    } else {
      const seven = rule.boardSize ? [...hand, ...board] : hand;
      for (const indices of SEVEN_FIVES) consider(indices.map(i => seven[i]));
    }
    return {high, low};
  }

  // Backward-compatible primary rank: high in high/Hi-Lo games, low in Razz.
  function rank(hand, board, game) {
    const scores = evaluate(hand, board, game);
    return rules(game).high ? scores.high : scores.low;
  }

  function validateComplete(s) {
    if (!s || typeof s !== 'object') throw Error('Specify a scenario object.');
    const rule = rules(s.game);
    if (!Array.isArray(s.hands) || s.hands.length < 2 || s.hands.length > 6) {
      throw Error('Specify 2 to 6 player hands.');
    }
    const handSize = rule.badugi ? s.handSize : rule.handSize;
    if(rule.badugi && (!Number.isInteger(handSize) || handSize < 4 || handSize > 7)) throw Error('Badugi handSize must be 4, 5, 6 or 7.');
    // Array.from exposes sparse slots as undefined rather than skipping them.
    if (Array.from(s.hands).some(h => !Array.isArray(h) || h.length !== handSize)) {
      throw Error('Hands for ' + rule.name + ' must have ' + handSize + ' slots.');
    }
    if (rule.boardCount === 2) {
      if (!Array.isArray(s.boards) || s.boards.length !== 2 || Array.from(s.boards).some(b => !Array.isArray(b) || b.length !== 5)) {
        throw Error('Double-board Omaha requires boards: [five slots, five slots].');
      }
      if (s.board !== undefined && (!Array.isArray(s.board) || s.board.length)) throw Error('Use boards, not board, for double-board games.');
    } else {
      if (s.boards !== undefined) throw Error('This game uses board, not boards.');
      const board = s.board === undefined && rule.boardSize === 0 ? [] : s.board;
      if (!Array.isArray(board) || board.length !== rule.boardSize) {
        throw Error(rule.boardSize ? 'Board must have five slots; use null for unknown cards.' : 'Stud and Razz have no community board; omit board or use [].');
      }
    }
    if (!Array.isArray(s.dead) || Array.from(s.dead).some(c => c === null)) {
      throw Error('Dead cards must be an array of known cards.');
    }
    const all = [...s.hands.flatMap(h => Array.from(h)), ...scenarioBoards(s).flatMap(b => Array.from(b)), ...s.dead];
    if (all.some(c => c !== null && (!Number.isInteger(c) || c < 0 || c > 51))) {
      throw Error('Cards must be integers 0 to 51 or null.');
    }
    if (all.length > 52) throw Error('Too many dead cards to deal all hands and the board.');
    const known = all.filter(c => c !== null);
    if (new Set(known).size !== known.length) throw Error('A card has been used more than once.');
    if (s.samples !== undefined && (!Number.isInteger(s.samples) || s.samples < 1 || s.samples > 2000000)) {
      throw Error('Samples must be an integer from 1 to 2000000.');
    }
    if (s.seed !== undefined && (!Number.isInteger(s.seed) || s.seed < 0 || s.seed > 4294967295)) {
      throw Error('Seed must be a 32-bit unsigned integer.');
    }
    if (s.method !== undefined && !['auto', 'exact', 'montecarlo'].includes(s.method)) {
      throw Error('Method must be auto, exact, or montecarlo.');
    }
    if (rule.draw) {
      const start = s.startDraw ?? 1;
      if (!Number.isInteger(start) || start < 1 || start > 4) throw Error('startDraw must be 1, 2, 3, or 4 (showdown).');
      if (s.drawRules !== undefined) {
        if (!Array.isArray(s.drawRules) || s.drawRules.length !== s.hands.length || Array.from(s.drawRules).some(r => !Array.isArray(r) || r.length !== 3)) {
          throw Error('drawRules needs three rules per player, one before each numbered draw.');
        }
        for (const player of s.drawRules) for (const policy of player) validateDrawRule(policy);
      }
    }

  }

  // Public inputs may contain only the known cards. Expand omitted slots
  // before validation and sampling, without changing the caller's arrays.
  function normalizeScenario(s) {
    if (!s || typeof s !== 'object') throw Error('Specify a scenario object.');
    const rule = rules(s.game);
    if (!Array.isArray(s.hands) || s.hands.length < 2 || s.hands.length > 6) throw Error('Specify 2 to 6 player hands.');
    function pad(cards, count, label) {
      if (!Array.isArray(cards) || cards.length > count) throw Error(label + ' accepts 0 to ' + count + ' cards.');
      return [...cards, ...Array(count - cards.length).fill(null)];
    }
    const handSize = rule.badugi ? (s.handSize ?? Math.max(4, ...s.hands.map(h => Array.isArray(h) ? h.length : 0))) : rule.handSize;
    if(rule.badugi && (!Number.isInteger(handSize) || handSize < 4 || handSize > 7)) throw Error('Badugi handSize must be 4, 5, 6 or 7.');
    const normalized = {...s, ...(rule.badugi ? {handSize} : {}),
      hands: Array.from(s.hands, h => pad(h, handSize, 'Hand')),
      dead: s.dead === undefined ? [] : (Array.isArray(s.dead) ? [...s.dead] : s.dead)
    };
    if (rule.boardCount === 2) {
      const boards = s.boards === undefined ? [[], []] : s.boards;
      if (!Array.isArray(boards) || boards.length !== 2) throw Error('Double-board Omaha requires two board arrays.');
      normalized.boards = Array.from(boards, b => pad(b, 5, 'Board'));
    } else {
      normalized.board = pad(s.board === undefined ? [] : s.board, rule.boardSize, 'Board');
    }
    validateComplete(normalized);
    return normalized;
  }

  function rangeEngine(s) {
    if (["razz27","ostfold_razz"].includes(s.game)) return root.VariantRazzRanges || (typeof require === "function" ? require("./razz-variant-ranges.js") : null);
    if (String(s.game).startsWith("omaha")) return root.OmahaRanges || (typeof require === "function" ? require("./omaha-ranges.js") : null);
    if (["stud","stud_hilo","stud_hilo_regular"].includes(s.game)) return root.StudRanges || (typeof require === "function" ? require("./stud-ranges.js") : null);
    if (s.game === "razz") return root.RazzRanges || (typeof require === "function" ? require("./razz-ranges.js") : null);
    const engine = root.PokerRanges || (typeof require === 'function' ? require('./holdem-ranges.js') : null);
    if (!engine) throw Error('Hold’em range engine is unavailable.');
    return engine;
  }

  function validate(s) { if (s && s.ranges !== undefined) rangeEngine(s).prepare(s); else normalizeScenario(s); }

  function scenarioBoards(s) {
    return rules(s.game).boardCount === 2 ? s.boards : [s.board ?? []];
  }

  function winners(scores) {
    const best = Math.max(...scores.filter(s => s !== null));
    return scores.map((s, i) => s !== null && s === best ? i : -1).filter(i => i >= 0);
  }

  // Fractional pot accounting; no odd-chip rounding or side pots.
  function settle(hands, board, game, boards = [board]) {
    const rule = rules(game);
    if (rule.boardCount === 2) {
      const boardOutcomes = boards.map(b => {
        const scores = hands.map(h => evaluate(h, b, game).high);
        const win = winners(scores);
        return {scores, winners: win, shares: scores.map((_, i) => win.includes(i) ? 1 / win.length : 0)};
      });
      const shares = hands.map((_, i) => boardOutcomes.reduce((v, b) => v + b.shares[i] / 2, 0));
      return {
        scores: hands.map(() => ({high: null, low: null})),
        highWinners: shares.map((v, i) => v > 0 ? i : -1).filter(i => i >= 0),
        lowWinners: [], highShares: shares, lowShares: hands.map(() => 0), shares,
        boards: boardOutcomes
      };
    }
    const scores = hands.map(h => evaluate(h, board, game));
    const highWinners = winners(scores.map(s => s.high));
    const lowWinners = winners(scores.map(s => s.low));
    const highShares = hands.map(() => 0), lowShares = hands.map(() => 0);
    const highPot = rule.high ? (lowWinners.length ? 0.5 : 1) : 0;
    const lowPot = lowWinners.length ? (rule.high ? 0.5 : 1) : 0;
    for (const i of highWinners) highShares[i] = highPot / highWinners.length;
    for (const i of lowWinners) lowShares[i] = lowPot / lowWinners.length;
    return {
      scores, highWinners, lowWinners, highShares, lowShares,
      shares: highShares.map((share, i) => share + lowShares[i])
    };
  }

  function showdown(s) {
    if (s && s.ranges !== undefined) rangeEngine(s).prepare(s);
    s = normalizeScenario(s);
    const boards = scenarioBoards(s);
    if ([...s.hands.flat(), ...boards.flat()].includes(null)) throw Error('Showdown requires complete hands and board.');
    return settle(s.hands, boards[0], s.game, boards);
  }

  // Mulberry32: deterministic statistical sampling, not a card-dealing RNG.
  function seeded(seed) {
    let a = seed >>> 0;
    return () => {
      a = (a + 0x6D2B79F5) >>> 0;
      let t = a;
      t = Math.imul(t ^ (t >>> 15), t | 1);
      t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  const EXACT_LIMIT = 50000;

  // Each group is an unordered set of unknown cards belonging to one player
  // or the board. Order within a group cannot affect showdown. Every grouped
  // completion represents the same number of ordered deals, so weights are equal.
  function completionCount(remaining, groups) {
    let total = 1;
    for (const group of groups) {
      let choose = 1;
      for (let k = 1; k <= group.slots.length; k++) {
        choose = choose * (remaining - k + 1) / k;
      }
      total *= Math.round(choose);
      if (total > EXACT_LIMIT) return Infinity;
      remaining -= group.slots.length;
    }
    return total;
  }

  function calculate(s, progress = () => {}) {
    if (s && s.ranges !== undefined) return rangeEngine(s).calculate(s, progress);
    s = normalizeScenario(s);
    if (rules(s.game).draw && (s.startDraw ?? 1) <= 3) return calculateDraw(s, progress);
    const random = s.seed === undefined ? Math.random : seeded(s.seed);
    const boards = scenarioBoards(s).map(b => b.slice());
    const board = boards[0];
    const hands = s.hands.map(h => h.slice());
    const known = new Set([...hands.flat(), ...boards.flat(), ...s.dead].filter(c => c !== null));
    const deck = Array.from({length: 52}, (_, i) => i).filter(c => !known.has(c));
    const groups = [...hands, ...boards].map(cards => ({
      cards, slots: cards.map((c, i) => c === null ? i : -1).filter(i => i >= 0)
    })).filter(g => g.slots.length);
    const completions = completionCount(deck.length, groups);
    const exact = s.method !== 'montecarlo' && completions <= EXACT_LIMIT;
    if (s.method === 'exact' && !exact) throw Error('Exact enumeration exceeds ' + EXACT_LIMIT + ' completions. Use auto or montecarlo.');
    const total = exact ? completions : (s.samples ?? 50000);
    const stats = hands.map(() => ({
      win: 0, tie: 0, equity: 0, square: 0, highEquity: 0, lowEquity: 0,
      highWin: 0, highTie: 0, lowWin: 0, lowTie: 0, lowQualify: 0, quarter: 0
    }));
    if (rules(s.game).boardCount === 2) {
      for (const stat of stats) {
        stat.boardEquity = [0, 0]; stat.boardWin = [0, 0]; stat.boardTie = [0, 0];
      }
    }
    let trial = 0, lowAwarded = 0;

    function record() {
      const outcome = settle(hands, board, s.game, boards);
      if (outcome.lowWinners.length) lowAwarded++;
      for (let i = 0; i < hands.length; i++) {
        const share = outcome.shares[i], stat = stats[i];
        stat.equity += share;
        stat.square += share * share;
        stat.highEquity += outcome.highShares[i];
        stat.lowEquity += outcome.lowShares[i];
        if (share === 1) stat.win++;
        else if (share > 0) stat.tie++;
        if (share === 0.25) stat.quarter++;
        if (outcome.highShares[i] > 0) stat[outcome.highWinners.length === 1 ? 'highWin' : 'highTie']++;
        if (outcome.lowShares[i] > 0) stat[outcome.lowWinners.length === 1 ? 'lowWin' : 'lowTie']++;
        if (outcome.scores[i].low !== null) stat.lowQualify++;
        if (outcome.boards) outcome.boards.forEach((b, j) => {
          stat.boardEquity[j] += b.shares[i];
          if (b.shares[i] === 1) stat.boardWin[j]++;
          else if (b.shares[i] > 0) stat.boardTie[j]++;
        });
      }
      trial++;
      if (trial % 500 === 0) progress(trial / total);
    }

    if (exact) {
      function enumerate(index, remaining) {
        if (index === groups.length) { record(); return; }
        const group = groups[index], count = group.slots.length;
        for (const indices of combinations(remaining.length, count)) {
          const chosen = new Set(indices);
          indices.forEach((deckIndex, j) => { group.cards[group.slots[j]] = remaining[deckIndex]; });
          enumerate(index + 1, remaining.filter((_, i) => !chosen.has(i)));
        }
      }
      enumerate(0, deck);
    } else {
      for (let t = 0; t < total; t++) {
        const shuffled = deck.slice();
        let position = 0;
        // Partial Fisher-Yates across every hand and board slot, no replacement.
        for (const group of groups) {
          for (const slot of group.slots) {
            const j = position + Math.floor(random() * (shuffled.length - position));
            [shuffled[position], shuffled[j]] = [shuffled[j], shuffled[position]];
            group.cards[slot] = shuffled[position++];
          }
        }
        record();
      }
    }
    progress(1);
    return {
      exact, total, lowAwarded: lowAwarded / total,
      stats: stats.map(s => {
        const out = {};
        for (const key of Object.keys(s)) if (key !== 'square') out[key] = Array.isArray(s[key]) ? s[key].map(v => v / total) : s[key] / total;
        out.scoop = out.win;
        // Normal approximation of the total pot share, including correlated halves.
        out.error = exact ? 0 : 1.96 * Math.sqrt(Math.max(0, s.square / total - out.equity ** 2) / total);
        return out;
      })
    };
  }

  function validateDrawRule(policy) {
    if (!policy || typeof policy !== 'object') throw Error('Each draw rule must be an object.');
    const strategy = policy.strategy ?? 'lowdraw';
    if (!['lowdraw', 'threshold', 'pat', 'discardAll'].includes(strategy)) throw Error('Unknown drawing strategy.');
    if (policy.maxRank !== undefined && (!Number.isInteger(policy.maxRank) || policy.maxRank < 2 || policy.maxRank > 14)) {
      throw Error('Drawing maxRank must be 2..14 (ace = 14).');
    }
  }

  const DEFAULT_DRAW_RULE = Object.freeze({strategy: 'lowdraw', maxRank: 8});

  // Return zero-based positions to retain; replacement cards occupy the same
  // positions. This is an explicit heuristic, not an equilibrium strategy.
  function chooseKeep(hand, policy = DEFAULT_DRAW_RULE) {
    validateDrawRule(policy);
    const strategy = policy.strategy ?? 'lowdraw', maxRank = policy.maxRank ?? 8;
    if (strategy === 'pat') return [0, 1, 2, 3, 4];
    if (strategy === 'discardAll') return [];
    const eligible = hand.map((c, i) => c % 13 + 2 <= maxRank ? i : -1).filter(i => i >= 0);
    let best = [], bestKey = null;
    // At most 32 subsets. Prefer more kept cards, then lower ranks and mixed
    // suits. Full five-card straight/flush hands must be broken.
    for (let mask = 0; mask < (1 << eligible.length); mask++) {
      const kept = eligible.filter((_, i) => mask & (1 << i));
      const ranks = kept.map(i => hand[i] % 13 + 2);
      if (new Set(ranks).size !== ranks.length) continue;
      if (strategy === 'lowdraw' && kept.length === 5 && Math.floor((9 * 15 ** 5 - deuceSevenFive(hand)) / 15 ** 5) !== 0) continue;
      const rankCode = ranks.sort((a, b) => b - a).reduce((v, r) => v * 15 + r, 0);
      const suitPenalty = kept.length >= 3 && kept.every(i => Math.floor(hand[i] / 13) === Math.floor(hand[kept[0]] / 13)) ? 1 : 0;
      const key = [-kept.length, rankCode, suitPenalty];
      if (bestKey === null || key[0] < bestKey[0] || (key[0] === bestKey[0] && (key[1] < bestKey[1] || (key[1] === bestKey[1] && key[2] < bestKey[2])))) {
        best = kept; bestKey = key;
      }
    }
    return best;
  }

  function drawDeal(s, random, trace = false) {
    const hands = s.hands.map(h => h.slice());
    const known = new Set([...hands.flat(), ...s.dead].filter(c => c !== null));
    let stub = Array.from({length: 52}, (_, i) => i).filter(c => !known.has(c));
    let discards = [], reshuffles = 0;
    const history = hands.map(() => new Set());
    const drawCounts = hands.map(() => [0, 0, 0]);
    function take(index) {
      const card = stub[index]; stub[index] = stub[stub.length - 1]; stub.pop(); return card;
    }
    // Unseen initial cards are dealt before any drawing strategy is applied.
    for (const hand of hands) for (let i = 0; i < 5; i++) if (hand[i] === null) {
      hand[i] = take(Math.floor(random() * stub.length));
    }
    const initialHands = trace ? hands.map(h => h.slice()) : undefined;
    const draws = trace ? [] : undefined;
    for (let round = s.startDraw ?? 1; round <= 3; round++) {
      for (let p = 0; p < hands.length; p++) {
        const kept = new Set(chooseKeep(hands[p], s.drawRules?.[p]?.[round - 1] ?? DEFAULT_DRAW_RULE));
        const slots = [0, 1, 2, 3, 4].filter(i => !kept.has(i));
        drawCounts[p][round - 1] = slots.length;
        const discarded = trace ? slots.map(i => hands[p][i]) : undefined;
        for (const i of slots) { history[p].add(hands[p][i]); discards.push(hands[p][i]); }
        // PokerStars-style reshuffle: prior discards may return to others,
        // but a player cannot redraw any specific card they discarded.
        if (stub.filter(c => !history[p].has(c)).length < slots.length) {
          stub.push(...discards); discards = []; reshuffles++;
        }
        if (stub.filter(c => !history[p].has(c)).length < slots.length) {
          throw Error('Not enough eligible cards after reshuffle. Reduce dead cards or drawing requirements.');
        }
        for (const slot of slots) {
          const eligible = stub.map((c, i) => !history[p].has(c) ? i : -1).filter(i => i >= 0);
          hands[p][slot] = take(eligible[Math.floor(random() * eligible.length)]);
        }
        if (trace) draws.push({draw: round, player: p, kept: [...kept], discarded, drawn: slots.map(i => hands[p][i]), hand: hands[p].slice()});
      }
    }
    return {hands, drawCounts, reshuffles, ...(trace ? {initialHands, draws} : {})};
  }

  function simulateDraw(s) {
    s = normalizeScenario(s);
    if (!rules(s.game).draw) throw Error('simulateDraw requires triple_draw27.');
    return drawDeal(s, s.seed === undefined ? Math.random : seeded(s.seed), true);
  }

  function calculateDraw(s, progress) {
    // Draws are sequential and depend on the cards received. Final-card
    // combination enumeration is not valid for these state-dependent policies.
    if (s.method === 'exact') throw Error('Triple Draw with pending draws uses Monte Carlo. Use startDraw: 4 for final-hand enumeration.');
    const random = s.seed === undefined ? Math.random : seeded(s.seed);
    const total = s.samples ?? 50000;
    const sums = s.hands.map(() => ({equity: 0, square: 0, win: 0, tie: 0, quarter: 0, drawCounts: [0, 0, 0]}));
    let reshuffles = 0;
    for (let trial = 0; trial < total; trial++) {
      const dealt = drawDeal(s, random), result = settle(dealt.hands, [], s.game);
      reshuffles += dealt.reshuffles;
      sums.forEach((stat, i) => {
        const share = result.shares[i];
        stat.equity += share; stat.square += share * share;
        if (share === 1) stat.win++; else if (share > 0) stat.tie++;
        if (share === 0.25) stat.quarter++;
        dealt.drawCounts[i].forEach((v, j) => { stat.drawCounts[j] += v; });
      });
      if ((trial + 1) % 500 === 0) progress((trial + 1) / total);
    }
    progress(1);
    return {exact: false, total, lowAwarded: 1, reshuffles: reshuffles / total,
      stats: sums.map(s => {
        const equity = s.equity / total, win = s.win / total, tie = s.tie / total;
        return {equity, win, tie, quarter: s.quarter / total, scoop: win, highEquity: 0, lowEquity: equity,
          highWin: 0, highTie: 0, lowWin: win, lowTie: tie, lowQualify: 1,
          drawCounts: s.drawCounts.map(v => v / total),
          error: 1.96 * Math.sqrt(Math.max(0, s.square / total - equity ** 2) / total)};
      })};
  }

  root.Poker = {GAMES, EXACT_LIMIT, five, lowFive, badugi, bestBadugi, deuceSevenFive, ostfoldRanks, rank, evaluate, showdown, calculate, validate, normalizeScenario, chooseKeep, simulateDraw};
  if (typeof module !== 'undefined') module.exports = root.Poker;
})(typeof self !== 'undefined' ? self : globalThis);
