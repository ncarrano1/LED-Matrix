#!/usr/bin/env python3
"""LED Matrix uploader with a crop window.

  tools/.venv/bin/python tools/ledmatrix_app.py [photo ...]

Opens a page in the browser: drop photos on it, choose which square of each
one to keep, see the exact 64x64 result, and send it to the board. It also
lists the photos on the board and has the brightness and timing settings.

The page talks to a small server in this script, on this Mac only
(127.0.0.1). The server stops by itself a few minutes after the page is
closed. Running the script again while it is open adds the new photos to
the open page.
"""
import io, json, os, secrets, sys, tempfile, threading, time, urllib.parse, urllib.request, webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ledmatrix

PORT = 47664
STATE = os.path.join(tempfile.gettempdir(), 'ledmatrix_app.json')     # port and token of the running copy
IDLE_EXIT_S = 240

token = secrets.token_urlsafe(16)
images = {}            # id -> dict(name, im, path)
queue = []             # ids waiting to be picked up by the page
last_seen = time.time()
last_ping = 0.0
lock = threading.Lock()
job = {}               # a clip being sent: id, name, done, total, slot, error, finished


def add_image(path, name=None):
    frames, ms = ledmatrix.load_frames(path)
    i = secrets.token_hex(6)
    images[i] = dict(name=name or os.path.basename(path), im=frames[0], frames=frames, ms=ms)
    return i


def describe(i):
    e = images[i]
    return dict(id=i, name=e['name'], w=e['im'].width, h=e['im'].height, frames=len(e['frames']), ms=e['ms'])


def send_clip_job(i, style, crop):
    e = images[i]
    def go(b):
        def tick(k, n):
            job.update(done=k, total=n)
        return ledmatrix.send_clip(b, e['frames'], e['ms'], style, crop, tick)
    r, err = board(go, during_job=True)
    if err:
        job.update(error=err, finished=True)
    else:
        images.pop(i, None)
        job.update(slot=r[0], sent=r[1], finished=True)


def board(fn, during_job=False):
    """Run fn(board); returns (result, None) or (None, message)."""
    if job and not job.get('finished') and not during_job:
        return None, 'Busy sending a clip to the board.'
    b = None
    try:
        b = ledmatrix.Board()
        return fn(b), None
    except SystemExit as e:                      # ledmatrix reports problems this way
        return None, str(e)
    except Exception as e:
        return None, '%s: %s' % (type(e).__name__, e)
    finally:
        if b:
            try: b.close()
            except Exception: pass


