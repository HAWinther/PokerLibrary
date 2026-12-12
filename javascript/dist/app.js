'use strict';
const $ = id => document.getElementById(id);
const ranks = '23456789TJQKA', suits = ['♠', '♥', '♦', '♣'];
const games = Poker.GAMES;
let state = {game: 'holdem', hands: [Array(2).fill(null), Array(2).fill(null)], board: Array(5).fill(null), board2: [], dead: [], drawRules: [], startDraw: 1, badugiCards: 4, ranges: [null, null]};
let target = {type: 'hands', p: 0, i: 0}, worker = null;
let rangeEditorPlayer = null;
const studGames = ['stud','stud_hilo','stud_hilo_regular'];
const isVariantRazz = () => ['razz27','ostfold_razz'].includes(state.game);
const isStudRange = () => studGames.includes(state.game);
const isOmahaRange = () => state.game.startsWith('omaha');
const isPatternRange = () => state.game === 'razz' || isVariantRazz() || isStudRange() || isOmahaRange();
const supportsRange = () => state.game === 'holdem' || isPatternRange();
const patternRangeApi = () => isOmahaRange() ? OmahaRanges : isVariantRazz() ? VariantRazzRanges : isStudRange() ? StudRanges : RazzRanges;
const rule = () => state.game === 'badugi' ? {...games.badugi, handSize: state.badugiCards ?? 4} : games[state.game];
const freshPolicies = () => Array.from({length: 3}, () => ({strategy: 'lowdraw', maxRank: 8}));
const pct = value => (value * 100).toFixed(2) + '%';
function arr() { return target.type === 'hands' ? state.hands[target.p] : state[target.type]; }
function stop() {
  if (worker) worker.terminate();
  worker = null; $('run').disabled = false; $('cancel').hidden = true; $('progress').hidden = true;
}
function changed() {
  stop(); $('results').innerHTML = '<p>Scenario changed. Calculate to update results.</p>';
  $('status').textContent = 'Ready when you are.'; render();
}
function card(c, t, label) {
  const b = document.createElement('button');
  b.className = 'card' + (c !== null ? ' filled' + ([1, 2].includes(Math.floor(c / 13)) ? ' red' : '') : '') +
    (JSON.stringify(t) === JSON.stringify(target) ? ' selected' : '');
  b.innerHTML = c === null ? '?<small>random</small>' : ranks[c % 13] + '<span>' + suits[Math.floor(c / 13)] + '</span>';
  b.setAttribute('aria-label', label + ': ' + (c === null ? 'unknown' : ranks[c % 13] + suits[Math.floor(c / 13)]));
  b.onclick = () => { target = t; render(); $('target').scrollIntoView({block: 'nearest', behavior: 'smooth'}); };
  return b;
}
function drawingControls(p) {
  const block = document.createElement('div'); block.className = 'draw-rules';
  state.drawRules[p] ??= freshPolicies();
  state.drawRules[p].forEach((policy, j) => {
    const row = document.createElement('div'); row.className = 'draw-rule';
    const label = document.createElement('label'); label.textContent = 'Before draw ' + (j + 1);
    const select = document.createElement('select');
    select.setAttribute('aria-label', 'Player ' + (p + 1) + ' strategy before draw ' + (j + 1));
    for (const [value, text] of [['lowdraw', 'Unpaired low draw'], ['threshold', 'Keep ranks ≤ x'], ['pat', 'Stand pat'], ['discardAll', 'Discard all']]) {
      const option = document.createElement('option'); option.value = value; option.textContent = text; select.append(option);
    }
    select.value = policy.strategy; select.disabled = j + 1 < state.startDraw;
    select.onchange = () => { policy.strategy = select.value; changed(); };
    const threshold = document.createElement('select');
    threshold.setAttribute('aria-label', 'Player ' + (p + 1) + ' maximum kept rank before draw ' + (j + 1));
    for (let n = 2; n <= 14; n++) {
      const option = document.createElement('option'); option.value = n; option.textContent = 'x = ' + (n <= 10 ? n : ranks[n - 2]); threshold.append(option);
    }
    threshold.value = policy.maxRank;
    threshold.disabled = select.disabled || ['pat', 'discardAll'].includes(policy.strategy);
    threshold.onchange = () => { policy.maxRank = Number(threshold.value); changed(); };
    row.append(label, select, threshold); block.append(row);
  });
  return block;
}
function render() {
  const r = rule(); $('game').value = state.game;
  $('communityPanel').hidden = !r.boardSize;
  $('board2Wrap').hidden = r.boardCount !== 2;
  $('board1Label').textContent = r.boardCount === 2 ? 'Board 1' : '';
  $('board1Label').hidden = r.boardCount !== 2;
  $('board').replaceChildren(...state.board.map((c, i) => card(c, {type: 'board', i}, 'Board 1 card ' + (i + 1))));
  $('board2').replaceChildren(...state.board2.map((c, i) => card(c, {type: 'board2', i}, 'Board 2 card ' + (i + 1))));
  $('badugiControls').hidden = !r.badugi; $('badugiCards').value = state.badugiCards ?? 4;
  $('rule').textContent = r.badugi ? 'Badugi showdown · Choose the best 1–4 cards from '+r.handSize+' cards, with different suits and ranks. Aces low; more playable cards win first, then compare ranks from highest down.' : r.draw ? '2–7 Triple Draw · Aces high; straights and flushes count against low. Set each player’s keep rules below.' :
    r.boardCount === 2 ? r.handSize + '-card Omaha · Exactly 2 hole cards + 3 cards from each board. Each board awards half the pot.' :
    r.boardSize && r.handSize >= 4 ? r.name + ' · Exactly 2 hole cards + 3 community cards.' :
    !r.boardSize ? r.name + (r.clubShift ? ' · Each club in all 7 cards lowers every rank by 1; A wraps to K. Then choose the best 5.' : r.lowball === '27' ? ' · Best 5 of 7; aces high, straights and flushes count against low.' : r.high && r.low && r.lowQualifier === null ? ' · Best high and ace-to-five low; no eight-or-better requirement.' : ' · Best 5 of 7 cards. Unknown slots are dealt from the remaining deck.') : 'Texas Hold’em · Best 5 cards from your hand and the board.';
  $('handHelp').textContent = 'Set any 0–' + r.handSize + ' cards per player. Every ? is a random card, dealt without replacement. You can compare one known card against another.';
  $('drawControls').hidden = !r.draw; $('startDraw').value = state.startDraw;
  $('count').textContent = state.hands.length + '/6'; $('add').disabled = state.hands.length >= 6;
  $('hands').innerHTML = '';
  state.hands.forEach((h, p) => {
    const row = document.createElement('div'); row.className = 'hand';
    row.innerHTML = '<div class="line"><div class="player"><span class="badge">' + (p + 1) + '</span><span>Player ' + (p + 1) + '</span></div><div><button class="clear-hand remove" aria-label="Clear player ' + (p + 1) + ' hand">Clear hand</button><button class="remove-player remove" aria-label="Remove player ' + (p + 1) + '">×</button></div></div><p class="hint hand-summary">' + h.filter(c => c !== null).length + ' set · ' + h.filter(c => c === null).length + ' random</p><div class="cards"></div>';
    if (supportsRange()) row.append(handModeControls(p));
    if (state.game === 'holdem' && state.ranges[p] !== null) {
      const weights = PokerRanges.parse(state.ranges[p]);
      row.querySelector('.hand-summary').textContent = PokerRanges.percentage(weights).toFixed(2) + '% range · ' + rangeAvailable(weights).count + ' unblocked combos';
      row.querySelector('.cards').hidden = true;
    } else { if (isPatternRange() && state.ranges[p] !== null) row.querySelector('.hand-summary').textContent += ' · Range: ' + state.ranges[p]; row.querySelector('.cards').append(...h.map((c, i) => card(c, {type: 'hands', p, i}, 'Player ' + (p + 1) + ' card ' + (i + 1)))); }
    const clear = row.querySelector('.clear-hand');
    clear.onclick = () => { state.hands[p].fill(null); state.ranges[p] = null; if (rangeEditorPlayer === p) rangeEditorPlayer = null; target = {type: 'hands', p, i: 0}; changed(); };
    const remove = row.querySelector('.remove-player'); remove.disabled = state.hands.length <= 2;
    remove.onclick = () => { state.hands.splice(p, 1); state.drawRules.splice(p, 1); state.ranges.splice(p, 1); rangeEditorPlayer = null; target = {type: 'hands', p: 0, i: 0}; changed(); };
    if (r.draw) row.append(drawingControls(p));
    $('hands').append(row);
  });
  renderRangeEditor();
  $('dead').replaceChildren(...state.dead.map((c, i) => card(c, {type: 'dead', i}, 'Dead card ' + (i + 1))));
  if (!state.dead.length) $('dead').innerHTML = '<span class="empty">No dead cards</span>';
  $('target').textContent = target.type === 'hands' ? 'Player ' + (target.p + 1) + ' · Card ' + (target.i + 1) :
    target.type === 'board' ? 'Board 1 · Card ' + (target.i + 1) : target.type === 'board2' ? 'Board 2 · Card ' + (target.i + 1) : 'Dead card ' + (target.i + 1);
  $('unknown').textContent = target.type === 'dead' ? 'Remove dead card' : 'Set unknown';
  const used = [...state.hands.flat(), ...state.board, ...state.board2, ...state.dead];
  $('deck').innerHTML = '';
  for (let s = 0; s < 4; s++) for (let i = 12; i >= 0; i--) {
    const c = s * 13 + i, b = document.createElement('button');
    b.textContent = ranks[i] + suits[s]; b.className = [1, 2].includes(s) ? 'red' : '';
    b.disabled = used.includes(c); b.setAttribute('aria-label', ranks[i] + suits[s]);
    b.onclick = () => {
      arr()[target.i] = c;
      if (target.type === 'dead') target = {type: 'dead', i: state.dead.length};
      else if (target.i < arr().length - 1) target = {...target, i: target.i + 1};
      changed();
    };
    $('deck').append(b);
  }
}
function rangeAvailable(weights) {
  const blocked = new Set([...state.board, ...state.dead, ...state.hands.flat()].filter(c => c !== null));
  let count = 0, mass = 0;
  for (const c of PokerRanges.COMBOS) if (weights[c.id] > 0 && !blocked.has(c.a) && !blocked.has(c.b)) { count++; mass += weights[c.id]; }
  return {count, mass};
}
function handModeControls(p) {
  const controls = document.createElement('div'); controls.className = 'hand-modes';
  for (const [mode, text] of [['cards', 'Cards'], ['range', 'Range / edit']]) {
    const b = document.createElement('button'); b.textContent = text;
    b.setAttribute('aria-label', 'Player ' + (p + 1) + ' ' + (mode === 'cards' ? 'specific cards' : 'range editor'));
    b.setAttribute('aria-pressed', mode === 'range' ? state.ranges[p] !== null : state.ranges[p] === null);
    b.onclick = () => {
      if (mode === 'cards') { state.ranges[p] = null; if (rangeEditorPlayer === p) rangeEditorPlayer = null; }
      else { state.ranges[p] ??= '*'; if(state.game==='holdem') state.hands[p].fill(null); rangeEditorPlayer = p; }
      changed(); if (mode === 'range') $('rangePanel').scrollIntoView({block: 'nearest', behavior: 'smooth'});
    }; controls.append(b);
  }
  return controls;
}
function renderRangeEditor() {
  $('rangePanel').hidden = !supportsRange() || rangeEditorPlayer === null;
  if ($('rangePanel').hidden) return;
  $('variantRazzHelp').hidden = !isVariantRazz();
  $('omahaRangeHelp').hidden = !isOmahaRange();
  $('studRangeHelp').hidden = !isStudRange();
  $('startingOrderHelp').textContent = isStudRange() ? 'Stored game-specific ranking of three-card starting hands, including suit structure, by estimated heads-up pot share vs random (3,000 deals per class). Separate orders for Stud High, Stud/8 and no-qualifier Stud Hi-Lo. This is our approximate ordering, not ProPokerTools’ or GTO. Boundary weights match the requested percentage of 22,100 combos before blockers. Slots 1–3 are the starting hand.' : 'Stored Razz ranking of three-card starting hands by estimated heads-up equity vs random (5,000 deals per rank class). Our approximate ordering, not ProPokerTools’ or GTO. Boundary weights match the requested percentage of 22,100 combos before blockers. Slots 1–3 are the starting hand.';
  if(isOmahaRange()){const info=OmahaRanges.info(100,state.game);$('startingOrderHelp').textContent=info.model?'Approximate model-based ordering: structural strength model trained on Korttimestari equity data and extrapolated to this card count. Percentiles are calibrated on 250,000 seeded random starting hands; coverage is approximate. This is NOT a computed equity table, ProPokerTools order, or GTO strategy.':'Stored heads-up equity order from Korttimestari (CC BY 4.0); all starting suit classes, with fractional boundary weights for exact pre-blocker percentage. High and Hi-Lo have different orders. This is not ProPokerTools or GTO.';}
  if(isVariantRazz()) $('startingOrderHelp').textContent='Stored approximate three-card starting-hand order by heads-up equity vs random (1,000 seeded completions per class), using this variant’s full seven-card scoring. 2–7 includes suit structure; Østfold preserves clubs and counts clubs in all seven final cards. Fractional boundary weights match the pre-blocker percentage. Close classes may be misordered; this is not PPT or GTO.';
  $('razzPercentControls').hidden = !isPatternRange();
  $('holdemRangeControls').hidden = isPatternRange(); $('holdemNotationHelp').hidden = isPatternRange(); $('rangeSyntax').placeholder = isPatternRange() ? (isOmahaRange() ? '10% or AA:$ds' : isStudRange() ? '10% or AA*,KK*' : '10% or (8-8-5)KQ') : 'QQ+, AJs+, KQo, 76s'; $('razzRangeHelp').hidden = state.game !== 'razz';
  if(isPatternRange()){ const parsed=patternRangeApi().parse(state.ranges[rangeEditorPlayer]??'*',state.game); if(parsed.percent!==undefined) $('razzPercent').value=parsed.percent; $('razzPercentSummary').textContent=parsed.percent===undefined?(isOmahaRange()?'Patterns match anywhere in the hand; percentages rank the full starting hand.':'Percentages rank the starting three cards; patterns constrain dealt slots.'):parsed.percent+'% · '+(isOmahaRange()?OmahaRanges.info(parsed.percent,state.game):patternRangeApi().percentageInfo(parsed.percent,state.game)).weightedCombos.toFixed(2)+' weighted starting combos before blockers.'; if(isOmahaRange()&&parsed.percent!==undefined&&OmahaRanges.info(parsed.percent,state.game).model) $('razzPercentSummary').textContent=parsed.percent+'% target · approximate model-based coverage before blockers.'; $('rangeTitle').textContent='Player '+(rangeEditorPlayer+1)+' · '+rule().name+' range'; $('rangeSyntax').value=state.ranges[rangeEditorPlayer]??'*'; $('rangeSummary').textContent='Known cards stay fixed in their dealt slots; the range constrains those same slots.'; $('rangeError').textContent=''; return; }
  const weights = PokerRanges.parse(state.ranges[rangeEditorPlayer] ?? '*'), available = rangeAvailable(weights);
  $('rangeTitle').textContent = 'Player ' + (rangeEditorPlayer + 1) + ' · Hold’em range';
  $('rangeSyntax').value = PokerRanges.serialize(weights);
  const value = PokerRanges.percentage(weights);
  $('rangePercent').value = Number(value.toFixed(4)); $('rangeSlider').value = value;
  $('rangeSummary').textContent = value.toFixed(2) + '% of 1,326 starting combos · ' + available.count + ' unblocked combos (' + available.mass.toFixed(2) + ' weighted).';
  $('rangeError').textContent = '';
  $('rangeGrid').innerHTML = '';
  for (const name of PokerRanges.CLASSES) {
    const b = document.createElement('button'), weight = PokerRanges.classWeight(weights, name);
    b.textContent = name; b.className = 'range-cell ' + (name.endsWith('s') ? 'suited' : name.endsWith('o') ? 'offsuit' : 'pair');
    b.classList.toggle('chosen', weight > 0); b.classList.toggle('mixed', weight > 0 && weight < 1);
    b.style.setProperty('--weight', (weight * 100) + '%');
    b.setAttribute('aria-label', name + ': ' + (weight * 100).toFixed(1) + '% selected'); b.setAttribute('aria-pressed', weight > 0);
    b.title = name + ' · ' + PokerRanges.BY_CLASS[name].length + ' combos · ' + (weight * 100).toFixed(1) + '% weight';
    b.onclick = () => { PokerRanges.setClass(weights, name, weight > 0 ? 0 : 1); commitRange(weights); }; $('rangeGrid').append(b);
  }
}
function commitRange(weights) {
  state.ranges[rangeEditorPlayer] = PokerRanges.serialize(weights); state.hands[rangeEditorPlayer].fill(null); changed();
}
$('razzApplyPercent').onclick = () => {try {const value=Number($('razzPercent').value); if(isOmahaRange())OmahaRanges.percentile(value,state.game);else patternRangeApi().fromPercent(value,state.game);state.ranges[rangeEditorPlayer]=value+'%';changed();}catch(e){$('rangeError').textContent=e.message;}};
$('badugiCards').onchange = () => {state.badugiCards=Number($('badugiCards').value);state.hands=state.hands.map(h=>[...h.slice(0,state.badugiCards),...Array(Math.max(0,state.badugiCards-h.length)).fill(null)]);target={type:'hands',p:0,i:0};changed();};
$('rangeClose').onclick = () => { rangeEditorPlayer = null; render(); };
$('rangeApplySyntax').onclick = () => { try { if(isPatternRange()){ patternRangeApi().parse($('rangeSyntax').value,state.game); state.ranges[rangeEditorPlayer]=$('rangeSyntax').value.trim(); changed(); } else commitRange(PokerRanges.parse($('rangeSyntax').value)); } catch (e) { $('rangeError').textContent = e.message; } };
$('rangeApplyPercent').onclick = () => { try { commitRange(PokerRanges.fromPercent(Number($('rangePercent').value))); } catch (e) { $('rangeError').textContent = e.message; } };
$('rangeSlider').oninput = () => { $('rangePercent').value = $('rangeSlider').value; };
$('rangeSlider').onchange = () => { commitRange(PokerRanges.fromPercent(Number($('rangeSlider').value))); };
$('rangeAll').onclick = () => { if(isPatternRange()){state.ranges[rangeEditorPlayer]='*';changed();}else commitRange(PokerRanges.parse('*')); };
$('rangeClear').onclick = () => {if(isPatternRange()){state.ranges[rangeEditorPlayer]=null;rangeEditorPlayer=null;changed();}else commitRange(PokerRanges.empty());};
for (const [id, game] of Object.entries(games)) {
  const option = document.createElement('option'); option.value = id; option.textContent = game.name; $('game').append(option);
}
$('game').onchange = () => {
  state.game = $('game').value;
  state.ranges = state.hands.map(() => null); rangeEditorPlayer = null;
  state.hands = state.hands.map(() => Array(rule().handSize).fill(null));
  state.board = Array(rule().boardSize).fill(null); state.board2 = rule().boardCount === 2 ? Array(5).fill(null) : [];
  state.drawRules = state.hands.map(() => freshPolicies()); state.startDraw = 1;
  target = {type: 'hands', p: 0, i: 0}; changed();
};
$('add').onclick = () => {
  state.hands.push(Array(rule().handSize).fill(null)); state.drawRules.push(freshPolicies()); state.ranges.push(null);
  target = {type: 'hands', p: state.hands.length - 1, i: 0}; changed();
};
$('clearBoard').onclick = () => { state.board.fill(null); state.board2.fill(null); changed(); };
$('addDead').onclick = () => { target = {type: 'dead', i: state.dead.length}; render(); $('target').scrollIntoView({block: 'nearest', behavior: 'smooth'}); };
$('unknown').onclick = () => {
  if (target.type === 'dead') { state.dead.splice(target.i, 1); target = {type: 'dead', i: state.dead.length}; }
  else arr()[target.i] = null;
  changed();
};
$('startDraw').onchange = () => { state.startDraw = Number($('startDraw').value); changed(); };
$('reset').onclick = () => {
  state.hands = Array.from({length: 2}, () => Array(rule().handSize).fill(null));
  state.ranges = [null, null]; rangeEditorPlayer = null;
  state.board.fill(null); state.board2.fill(null); state.dead = []; state.startDraw = 1;
  state.drawRules = state.hands.map(() => freshPolicies()); target = {type: 'hands', p: 0, i: 0}; changed();
};
$('example').onclick = () => {
  const parse = text => text.split(' ').map(c => c === '?' ? null : 'shdc'.indexOf(c[1]) * 13 + '23456789TJQKA'.indexOf(c[0]));
  state.ranges = [null, null]; rangeEditorPlayer = null;
  const r = rule(); state.board = []; state.board2 = []; state.dead = []; state.startDraw = 1;
  if(r.badugi){state.hands=['As 2h 3d 4c','Ah 2d 3c 5s'].map(parse).map(h=>[...h,...Array(r.handSize-4).fill(null)]);
  } else if (r.draw) {
    state.hands = ['2s 3h 4d 7c Kh', '2h 3d 5c 8s Qh'].map(parse);
  } else if (r.boardCount === 2) {
    const extra = r.handSize === 4 ? '' : r.handSize === 5 ? ' 8c' : ' 8c 9c';
    state.hands = [('As Ah 4s 5h' + extra), ('Ks Kh 4h 5s' + (r.handSize === 4 ? '' : r.handSize === 5 ? ' 8d' : ' 8d 9d'))].map(parse);
    state.board = parse('2c 3d 7h Js Qd'); state.board2 = parse('Kc 6d 8h Ts Qc');
  } else if (state.game === 'razz') {
    state.hands = ['2s ? ? ? ? ? ?', '9h ? ? ? ? ? ?'].map(parse);
  } else if (r.handSize === 7) {
    state.hands = (r.lowball === '27' ? ['2s 3h 4d 5c 7s Kh Qd', '2h 3d 4c 5s 8h Kd Qc'] : !r.high ? ['As 2s 3s 4s 5s Kh Qd', 'Ah 2h 3h 4h 6h Kd Qc'] :
      ['As Ks Qs Js Ts 2h 3d', 'Ah Ad Ac Kh Kd 4c 5c']).map(parse);
  } else if (r.low) {
    const extra1 = r.handSize === 4 ? '' : r.handSize === 5 ? ' 9c' : ' 9c Tc';
    const extra2 = r.handSize === 4 ? '' : r.handSize === 5 ? ' 9d' : ' 9d Td';
    state.hands = [('As 2s Kh Kd' + extra1), ('Ah 2h Qs Jd' + extra2)].map(parse); state.board = parse('3c 4d 8h Ks Kc');
  } else {
    state.hands = r.handSize >= 4 ? [[12, 25, 10, 23, 39, 40].slice(0, r.handSize), [11, 24, 9, 22, 41, 42].slice(0, r.handSize)] : [[12, 25], [11, 24]];
    state.board = [0, 18, 33, null, null];
  }
  state.drawRules = state.hands.map(() => freshPolicies()); target = {type: 'hands', p: 0, i: 0}; changed();
};
function scenario() {
  const s = {game: state.game, hands: state.hands, dead: state.dead, samples: Number($('samples').value)};
  if (rule().boardCount === 2) s.boards = [state.board, state.board2]; else s.board = state.board;
  if (supportsRange() && state.ranges.some(r => r !== null)) s.ranges = state.ranges.slice();
  if (rule().badugi) s.handSize=rule().handSize;
  if (rule().draw) { s.drawRules = state.drawRules; s.startDraw = state.startDraw; }
  return s;
}
$('cancel').onclick = () => { stop(); $('status').textContent = 'Calculation cancelled.'; };
$('run').onclick = () => {
  stop(); const s = scenario();
  try { Poker.validate(s); } catch (e) { $('status').textContent = e.message; return; }
  $('run').disabled = true; $('cancel').hidden = false; $('progress').hidden = false; $('progress').value = 0;
  $('status').textContent = 'Evaluating possible deals…'; worker = new Worker('worker.js?v=badugi-1');
  worker.onerror = () => { stop(); $('status').textContent = 'Calculation failed. Please try again.'; };
  worker.onmessage = e => {
    if ('progress' in e.data) { $('progress').value = e.data.progress; $('status').textContent = 'Evaluating… ' + Math.round(e.data.progress * 100) + '%'; return; }
    stop();
    if (e.data.error) { $('status').textContent = e.data.error; return; }
    const {exact, total, stats} = e.data.result;
    $('status').textContent = (exact ? 'Exact · ' : 'Monte Carlo · ') + total.toLocaleString() + ' deals';
    $('results').innerHTML = stats.map((p, i) => {
      let detail;
      if (rule().boardCount === 2) detail = '<div class="metrics"><span>Board 1 ' + pct(p.boardEquity[0]) + '</span><span>Board 2 ' + pct(p.boardEquity[1]) + '</span></div><p class="hint">Scoop ' + pct(p.scoop) + ' · Board percentages are shares of each half.</p>';
      else if (rule().high && rule().low) detail = '<div class="metrics"><span>High ' + pct(p.highEquity) + '</span><span>Low ' + pct(p.lowEquity) + '</span></div><p class="hint">Scoop ' + pct(p.scoop) + ' · Qualify low ' + pct(p.lowQualify) + '</p>';
      else detail = '<div class="metrics"><span>Win ' + pct(p.win) + '</span><span>Tie ' + pct(p.tie) + '</span></div>';
      if (e.data.result.availableCombos) detail += '<p class="hint">' + e.data.result.availableCombos[i] + ' available hand combos</p>';
      if (rule().draw && p.drawCounts) detail += '<p class="hint">Mean cards drawn: ' + p.drawCounts.map(n => n.toFixed(2)).join(' / ') + '</p>';
      return '<div class="result"><div class="line"><strong>Player ' + (i + 1) + '</strong><span class="equity">' + pct(p.equity) + '</span></div><div class="bar"><span style="width:' + p.equity * 100 + '%"></span></div>' + detail +
        (!exact ? '<p class="hint">Approx. 95% margin: ±' + (p.error * 100).toFixed(2) + ' percentage points</p>' : '') + '</div>';
    }).join('');
  };
  worker.postMessage(s);
};
render();
