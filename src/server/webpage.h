#pragma once

// The page the phone sees. Served by HttpServer for GET /
// Style: cream paper, black ink, thick pixel-like borders (from the Da Drop design).
inline constexpr const char *kWebPage = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Da Drop</title>
<style>
  :root{--bg:#f5eee5;--panel:#fbf7ef;--ink:#1d1815;--muted:#6f655b;--ok:#2e9e5b;--bad:#c0392b;--dash:#cfc5b3}
  *{box-sizing:border-box}
  html{color-scheme:light}
  body{margin:0;background:var(--bg);color:var(--ink);font-family:"Courier New",ui-monospace,Menlo,Consolas,monospace;font-weight:700;-webkit-text-size-adjust:100%}
  img.px{image-rendering:pixelated}
  main{max-width:560px;margin:0 auto;padding:14px 16px 44px}

  .top{display:flex;align-items:center;justify-content:space-between;gap:8px;padding:4px 2px 10px;border-bottom:3px solid var(--ink)}
  .brand{font-size:18px}
  .pill{display:flex;align-items:center;gap:8px;border:2px solid var(--ink);border-radius:999px;padding:4px 10px;font-size:12px;background:var(--panel);min-width:0}
  .pill span#connText{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:46vw}
  .dot{width:10px;height:10px;border-radius:50%;background:var(--ok);flex-shrink:0}
  .pill.off .dot{background:var(--bad)}

  .hero{position:relative;text-align:center;padding:14px 0 0}
  .hero .logo{width:min(80%,340px);height:auto;display:block;margin:0 auto}
  .hero .cat{position:absolute;right:18px;bottom:-30px;width:78px;height:auto;z-index:2}

  .frame{position:relative;background:var(--panel);border:3px solid var(--ink);border-radius:16px;box-shadow:0 0 0 4px var(--bg),0 0 0 7px var(--ink);padding:16px;margin:34px 8px 26px}
  .tagline{display:flex;justify-content:space-between;align-items:center;gap:10px;font-size:13px;padding-bottom:10px;border-bottom:2px dashed var(--ink);margin-bottom:14px}
  .bars{flex-shrink:0}

  .drop{border:2px dashed var(--ink);border-radius:12px;padding:20px 12px;text-align:center}
  .drop.over{background:#ece3d2}
  .drop img{width:84px;height:auto}
  .drop h3{margin:8px 0 2px;font-size:17px}
  .drop .or{color:var(--muted);margin:4px 0 10px;font-weight:400}

  .btn{display:inline-flex;align-items:center;gap:8px;background:var(--ink);color:var(--bg);border:0;border-radius:10px;padding:12px 20px;font:inherit;font-size:16px;cursor:pointer;box-shadow:0 0 0 3px var(--panel),0 0 0 5px var(--ink)}
  .btn.small{padding:6px 10px;font-size:12px;box-shadow:none;border-radius:8px;text-decoration:none}
  .btn.ghost{background:transparent;color:var(--ink);border:2px solid var(--ink)}
  input[type=file]{display:none}

  .bar{height:14px;border:2px solid var(--ink);border-radius:6px;margin-top:14px;display:none;overflow:hidden;background:var(--panel)}
  .bar div{height:100%;width:0;background:var(--ink)}
  .msg{margin-top:10px;color:var(--muted);font-size:13px;min-height:18px;word-break:break-word;font-weight:400}

  .box{background:var(--panel);border:3px solid var(--ink);border-radius:14px;padding:14px;margin:0 8px 22px}
  .box h2{display:flex;align-items:center;justify-content:space-between;gap:8px;font-size:15px;margin:0 0 10px}
  textarea{width:100%;min-height:84px;border:2px solid var(--ink);border-radius:10px;padding:10px;font:inherit;font-weight:400;font-size:15px;background:var(--bg);color:var(--ink);resize:vertical}

  .list{max-height:300px;overflow-y:auto;border:2px solid var(--ink);border-radius:10px;background:var(--bg);-webkit-overflow-scrolling:touch}
  .list::-webkit-scrollbar{width:10px}
  .list::-webkit-scrollbar-thumb{background:var(--ink);border-radius:4px;border:2px solid var(--bg)}
  .row{display:flex;align-items:center;gap:8px;padding:8px 10px;border-bottom:2px dashed var(--dash)}
  .row:last-child{border-bottom:0}
  .row.selected{background:#e9e0cf}
  .ico{width:28px;height:28px;flex-shrink:0}
  .info{flex:1;min-width:0}
  .name{font-size:13px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
  .meta{font-size:11px;color:var(--muted);font-weight:400}
  .txt{font-size:13px;white-space:pre-wrap;word-break:break-word;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden;cursor:pointer}
  .txt.open{display:block}
  .acts{display:flex;gap:6px;flex-shrink:0}
  .empty{padding:14px;color:var(--muted);font-size:13px;font-weight:400}

  /* Preview modal swipe navigation */
  .mbody{position:relative;flex:1;min-height:0;display:flex;align-items:center;justify-content:center;overflow:hidden}
  .mbody img,.mbody video,.mbody iframe{max-width:100%;max-height:100%}
  .nav-btn{position:absolute;top:50%;transform:translateY(-50%);width:48px;height:48px;border:2px solid #f5eee5;background:rgba(29,24,21,.7);color:#f5eee5;border-radius:50%;font-size:24px;cursor:pointer;display:flex;align-items:center;justify-content:center;z-index:10}
  .nav-btn:hover{background:rgba(29,24,21,.9)}
  .nav-btn.prev{left:12px}
  .nav-btn.next{right:12px}
  .nav-btn:disabled{opacity:0.3;cursor:not-allowed}
  .counter{position:absolute;bottom:16px;left:50%;transform:translateX(-50%);color:#f5eee5;font-size:12px;background:rgba(29,24,21,.7);padding:4px 10px;border-radius:999px;border:2px solid #f5eee5}
  @media (max-width: 600px) {
    .nav-btn{width:40px;height:40px;font-size:20px}
    .nav-btn.prev{left:8px}
    .nav-btn.next{right:8px}
  }

  .feats{display:grid;grid-template-columns:repeat(3,1fr);margin:10px 8px 0;text-align:center}
  .feat{padding:6px}
  .feat+.feat{border-left:2px solid var(--ink)}
  .feat img{height:42px;width:auto}
  .feat b{display:block;font-size:13px;margin-top:6px}
  .feat span{font-size:11px;color:var(--muted);font-weight:400}

  .modal{position:fixed;inset:0;background:rgba(20,16,14,.9);display:none;flex-direction:column;z-index:50;padding:12px}
  .modal.show{display:flex}
  .mbar{display:flex;justify-content:space-between;align-items:center;gap:8px;color:#f5eee5;padding:2px 2px 10px}
  .mname{font-size:13px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
  .mbody{flex:1;min-height:0;display:flex;align-items:center;justify-content:center}
  .mbody img,.mbody video{max-width:100%;max-height:100%}
  .mbody iframe{width:100%;height:100%;border:0;background:#fff}
  .mbar .btn.small{background:#f5eee5;color:var(--ink)}
</style>
</head>
<body>
<main>
  <div class="top">
    <span class="brand">&#22823; Drop</span>
    <div class="pill" id="conn"><span class="dot"></span><span id="connText">Connecting...</span></div>
  </div>

  <div class="hero">
    <img class="px logo" src="/assets/logo.png" alt="Da Drop">
    <img class="px cat" src="/assets/cat.png" alt="">
  </div>

  <div class="frame">
    <div class="tagline">
      <span>Send text and files to your laptop. No internet needed.</span>
      <svg class="bars" width="30" height="24" viewBox="0 0 15 12" shape-rendering="crispEdges" fill="#1d1815"><rect x="0" y="8" width="3" height="4"/><rect x="4" y="5" width="3" height="7"/><rect x="8" y="2" width="3" height="10"/><rect x="12" y="0" width="3" height="12"/></svg>
    </div>
    <div class="drop" id="drop">
      <img class="px" src="/assets/upload.png" alt="">
      <h3 id="dropTitle">Drag and drop here</h3>
      <div class="or">or</div>
      <label class="btn" for="picker">&#8679; Choose files</label>
      <input id="picker" type="file" multiple>
      <div class="bar" id="bar"><div id="fill"></div></div>
      <div class="msg" id="fileMsg"></div>
      <button class="btn small ghost" id="cancelUpload" onclick="cancelUpload()" style="display:none;margin-top:8px">Cancel</button>
    </div>
  </div>

  <div class="box">
    <h2>Send text to laptop</h2>
    <textarea id="text" placeholder="Type or paste something..."></textarea>
    <div style="margin-top:10px"><button class="btn small" onclick="sendText()">Send text</button></div>
    <div class="msg" id="textMsg"></div>
  </div>

  <div class="box">
    <h2><span>From laptop <span id="count"></span></span><button class="btn small ghost" id="clearAll">Clear all</button></h2>
    <div class="list" id="shared"><div class="empty">Nothing shared yet.</div></div>
  </div>

  <!-- Bulk action bar (phone) -->
  <div class="box" id="bulkBar" style="display:none;margin:0 8px 22px;padding:12px">
    <div style="display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap">
      <span id="bulkCount" style="font-size:12px;color:#1d1815"></span>
      <div style="display:flex;gap:6px;flex-wrap:wrap">
        <button class="btn small ghost" id="bulkPreview" onclick="bulkPreview()">Preview</button>
        <button class="btn small" id="bulkDownload" onclick="bulkDownload()">Download</button>
        <button class="btn small ghost" id="bulkClear" onclick="clearSelection()">Clear selection</button>
      </div>
    </div>
  </div>

  <div class="feats">
    <div class="feat"><img class="px" src="/assets/bolt.png" alt=""><b>Fast Transfer</b><span>Share in seconds.</span></div>
    <div class="feat"><img class="px" src="/assets/nowifi.png" alt=""><b>Offline Ready</b><span>No internet needed.</span></div>
    <div class="feat"><img class="px" src="/assets/shield.png" alt=""><b>Local Only</b><span>Your files, your device.</span></div>
  </div>
</main>

<div class="modal" id="modal">
  <div class="mbar">
    <span class="mname" id="mname"></span>
    <span style="display:flex;gap:8px;flex-shrink:0">
      <a class="btn small" id="msave" href="#">Save</a>
      <button class="btn small" onclick="closePreview()">Close</button>
    </span>
  </div>
  <div class="mbody" id="mbody"></div>
  <button class="nav-btn prev" id="navPrev" onclick="navigatePreview(-1)" aria-label="Previous">&#9664;</button>
  <button class="nav-btn next" id="navNext" onclick="navigatePreview(1)" aria-label="Next">&#9654;</button>
  <div class="counter" id="previewCounter"></div>
</div>

<script>
const $ = id => document.getElementById(id);
const isTouch = window.matchMedia('(hover: none)').matches;
$('dropTitle').textContent = isTouch ? 'Tap below to pick files' : 'Drag and drop here';

/* ---------- send to laptop ---------- */
function sendText() {
  const t = $('text').value;
  if (!t.trim()) { $('textMsg').textContent = 'Type something first.'; return; }
  fetch('/text', { method: 'POST', headers: { 'Content-Type': 'text/plain; charset=utf-8' }, body: t })
    .then(r => { if (!r.ok) throw 0; $('text').value = ''; $('textMsg').textContent = 'Sent to laptop.'; })
    .catch(() => { $('textMsg').textContent = 'Could not send. Check the connection.'; });
}

let currentUploadXhr = null;
let currentUploadFile = null;

function uploadOne(file) {
  return new Promise(resolve => {
    const x = new XMLHttpRequest();
    currentUploadXhr = x;
    currentUploadFile = file;
    x.open('POST', '/upload?name=' + encodeURIComponent(file.name));
    x.upload.onprogress = e => {
      if (e.lengthComputable) $('fill').style.width = (e.loaded / e.total * 100) + '%';
    };
    x.onload = () => {
      currentUploadXhr = null;
      currentUploadFile = null;
      $('cancelUpload').style.display = 'none';
      resolve(x.status === 200);
    };
    x.onerror = () => {
      currentUploadXhr = null;
      currentUploadFile = null;
      $('cancelUpload').style.display = 'none';
      resolve(false);
    };
    x.send(file);
  });
}

function cancelUpload() {
  if (currentUploadXhr) {
    currentUploadXhr.abort();
    currentUploadXhr = null;
    currentUploadFile = null;
    $('cancelUpload').style.display = 'none';
    $('fileMsg').textContent = 'Upload cancelled.';
    $('fill').style.width = '0';
    $('bar').style.display = 'none';
  }
}

async function sendFiles(list) {
  const files = Array.from(list || []);
  if (!files.length) return;
  $('bar').style.display = 'block';
  $('cancelUpload').style.display = 'inline-flex';
  let ok = 0;
  for (let i = 0; i < files.length; i++) {
    $('fileMsg').textContent = 'Sending ' + files[i].name + ' (' + (i + 1) + '/' + files.length + ')';
    $('fill').style.width = '0';
    if (await uploadOne(files[i])) ok++;
  }
  $('fileMsg').textContent = ok + ' of ' + files.length + ' file(s) sent to laptop.';
  $('picker').value = '';
  $('cancelUpload').style.display = 'none';
}

$('picker').addEventListener('change', e => sendFiles(e.target.files));
const drop = $('drop');
['dragenter', 'dragover'].forEach(ev => drop.addEventListener(ev, e => { e.preventDefault(); drop.classList.add('over'); }));
['dragleave', 'drop'].forEach(ev => drop.addEventListener(ev, e => { e.preventDefault(); drop.classList.remove('over'); }));
drop.addEventListener('drop', e => sendFiles(e.dataTransfer.files));

/* ---------- from laptop ---------- */
function fmt(n) {
  if (n < 1024) return n + ' B';
  if (n < 1048576) return (n / 1024).toFixed(1) + ' KB';
  if (n < 1073741824) return (n / 1048576).toFixed(1) + ' MB';
  return (n / 1073741824).toFixed(2) + ' GB';
}

function icon(kind) {
  const tints = { image: '#bfe3cf', video: '#f0c6c0', audio: '#d8c8ec', pdf: '#f0c6c0', doc: '#c6d9f0', archive: '#f0dfb0' };
  const tint = tints[kind] || '#e9e2d6';
  const ink = '#1d1815';
  let g;
  if (kind === 'image') g = '<circle cx="10" cy="8" r="1.2" fill="' + ink + '"/><path d="M4 13 7 9 9 11 10 10 12 13Z" fill="' + ink + '"/>';
  else if (kind === 'video') g = '<path d="M6 6v6l5-3Z" fill="' + ink + '"/>';
  else if (kind === 'audio') g = '<ellipse cx="7" cy="11" rx="2" ry="1.3" fill="' + ink + '"/><path d="M8 11V5h3v1.2H9V11Z" fill="' + ink + '"/>';
  else if (kind === 'pdf') g = '<text x="7.5" y="11.5" font-size="4.6" font-weight="700" text-anchor="middle" fill="' + ink + '" font-family="Courier New,monospace">PDF</text>';
  else if (kind === 'doc' || kind === 'text') g = '<path d="M4 6h7v1H4ZM4 9h7v1H4ZM4 12h5v1H4Z" fill="' + ink + '"/>';
  else if (kind === 'archive') g = '<path d="M7 5h2v1H7ZM7 7h2v1H7ZM7 9h2v1H7ZM6 11h4v2H6Z" fill="' + ink + '"/>';
  else g = '<path d="M4 8h7v1H4ZM4 11h5v1H4Z" fill="' + ink + '"/>';
  return '<svg class="ico" viewBox="0 0 16 16" shape-rendering="crispEdges">'
    + '<path d="M2 1h8l3 3v11H2Z" fill="' + tint + '" stroke="' + ink + '" stroke-width="1"/>'
    + '<path d="M10 1v3h3" fill="#f5eee5" stroke="' + ink + '" stroke-width="1"/>' + g + '</svg>';
}

// Copy needs a fallback because navigator.clipboard only works on https.
function copyText(t, btn) {
  const done = () => { btn.textContent = 'Copied'; setTimeout(() => btn.textContent = 'Copy', 1500); };
  if (navigator.clipboard && window.isSecureContext) {
    navigator.clipboard.writeText(t).then(done);
    return;
  }
  const ta = document.createElement('textarea');
  ta.value = t;
  ta.style.position = 'fixed';
  ta.style.opacity = '0';
  document.body.appendChild(ta);
  ta.focus();
  ta.select();
  try { document.execCommand('copy'); done(); } catch (e) {}
  document.body.removeChild(ta);
}

/* "Hidden" items are only hidden on this phone. They come back if the laptop app restarts. */
let session = '';
let hidden = new Set();
let items = [];
let lastSig = '';
let selectedIds = new Set();  // multi-select on phone

function loadHidden() {
  try {
    const s = JSON.parse(localStorage.getItem('dadrop-hidden') || '{}');
    hidden = (s.session === session) ? new Set(s.ids) : new Set();
  } catch (e) { hidden = new Set(); }
}
function saveHidden() {
  try { localStorage.setItem('dadrop-hidden', JSON.stringify({ session: session, ids: Array.from(hidden) })); } catch (e) {}
}

function dismiss(id) { hidden.add(id); saveHidden(); render(); }
$('clearAll').onclick = () => { items.forEach(it => hidden.add(it.id)); saveHidden(); render(); };

function button(label, cls, onclick) {
  const b = document.createElement('button');
  b.className = 'btn small ' + cls;
  b.textContent = label;
  b.onclick = onclick;
  return b;
}

function updateSelectionUI() {
  const count = selectedIds.size;
  const bulkBar = $('bulkBar');
  const bulkCount = $('bulkCount');
  if (count > 0) {
    bulkCount.textContent = count + ' item(s) selected';
    bulkBar.style.display = 'block';
  } else {
    bulkBar.style.display = 'none';
  }
  // Update row selection visual
  document.querySelectorAll('#shared .row').forEach(row => {
    const id = row.dataset.id;
    if (id && selectedIds.has(parseInt(id))) {
      row.classList.add('selected');
    } else {
      row.classList.remove('selected');
    }
  });
}

function toggleSelection(id, checkbox) {
  if (selectedIds.has(id)) {
    selectedIds.delete(id);
  } else {
    selectedIds.add(id);
  }
  updateSelectionUI();
}

function clearSelection() {
  selectedIds.clear();
  updateSelectionUI();
  // Uncheck all checkboxes
  document.querySelectorAll('#shared input[type="checkbox"]').forEach(cb => cb.checked = false);
}

function getSelectedItems() {
  return items.filter(it => selectedIds.has(it.id));
}

function bulkPreview() {
  const selected = getSelectedItems();
  if (selected.length === 0) return;
  // Find first previewable item
  const previewable = selected.filter(it => it.type === 'file' && it.preview);
  if (previewable.length > 0) {
    openPreview(previewable[0], previewable);
  }
}

function bulkDownload() {
  const selected = getSelectedItems().filter(it => it.type === 'file');
  selected.forEach(it => downloadItem(it.id));
}

function render() {
  const visible = items.filter(it => !hidden.has(it.id));
  const sig = JSON.stringify(visible);
  if (sig === lastSig) return;
  lastSig = sig;

  $('count').textContent = visible.length ? '(' + visible.length + ')' : '';
  const box = $('shared');
  box.textContent = '';
  if (!visible.length) {
    const m = document.createElement('div');
    m.className = 'empty';
    m.textContent = 'Nothing shared yet.';
    box.appendChild(m);
    updateSelectionUI();
    return;
  }

  visible.forEach(it => {
    const row = document.createElement('div');
    row.className = 'row';
    row.dataset.id = it.id;

    // Checkbox for multi-select
    const checkbox = document.createElement('input');
    checkbox.type = 'checkbox';
    checkbox.style.cssText = 'width:22px;height:22px;margin-right:8px;flex-shrink:0;cursor:pointer';
    checkbox.checked = selectedIds.has(it.id);
    checkbox.onchange = () => toggleSelection(it.id, checkbox);
    row.appendChild(checkbox);

    const ico = document.createElement('div');
    ico.innerHTML = icon(it.kind);
    row.appendChild(ico.firstChild);

    const info = document.createElement('div');
    info.className = 'info';
    const acts = document.createElement('div');
    acts.className = 'acts';

    if (it.type === 'file') {
      const name = document.createElement('div');
      name.className = 'name';
      name.textContent = it.name;
      const meta = document.createElement('div');
      meta.className = 'meta';
      meta.textContent = fmt(it.size);
      info.appendChild(name);
      info.appendChild(meta);
      if (it.preview) acts.appendChild(button('Preview', 'ghost', () => openPreview(it)));
      const downloadBtn = button('Download', '', () => downloadItem(it.id));
      downloadBtn.className = 'btn small';
      acts.appendChild(downloadBtn);
    } else {
      const t = document.createElement('div');
      t.className = 'txt';
      t.textContent = it.text;
      t.onclick = () => t.classList.toggle('open');
      info.appendChild(t);
      const copy = button('Copy', '', () => copyText(it.text, copy));
      acts.appendChild(copy);
    }
    acts.appendChild(button('\u2715', 'ghost', () => dismiss(it.id)));

    row.appendChild(info);
    row.appendChild(acts);
    box.appendChild(row);
  });
  updateSelectionUI();
}

function downloadItem(id) {
  const a = document.createElement('a');
  a.href = '/download/' + id;
  a.style.display = 'none';
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
}

async function refresh() {
  try {
    const r = await fetch('/api/shared', { cache: 'no-store' });
    const data = await r.json();
    if (data.session !== session) { session = data.session; loadHidden(); lastSig = ''; }
    items = data.items;
    render();
  } catch (e) {}
}

/* ---------- preview with navigation ---------- */
let previewList = [];  // array of previewable items
let previewIndex = 0;  // current index in previewList

function openPreview(it, list) {
  // If list provided (from bulk preview), use it; else build from all visible previewable items
  if (list && list.length > 0) {
    previewList = list;
  } else {
    const visible = items.filter(it => !hidden.has(it.id));
    previewList = visible.filter(it => it.type === 'file' && it.preview);
  }
  previewIndex = previewList.findIndex(i => i.id === it.id);
  if (previewIndex === -1) previewIndex = 0;
  showPreview();
}

function showPreview() {
  if (previewList.length === 0) return;
  const it = previewList[previewIndex];
  const body = $('mbody');
  body.textContent = '';
  const url = '/preview/' + it.id;
  let el;
  if (it.kind === 'image') { el = document.createElement('img'); el.src = url; }
  else if (it.kind === 'video') { el = document.createElement('video'); el.src = url; el.controls = true; el.playsInline = true; }
  else if (it.kind === 'audio') { el = document.createElement('audio'); el.src = url; el.controls = true; }
  else { el = document.createElement('iframe'); el.src = url; }
  body.appendChild(el);
  $('mname').textContent = it.name;
  $('msave').href = '/download/' + it.id;

  // Add download button to modal bar
  const mbar = $('mname').parentElement;
  let downloadBtn = document.getElementById('mdownload');
  if (!downloadBtn) {
    downloadBtn = document.createElement('a');
    downloadBtn.id = 'mdownload';
    downloadBtn.className = 'btn small';
    downloadBtn.textContent = 'Download';
    mbar.insertBefore(downloadBtn, mbar.firstChild);
  }
  downloadBtn.href = '/download/' + it.id;

  // Update navigation buttons
  $('navPrev').disabled = previewIndex === 0;
  $('navNext').disabled = previewIndex === previewList.length - 1;
  $('previewCounter').textContent = (previewIndex + 1) + ' / ' + previewList.length;

  $('modal').classList.add('show');
}

function navigatePreview(delta) {
  const newIndex = previewIndex + delta;
  if (newIndex >= 0 && newIndex < previewList.length) {
    previewIndex = newIndex;
    showPreview();
  }
}

function closePreview() {
  $('mbody').textContent = '';
  $('modal').classList.remove('show');
  previewList = [];
  previewIndex = 0;
}

document.addEventListener('keydown', e => {
  if (e.key === 'Escape') closePreview();
  else if (e.key === 'ArrowLeft') navigatePreview(-1);
  else if (e.key === 'ArrowRight') navigatePreview(1);
});

// Touch swipe support for preview
let touchStartX = 0;
$('modal').addEventListener('touchstart', e => { touchStartX = e.touches[0].clientX; }, {passive: true});
$('modal').addEventListener('touchend', e => {
  const touchEndX = e.changedTouches[0].clientX;
  const diff = touchStartX - touchEndX;
  if (Math.abs(diff) > 50) {  // swipe threshold
    if (diff > 0) navigatePreview(1); else navigatePreview(-1);
  }
}, {passive: true});

/* ---------- connection banner ---------- */
async function checkConn() {
  try {
    const r = await fetch('/api/info', { cache: 'no-store' });
    const info = await r.json();
    $('conn').classList.remove('off');
    $('connText').textContent = 'Connected to ' + info.name;
  } catch (e) {
    $('conn').classList.add('off');
    $('connText').textContent = 'Not connected';
  }
}

setInterval(refresh, 3000);
setInterval(checkConn, 3000);
refresh();
checkConn();
</script>
</body>
</html>)HTML";