def crop_of(q, im):
    if 'x' not in q:
        return None
    return (float(q['x']) * im.width, float(q['y']) * im.height, float(q['s']) * im.width)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype='application/json'):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        elif isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def route(self, method):
        global last_seen, last_ping
        u = urllib.parse.urlparse(self.path)
        q = dict(urllib.parse.parse_qsl(u.query))
        if q.get('t') != token or self.client_address[0] != '127.0.0.1':
            return self.send(403, {'error': 'not allowed'})
        last_seen = time.time()
        parts = [p for p in u.path.split('/') if p]
        head = parts[0] if parts else ''
        arg = parts[1] if len(parts) > 1 else ''
        from PIL import Image
        with lock:
            if method == 'GET' and head == '':
                return self.send(200, PAGE.replace('__TOKEN__', token), 'text/html; charset=utf-8')
            if head == 'ping':
                last_ping = time.time()
                ids, queue[:] = list(queue), []
                return self.send(200, {'new': [describe(i) for i in ids if i in images], 'job': dict(job)})
            if method == 'POST' and head == 'open':             # a file dropped on the page: the body is the file
                n = int(self.headers.get('Content-Length', '0'))
                name = urllib.parse.unquote(self.headers.get('X-Name', 'photo'))
                tmp = os.path.join(tempfile.mkdtemp(), os.path.basename(name) or 'photo')
                with open(tmp, 'wb') as f:
                    f.write(self.rfile.read(n))
                try:
                    i = add_image(tmp, name)
                except Exception as e:
                    return self.send(200, {'error': '%s: %s' % (name, e)})
                return self.send(200, describe(i))
            if method == 'POST' and head == 'enqueue':          # files dropped on the app icon: the body is a list of paths
                paths = json.loads(self.rfile.read(int(self.headers.get('Content-Length', '0'))) or b'[]')
                for p in ledmatrix.expand(paths):
                    try: queue.append(add_image(p))
                    except Exception: pass
                return self.send(200, {'page_open': time.time() - last_ping < 8})
            if head == 'img' and arg in images:                 # the picture for the crop view, at most 1400 px
                im = images[arg]['im'].copy()
                im.thumbnail((1400, 1400))
                out = io.BytesIO(); im.save(out, 'JPEG', quality=88)
                return self.send(200, out.getvalue(), 'image/jpeg')
            if head == 'preview' and arg in images:             # the exact 64x64 pixels that would be sent
                im = images[arg]['im']
                fr = images[arg]['frames']
                data = ledmatrix.convert(fr[int(q.get('f', '0')) % len(fr)], q.get('style'), crop_of(q, im))
                out = io.BytesIO(); Image.frombytes('RGB', (64, 64), data).save(out, 'PNG')
                return self.send(200, out.getvalue(), 'image/png')
            if method == 'POST' and head == 'send' and arg in images:
                im = images[arg]['im']
                if images[arg]['ms']:                           # a clip takes a while: send it in the background
                    if job and not job.get('finished'):
                        return self.send(200, {'error': 'Busy sending another clip.'})
                    job.clear(); job.update(id=arg, name=images[arg]['name'], done=0, total=len(images[arg]['frames']))
                    threading.Thread(target=send_clip_job, args=(arg, q.get('style'), crop_of(q, im)), daemon=True).start()
                    return self.send(200, {'job': True})
                data = ledmatrix.convert(im, q.get('style'), crop_of(q, im))
                def go(b):
                    import struct
                    slot = struct.unpack('<H', b.cmd(ledmatrix.WRITE, 0xFFFF, data))[0]
                    time.sleep(0.4)                             # the board fades to the photo before it listens again
                    return slot
                slot, err = board(go)
                if err is None:
                    images.pop(arg, None)
                return self.send(200, {'error': err} if err else {'slot': slot})
            if head == 'forget':
                images.pop(arg, None)
                return self.send(200, {'ok': True})
            if head == 'board':
                import struct
                def go(b):
                    i = b.info(); kinds = b.cmd(ledmatrix.LIST)
                    i['used'] = [k for k, v in enumerate(kinds) if v]
                    i['clips'] = [k for k, v in enumerate(kinds) if v == 2]
                    i['effects'] = {}
                    for k, v in enumerate(kinds):
                        if v == 3:
                            which = struct.unpack('<HHH', b.cmd(ledmatrix.CLIP_INFO, k))[0]
                            i['effects'][k] = ledmatrix.EFFECTS[which] if which < len(ledmatrix.EFFECTS) else 'animation'
                    return i
                info, err = board(go)
                return self.send(200, {'error': err} if err else info)
            if head == 'slot':                                  # a stored photo, as PNG
                data, err = board(lambda b: b.cmd(ledmatrix.READ, int(arg)))
                if err:
                    return self.send(404, {'error': err})
                out = io.BytesIO(); Image.frombytes('RGB', (64, 64), data).save(out, 'PNG')
                return self.send(200, out.getvalue(), 'image/png')
            if method == 'POST' and head == 'do':
                import struct
                def go(b):
                    v = int(q.get('v', '0'))
                    if arg == 'delete': b.cmd(ledmatrix.DELETE, v); time.sleep(0.4)
                    elif arg == 'show': b.cmd(ledmatrix.SHOW, v); time.sleep(0.4)
                    elif arg == 'effect': b.cmd(ledmatrix.EFFECT_ADD, v); time.sleep(0.6)
                    elif arg == 'brightness': b.cmd(ledmatrix.SET, 2, struct.pack('<H', max(0, min(100, v))))
                    elif arg == 'interval': b.cmd(ledmatrix.SET, 1, struct.pack('<H', max(1, min(3600, v))))
                    else: raise ValueError('unknown action')
                    return True
                _, err = board(go)
                return self.send(200, {'error': err} if err else {'ok': True})
        self.send(404, {'error': 'not found'})

    def do_GET(self):
        self.route('GET')

    def do_POST(self):
        self.route('POST')


