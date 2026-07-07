// OpenEmber web UI — talks to the REST API and polls /api/status.
const $ = (id) => document.getElementById(id);
const api = async (path, body) => {
  const opt = body ? { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) }
                   : { method: path.startsWith('/api/grill/') && !path.includes('setpoint') ? 'POST' : 'GET' };
  const r = await fetch(path, opt);
  return r.json().catch(() => ({}));
};
const post = (path, body) => fetch(path, {
  method: 'POST', headers: { 'Content-Type': 'application/json' },
  body: body ? JSON.stringify(body) : undefined,
}).then(r => r.json().catch(() => ({})));

// --- grill controls ---
$('spRange').addEventListener('input', e => $('spOut').textContent = e.target.value + '°F');
$('spRange').addEventListener('change', e => post('/api/grill/setpoint', { tempF: +e.target.value }));
$('btnStart').onclick = () => post('/api/grill/start');
$('btnShutdown').onclick = () => post('/api/grill/shutdown');
$('btnClear').onclick = () => post('/api/grill/clear');
let smokeOn = false;
$('btnSmoke').onclick = () => post('/api/grill/supersmoke', { on: !smokeOn });

// --- make now ---
$('btnLoad').onclick = () => post('/api/cook/load', { id: $('recipeSelect').value });
$('btnBegin').onclick = () => post('/api/cook/begin');
$('btnStop').onclick = () => post('/api/cook/stop');
$('btnResume').onclick = () => post('/api/cook/resume');
$('btnNext').onclick = () => post('/api/cook/next');
$('btnCancel').onclick = () => confirm('Cancel this cook and shut down?') && post('/api/cook/cancel');

// --- recipe editor ---
$('recipeSelect').addEventListener('change', async () => {
  const id = $('recipeSelect').value;
  if (!id) return;
  const r = await fetch('/api/recipes?id=' + encodeURIComponent(id)).then(x => x.json());
  $('recipeJson').value = JSON.stringify(r, null, 2);
});
$('btnSaveRecipe').onclick = async () => {
  let doc; try { doc = JSON.parse($('recipeJson').value); }
  catch (e) { return alert('Invalid JSON: ' + e.message); }
  const res = await post('/api/recipes', doc);
  alert(res.ok ? 'Saved ' + res.msg : 'Error: ' + res.error);
  loadRecipes();
};
$('btnDeleteRecipe').onclick = async () => {
  const id = $('recipeSelect').value;
  if (id && confirm('Delete ' + id + '?')) { await post('/api/recipes/delete', { id }); loadRecipes(); }
};

async function loadRecipes() {
  const list = await fetch('/api/recipes').then(r => r.json());
  const sel = $('recipeSelect');
  sel.innerHTML = list.map(r => `<option value="${r.id}">${r.name} (${r.stepCount} steps)</option>`).join('');
}

const setDot = (el, on, smoke) => { el.classList.toggle('active', !!on); if (smoke) el.classList.add('smoke'); };

async function tick() {
  let s; try { s = await fetch('/api/status').then(r => r.json()); } catch { return; }
  $('fwver').textContent = s.fw || '';
  const net = s.net || {};
  const nb = $('netbadge');
  nb.textContent = net.mode + (net.ip ? ' · ' + net.ip : '');
  nb.classList.toggle('on', !!net.connected);

  const g = s.grill || {};
  $('grillTemp').textContent = g.tempF == null ? '--' : Math.round(g.tempF);
  $('setpoint').textContent = g.setpointF ?? '--';
  const gs = $('grillState'); gs.textContent = g.state; gs.className = 'pill ' + g.state;
  setDot($('indAuger'), g.augerOn);
  setDot($('indIgniter'), g.igniterOn);
  setDot($('indFan'), g.fanOn);
  setDot($('indSmoke'), g.superSmoke, true);
  smokeOn = !!g.superSmoke;
  $('btnSmoke').classList.toggle('on', smokeOn);

  const err = $('errbar');
  if (g.state === 'ERROR') { err.textContent = '⚠ ' + (g.error || 'fault'); err.classList.remove('hidden'); $('btnClear').classList.remove('hidden'); }
  else { err.classList.add('hidden'); $('btnClear').classList.add('hidden'); }

  // probes
  $('probes').innerHTML = (s.probes || []).map(p =>
    `<div class="probe ${p.connected ? '' : 'disc'}"><span>Probe ${p.index + 1}</span>` +
    `<span class="t">${p.connected ? Math.round(p.tempF) + '°F' : 'not connected'}</span></div>`).join('');

  // cook / make now
  const c = s.cook || {};
  const live = $('cookLive');
  if (c.recipe) {
    live.classList.remove('hidden');
    $('cookRecipe').textContent = c.recipe;
    const cst = $('cookState'); cst.textContent = c.state; cst.className = 'pill ' + c.state;
    $('stepIdx').textContent = (c.stepIndex ?? 0) + 1;
    $('stepCount').textContent = c.stepCount;
    $('stepName').textContent = c.stepName || '';
    $('stepSp').textContent = c.stepSetpointF;
    $('stepSmoke').classList.toggle('hidden', !c.stepSuperSmoke);
    let adv = '';
    if (c.advanceType === 'time') adv = `advances in ${fmt(c.stepRemainingS)}`;
    else if (c.advanceType === 'probe') adv = `advances when probe ${(c.probeIndex ?? 0) + 1} hits ${c.probeTargetF}°F`;
    else if (c.advanceType === 'grill') adv = `advances when grill reaches target`;
    else if (c.advanceType === 'manual') adv = `waiting — tap Next Step`;
    $('cookAdv').textContent = adv;
    $('stepProg').value = Math.round((c.stepProgress || 0) * 100);
    // dots
    $('stepDots').innerHTML = Array.from({ length: c.stepCount }, (_, i) =>
      `<i class="${i < c.stepIndex ? 'done' : i === c.stepIndex ? 'cur' : ''}"></i>`).join('');
    // button visibility by state
    const st = c.state;
    show('btnBegin', st === 'IDLE');
    show('btnStop', st === 'RUNNING' || st === 'KEEP_WARM');
    show('btnResume', st === 'PAUSED');
    show('btnNext', st === 'RUNNING' && c.advanceType === 'manual');
    show('btnCancel', st !== 'IDLE' && st !== 'COMPLETE');
  } else {
    live.classList.add('hidden');
  }
}
const show = (id, on) => $(id).classList.toggle('hidden', !on);
const fmt = (s) => { s = Math.max(0, s | 0); const h = s / 3600 | 0, m = (s % 3600) / 60 | 0, ss = s % 60;
  return (h ? h + 'h ' : '') + (m || h ? m + 'm ' : '') + ss + 's'; };

loadRecipes();
tick();
setInterval(tick, 2000);