PAGE = r'''<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>LED Matrix</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
:root { --bg:#f5f4f0; --card:#fff; --ink:#1c1b19; --dim:#6b6964; --line:#dcd9d2; --accent:#2f6fde; --bad:#b3261e; color-scheme: light dark; }
@media (prefers-color-scheme: dark) { :root { --bg:#1b1a18; --card:#262522; --ink:#eeece6; --dim:#a19e97; --line:#3a3834; --accent:#6ea0ff; --bad:#ff8a80; } }
* { box-sizing: border-box; }
body { margin:0; background:var(--bg); color:var(--ink); font: 15px/1.45 -apple-system, system-ui, sans-serif; }
main { max-width: 980px; margin: 0 auto; padding: 24px 20px 60px; }
h1 { font-size: 22px; font-weight: 600; margin: 0 0 2px; }
h2 { font-size: 15px; font-weight: 600; margin: 0 0 12px; }
.sub { color: var(--dim); margin: 0 0 20px; }
.card { background: var(--card); border: 1px solid var(--line); border-radius: 12px; padding: 18px; margin-bottom: 18px; }
#drop { border: 2px dashed var(--line); border-radius: 12px; padding: 34px 20px; text-align: center; color: var(--dim); cursor: pointer; }
#drop.over { border-color: var(--accent); color: var(--accent); }
#editor { display: none; }
.work { display: flex; gap: 22px; flex-wrap: wrap; align-items: flex-start; }
#view { width: 420px; height: 420px; max-width: 100%; border-radius: 8px; background: #000; cursor: grab; touch-action: none; display: block; }
#view:active { cursor: grabbing; }
.side { flex: 1; min-width: 240px; }
#result { width: 256px; height: 256px; image-rendering: pixelated; border-radius: 6px; background: #000; display: block; }
label { display: block; color: var(--dim); font-size: 13px; margin: 14px 0 4px; }
input[type=range] { width: 100%; }
select, input[type=number] { font: inherit; padding: 5px 8px; border-radius: 8px; border: 1px solid var(--line); background: var(--card); color: var(--ink); }
button { font: inherit; padding: 8px 16px; border-radius: 8px; border: 1px solid var(--line); background: var(--card); color: var(--ink); cursor: pointer; }
button.primary { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; }
button:disabled { opacity: .5; cursor: default; }
.row { display: flex; gap: 10px; align-items: center; flex-wrap: wrap; margin-top: 16px; }
.note { color: var(--dim); font-size: 13px; }
#msg { color: var(--bad); min-height: 1.4em; margin-top: 8px; }
#grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(96px, 1fr)); gap: 12px; }
.ph { position: relative; }
.ph img { width: 100%; aspect-ratio: 1; image-rendering: pixelated; border-radius: 6px; display: block; background: #000; cursor: pointer; }
.ph.now img { outline: 3px solid var(--accent); }
.ph button { position: absolute; top: 4px; right: 4px; padding: 0 7px; line-height: 22px; border-radius: 11px; }
.ph span { font-size: 12px; color: var(--dim); }
.ph .clip { position: absolute; left: 4px; top: 4px; background: rgba(0,0,0,.6); color: #fff; border-radius: 4px; padding: 0 5px; font-size: 11px; line-height: 18px; }
progress { width: 100%; margin-top: 12px; }
.settings { display: flex; gap: 28px; flex-wrap: wrap; align-items: flex-end; }
.settings > div { min-width: 200px; }
</style></head><body><main>
<h1>LED Matrix</h1>
<p class="sub" id="status">Looking for the board…</p>

<div class="card">
  <div id="drop">Drop photos, GIFs or videos here, or click to choose them<input id="pick" type="file" accept="image/*,video/*,.heic,.heif" multiple hidden></div>
  <div id="editor">
    <h2 id="title"></h2>
    <div class="work">
      <canvas id="view" width="840" height="840" aria-label="Drag to choose the part of the photo to keep"></canvas>
      <div class="side">
        <div class="note">On the panel (64 × 64 pixels)</div>
        <img id="result" alt="The 64 by 64 pixel result">
        <label for="zoom">Zoom</label><input id="zoom" type="range" min="0" max="1000" value="0">
        <label for="style">Style</label>
        <select id="style"><option value="natural">Natural</option><option value="vivid">Vivid</option><option value="soft">Soft</option><option value="plain">Plain</option></select>
        <div class="row"><button class="primary" id="send">Send to panel</button><button id="skip">Skip</button><span class="note" id="left"></span></div>
        <progress id="prog" max="1" value="0" hidden></progress><div class="note" id="progtext"></div>
        <div class="note" style="margin-top:10px">Drag the picture to move it. Scroll or use the slider to zoom.</div>
      </div>
    </div>
  </div>
  <div id="msg" role="alert"></div>
</div>

<div class="card">
  <h2>On the board <span class="note" id="count"></span></h2>
  <div id="grid"></div>
  <p class="note" id="empty" hidden>No photos yet. The board shows its test pattern.</p>
</div>

<div class="card">
  <h2>Built-in animations</h2>
  <p class="note" style="margin:0 0 12px">Drawn live by the board, pixel by pixel. Click one to add it to the slideshow.</p>
  <div class="row" style="margin-top:0"><button data-fx="0">Fire</button><button data-fx="1">Particles</button><button data-fx="2">Game of life</button></div>
  <label style="margin-top:18px">Christmas</label>
  <div class="row" style="margin-top:0"><button data-fx="3">Tree</button><button data-fx="4">Snowy cabin</button><button data-fx="5">Fairy lights</button><button data-fx="6">Peppermint</button><button data-fx="7">Santa's sleigh</button><button data-fx="8">Fireplace</button><button data-fx="9">Merry Christmas</button><button data-fx="10">Snowflakes</button><button data-fx="11">Scrooge's flight</button><button data-fx="12">Santa's ride</button><button data-fx="13">Toy train</button><button data-fx="14">Snow globe</button><button data-fx="15">Frosty window</button><button data-fx="16">Christmas sweater</button><button data-fx="17">Glass bauble</button><button data-fx="18">Northern lights</button><button data-fx="19">Ski run</button><button data-fx="20">Cats and the tree</button><button data-fx="21">Elves' workshop</button><button data-fx="22">Nativity</button><button data-fx="23">Football</button><button data-fx="24">Peppermint weightlifting</button><button data-fx="25">Can-can</button><button data-fx="26">Sax in the studio</button><button id="allxmas">Add all twenty-four</button></div>
</div>

<div class="card">
  <h2>Settings</h2>
  <div class="settings">
    <div><label for="bright">Brightness <span id="brightv"></span></label><input id="bright" type="range" min="1" max="100"></div>
    <div><label for="secs">Seconds per photo</label><input id="secs" type="number" min="1" max="3600" style="width:100px"></div>
  </div>
</div>
</main>
<script>
const T = '__TOKEN__', $ = id => document.getElementById(id);
const url = (p, o = {}) => p + '?' + new URLSearchParams({ t: T, ...o });
const api = async (p, o = {}, init = {}) => (await fetch(url(p, o), init)).json();
let pending = [], cur = null, img = null, crop = null, timer = null, busy = false, pf = 0, sending = null;

function say(m) { $('msg').textContent = m || ''; }

function start() {
  if (cur || !pending.length) { if (!cur) { $('editor').style.display = 'none'; } return; }
  cur = pending.shift();
  img = new Image();
  img.onload = () => {
    const side = Math.min(cur.w, cur.h);
    crop = { x: (cur.w - side) / 2, y: (cur.h - side) / 2, s: side };
    $('zoom').value = 0; pf = 0;
    $('title').textContent = cur.name + (cur.ms ? ' · clip, ' + cur.frames + ' frames, ' + (cur.frames * cur.ms / 1000).toFixed(1) + ' s' : '');
    $('editor').style.display = 'block'; draw(); preview(0);
  };
  img.src = url('/img/' + cur.id);
  $('left').textContent = pending.length ? pending.length + ' more waiting' : '';
}

function clamp() {
  const max = Math.min(cur.w, cur.h), min = Math.min(max, Math.max(24, max / 12));
  crop.s = Math.max(min, Math.min(max, crop.s));
  crop.x = Math.max(0, Math.min(cur.w - crop.s, crop.x));
  crop.y = Math.max(0, Math.min(cur.h - crop.s, crop.y));
}

function draw() {
  const c = $('view'), g = c.getContext('2d'), k = img.naturalWidth / cur.w;
  g.imageSmoothingQuality = 'high';
  g.drawImage(img, crop.x * k, crop.y * k, crop.s * k, crop.s * k, 0, 0, c.width, c.height);
}

function cropQuery() { return { x: crop.x / cur.w, y: crop.y / cur.h, s: crop.s / cur.w, style: $('style').value }; }

function preview(wait = 120) {
  clearTimeout(timer);
  timer = setTimeout(() => { if (cur) $('result').src = url('/preview/' + cur.id, { ...cropQuery(), f: pf, n: Date.now() }); }, wait);
}

function setZoom(s, fx = 0.5, fy = 0.5) {
  const px = crop.x + crop.s * fx, py = crop.y + crop.s * fy;
  crop.s = s; clamp();
  crop.x = px - crop.s * fx; crop.y = py - crop.s * fy; clamp();
  const max = Math.min(cur.w, cur.h), min = Math.min(max, Math.max(24, max / 12));
  $('zoom').value = max > min ? Math.round(1000 * Math.log(max / crop.s) / Math.log(max / min)) : 0;
  draw(); preview();
}

$('zoom').oninput = e => {
  const max = Math.min(cur.w, cur.h), min = Math.min(max, Math.max(24, max / 12));
  const px = crop.x + crop.s / 2, py = crop.y + crop.s / 2;
  crop.s = max * Math.pow(min / max, e.target.value / 1000); clamp();
  crop.x = px - crop.s / 2; crop.y = py - crop.s / 2; clamp(); draw(); preview();
};
$('style').onchange = () => preview(0);

const view = $('view'); let drag = null;
view.onpointerdown = e => { drag = { x: e.clientX, y: e.clientY, cx: crop.x, cy: crop.y }; view.setPointerCapture(e.pointerId); };
view.onpointermove = e => {
  if (!drag) return;
  const k = crop.s / view.clientWidth;
  crop.x = drag.cx - (e.clientX - drag.x) * k; crop.y = drag.cy - (e.clientY - drag.y) * k; clamp(); draw(); preview();
};
view.onpointerup = view.onpointercancel = () => { drag = null; };
view.onwheel = e => {
  e.preventDefault();
  const r = view.getBoundingClientRect();
  setZoom(crop.s * Math.exp(e.deltaY * 0.0015), (e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height);
};
view.tabIndex = 0;
view.onkeydown = e => {
  const step = crop.s / 20, m = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] }[e.key];
  if (m) { e.preventDefault(); crop.x += m[0]; crop.y += m[1]; clamp(); draw(); preview(); }
  if (e.key === '+' || e.key === '=') setZoom(crop.s / 1.1);
  if (e.key === '-') setZoom(crop.s * 1.1);
};

function done() { cur = null; start(); }
// a clip's preview steps through its frames at roughly the real speed
setInterval(() => { if (cur && cur.ms && !drag && !sending) { pf = (pf + Math.max(1, Math.round(200 / cur.ms))) % cur.frames; preview(0); } }, 200);

$('send').onclick = async () => {
  if (!cur || busy) return;
  busy = true; $('send').disabled = true; say('');
  const r = await api('/send/' + cur.id, cropQuery(), { method: 'POST' });
  busy = false; $('send').disabled = false;
  if (r.error) return say(r.error);
  if (r.job) { sending = cur.id; busy = true; $('send').disabled = true; $('prog').hidden = false; $('prog').value = 0; return; }
  done(); refresh(true);
};
$('skip').onclick = () => { if (cur) { api('/forget/' + cur.id); done(); } };

async function addFiles(files) {
  say('');
  for (const f of files) {
    const r = await api('/open', {}, { method: 'POST', body: f, headers: { 'X-Name': encodeURIComponent(f.name) } });
    if (r.error) say(r.error); else { pending.push(r); start(); }
  }
}
const drop = $('drop');
drop.onclick = () => $('pick').click();
$('pick').onchange = e => { addFiles([...e.target.files]); e.target.value = ''; };
for (const ev of ['dragenter', 'dragover']) document.addEventListener(ev, e => { e.preventDefault(); drop.classList.add('over'); });
for (const ev of ['dragleave', 'drop']) document.addEventListener(ev, e => { e.preventDefault(); drop.classList.remove('over'); });
document.addEventListener('drop', e => addFiles([...e.dataTransfer.files]));

let settingsLoaded = false;
async function refresh(rebuild) {
  const b = await api('/board');
  if (b.error) { $('status').textContent = b.error; return; }
  $('status').textContent = 'Board connected. Firmware ' + b.version + '.';
  $('count').textContent = b.photos + ' of ' + b.slots + ' slots · clip space ' + Math.round(100 * b.clip_used / Math.max(1, b.clip_frames)) + ' % used';
  $('empty').hidden = b.used.length > 0;
  if (!settingsLoaded) { $('bright').value = b.brightness; $('brightv').textContent = b.brightness + ' %'; $('secs').value = b.interval; settingsLoaded = true; }
  // A slot number is reused after its photo is removed, so a thumbnail is only kept while nothing on this
  // page has changed the board and the slot still holds the same kind of thing. The address of each
  // picture is made unique, or the browser would show the one it remembers for that slot.
  const grid = $('grid');
  const kind = s => (b.clips || []).includes(s) ? 'clip' : (b.effects && b.effects[s]) || 'photo';
  for (const d of [...grid.children]) if (rebuild || !b.used.includes(+d.dataset.slot) || d.dataset.kind !== kind(+d.dataset.slot)) d.remove();
  const have = new Set([...grid.children].map(d => +d.dataset.slot));
  for (const s of b.used) {
    if (have.has(s)) continue;
    const d = document.createElement('div'); d.className = 'ph'; d.dataset.slot = s; d.dataset.kind = kind(s);
    const im = document.createElement('img'); im.alt = 'Photo in slot ' + s; im.title = 'Show on the panel'; im.src = url('/slot/' + s, { n: Date.now() });
    im.onclick = async () => { await api('/do/show', { v: s }, { method: 'POST' }); refresh(); };
    const x = document.createElement('button'); x.textContent = '×'; x.title = 'Remove'; x.setAttribute('aria-label', 'Remove photo in slot ' + s);
    x.onclick = async () => { const r = await api('/do/delete', { v: s }, { method: 'POST' }); if (r.error) say(r.error); refresh(true); };
    const t = document.createElement('span'); t.textContent = 'Slot ' + s;
    d.append(im, x, t); d.style.order = s;
    if ((b.clips || []).includes(s)) { const c = document.createElement('div'); c.className = 'clip'; c.textContent = '▶ clip'; d.append(c); }
    if (b.effects && b.effects[s]) { const c = document.createElement('div'); c.className = 'clip'; c.textContent = '✦ ' + b.effects[s]; d.append(c); }
    grid.append(d);
  }
  for (const d of grid.children) d.classList.toggle('now', +d.dataset.slot === b.current);
}
for (const btn of document.querySelectorAll('[data-fx]')) btn.onclick = async () => {
  say(''); btn.disabled = true;
  const r = await api('/do/effect', { v: btn.dataset.fx }, { method: 'POST' });
  btn.disabled = false; if (r.error) say(r.error); refresh(true);
};
$('allxmas').onclick = async () => {
  say(''); $('allxmas').disabled = true;
  for (let v = 3; v <= 26; v++) { const r = await api('/do/effect', { v }, { method: 'POST' }); if (r.error) { say(r.error); break; } }
  $('allxmas').disabled = false; refresh(true);
};
$('bright').oninput = e => { $('brightv').textContent = e.target.value + ' %'; };
$('bright').onchange = async e => { const r = await api('/do/brightness', { v: e.target.value }, { method: 'POST' }); if (r.error) say(r.error); };
$('secs').onchange = async e => { const r = await api('/do/interval', { v: e.target.value }, { method: 'POST' }); if (r.error) say(r.error); };

async function ping() {
  try {
    const r = await api('/ping'); for (const n of r.new || []) pending.push(n);
    const j = r.job || {};
    if (sending && j.id === sending) {
      $('prog').max = j.total || 1; $('prog').value = j.done || 0;
      $('progtext').textContent = j.finished ? '' : 'Sending frame ' + (j.done || 0) + ' of ' + j.total + '. The panel shows them as they arrive.';
      if (j.finished) {
        sending = null; busy = false; $('send').disabled = false; $('prog').hidden = true;
        if (j.error) say(j.error);
        else { if (j.sent < j.total) say('Stored the first ' + j.sent + ' frames: the board ran out of clip space.'); done(); refresh(true); }
      }
    }
    start();
  } catch (e) {}
}
setInterval(ping, 1000); setInterval(() => { if (!busy && !document.hidden) refresh(); }, 15000);
ping(); refresh();
</script></body></html>
'''


def main(paths):
    # is a copy already running? then hand it the photos and bring its page forward
    try:
        st = json.load(open(STATE))
        req = urllib.request.Request('http://127.0.0.1:%d/enqueue?t=%s' % (st['port'], st['token']),
                                     data=json.dumps([os.path.abspath(p) for p in paths]).encode(), method='POST')
        r = json.loads(urllib.request.urlopen(req, timeout=20).read())
        if not r.get('page_open'):
            webbrowser.open('http://127.0.0.1:%d/?t=%s' % (st['port'], st['token']))
        return
    except Exception:
        pass
    srv = None
    for port in range(PORT, PORT + 20):
        try:
            srv = HTTPServer(('127.0.0.1', port), Handler); break
        except OSError:
            continue
    if not srv:
        sys.exit('No free port.')
    fd = os.open(STATE, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    os.write(fd, json.dumps({'port': srv.server_port, 'token': token}).encode()); os.close(fd)
    for p in ledmatrix.expand([os.path.abspath(p) for p in paths]):
        try: queue.append(add_image(p))
        except Exception: pass

    def watchdog():
        while time.time() - last_seen < IDLE_EXIT_S:
            time.sleep(5)
        try: os.remove(STATE)
        except OSError: pass
        os._exit(0)
    threading.Thread(target=watchdog, daemon=True).start()
    if not os.environ.get('LEDMATRIX_NO_BROWSER'):
        webbrowser.open('http://127.0.0.1:%d/?t=%s' % (srv.server_port, token))
    try:
        srv.serve_forever()
    finally:
        try: os.remove(STATE)
        except OSError: pass


if __name__ == '__main__':
    main(sys.argv[1:])
