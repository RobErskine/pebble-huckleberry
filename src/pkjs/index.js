// Huckleberry for Pebble — read-only v1.
// Phone-side "brain": reads settings from Clay, fetches GET /api/latest from
// the Huckleberry dashboard with a bearer token, flattens the payload into
// compact pipe/newline strings, and sends them to the watch over AppMessage.

var Clay = require('pebble-clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

// Status codes shared with the watch (MESSAGE_KEY_STATUS).
var ST_LOADING = 0;
var ST_OK = 1;
var ST_NEED_CONFIG = 2;
var ST_AUTH = 3;
var ST_NET = 4;

// The four cards the watch renders, in fixed slot order. `key` is the card key
// in the /api/latest payload; the watch owns the color + icon per slot.
var SLOTS = ['diaper', 'fed', 'nap', 'pump'];

var DEFAULT_BASE = 'https://huckleberry-dashboard.bfmw-dev.workers.dev';
var POLL_MS = 5 * 60 * 1000; // refresh every 5 minutes while the app is open
var pollTimer = null;
var fetchSeq = 0; // newest fetch wins; see fetchLatest()

var settings = { token: '', baseUrl: DEFAULT_BASE, cid: '' };

// --- helpers ---------------------------------------------------------------

// Clay wraps saved values as { value: X } when convert=false; unwrap them.
function val(v) {
  return (v && typeof v === 'object' && 'value' in v) ? v.value : v;
}

// Strip our delimiters and normalize the middle-dot separator so the compact
// string format and the Pebble system font stay happy.
function clean(s) {
  if (s == null) return '';
  return String(s)
    .replace(/·/g, '-')   // "·" -> "-"
    .replace(/[|\n\r]/g, ' ')
    .replace(/\s+/g, ' ')
    .trim();
}

function loadSettings() {
  try {
    var s = JSON.parse(localStorage.getItem('clay-settings')) || {};
    if (s.ACCESS_TOKEN != null) settings.token = String(val(s.ACCESS_TOKEN) || '').trim();
    if (s.BASE_URL != null) {
      var b = String(val(s.BASE_URL) || '').trim();
      if (b) settings.baseUrl = b.replace(/\/+$/, '');
    }
    if (s.CID != null) settings.cid = String(val(s.CID) || '').trim();
  } catch (e) {
    console.log('[huck] loadSettings error: ' + e);
  }
}

function latestUrl() {
  // Always include a cache-buster so we never get a stale response from an
  // edge/CDN/browser cache — the summary must reflect the newest activity.
  var params = ['_=' + Date.now()];
  if (settings.cid) params.push('cid=' + encodeURIComponent(settings.cid));
  return settings.baseUrl + '/api/latest?' + params.join('&');
}

function getJSON(url, token, onok, onerr) {
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.setRequestHeader('Authorization', 'Bearer ' + token);
  xhr.setRequestHeader('Cache-Control', 'no-cache');
  xhr.timeout = 12000;
  xhr.onload = function () {
    if (xhr.status === 401 || xhr.status === 403) {
      onerr('auth');
    } else if (xhr.status >= 200 && xhr.status < 300) {
      try { onok(JSON.parse(xhr.responseText)); }
      catch (e) { onerr('parse'); }
    } else {
      onerr('http ' + xhr.status);
    }
  };
  xhr.onerror = function () { onerr('network'); };
  xhr.ontimeout = function () { onerr('timeout'); };
  xhr.send();
}

// card -> "key|label|detail|ts|at|present"
function rowFor(key, card) {
  if (!card) return [key, '', '', 0, '', 0].join('|');
  var ts = (typeof card.ts === 'number') ? Math.floor(card.ts) : 0;
  var present = card.present ? 1 : 0;
  return [
    key,
    clean(card.label),
    clean(card.detail),
    ts,
    clean(card.at),
    present,
  ].join('|');
}

// The payload's leftCards are the last bottle / poo / pee, each possibly days
// older than the main card. Keep only those that really are earlier events, and
// label them "Last ..." (the watch adds how long ago) so they can't be mistaken
// for details of the main one. Sizes are left out on purpose.
function earlierRows(byKey, left) {
  var poo = left.filter(function (c) { return c && c.key === 'diaper-poo' && c.present; })[0];
  var rows = [];
  left.forEach(function (c) {
    if (!c || !c.key || !c.present) return;
    var main = byKey[c.key.split('-')[0]];
    if (c.key.indexOf('-') < 0 || !main || !main.present) return;
    var ts = c.ts;
    // The server's "pee" skips a mixed diaper already used for "poo", but that
    // mixed diaper was the last pee too if it is the newer of the two.
    if (c.key === 'diaper-pee' && poo && /mixed/i.test(poo.detail || '')) ts = Math.max(ts, poo.ts);
    if (ts > main.ts - 60) return; // same event as the main card
    rows.push(rowFor(c.key, {
      label: 'Last ' + String(c.label || '').toLowerCase(), ts: ts, present: true,
    }));
  });
  return rows;
}

function transform(json) {
  var cards = (json && json.cards) || [];
  var byKey = {};
  cards.forEach(function (c) { if (c && c.key) byKey[c.key] = c; });

  var summaryRows = SLOTS.map(function (key) { return rowFor(key, byKey[key]); });

  var leftRows = earlierRows(byKey, (json && json.leftCards) || []);

  return {
    child: clean(json && json.childName) || 'Baby',
    summary: summaryRows.join('\n'),
    left: leftRows.join('\n'),
  };
}

function send(msg) {
  Pebble.sendAppMessage(msg, null, function (e) {
    console.log('[huck] send failed: ' + JSON.stringify(e));
  });
}

function fetchLatest() {
  loadSettings();
  // Drop replies to superseded requests, so a late 401 for the old access code
  // can't bring the warning back after a new code has already worked.
  var seq = ++fetchSeq;
  if (!settings.token) {
    send({ STATUS: ST_NEED_CONFIG });
    return;
  }
  send({ STATUS: ST_LOADING });
  getJSON(latestUrl(), settings.token, function (json) {
    if (seq !== fetchSeq) return;
    var out = transform(json);
    send({ CHILD: out.child, SUMMARY: out.summary, LEFT: out.left, STATUS: ST_OK });
  }, function (err) {
    if (seq !== fetchSeq) return;
    console.log('[huck] fetch error: ' + err);
    send({ STATUS: (err === 'auth') ? ST_AUTH : ST_NET });
  });
}

function scheduleNextPoll() {
  if (pollTimer) clearTimeout(pollTimer);
  pollTimer = setTimeout(function () {
    fetchLatest();
    scheduleNextPoll();
  }, POLL_MS);
}

// --- lifecycle -------------------------------------------------------------

Pebble.addEventListener('ready', function () {
  loadSettings();
  fetchLatest();
  scheduleNextPoll();
});

Pebble.addEventListener('appmessage', function (e) {
  var p = e.payload || {};
  if (p.REQUEST_SUMMARY != null) {
    fetchLatest();
    scheduleNextPoll();
  }
});

Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return; // cancelled
  try {
    clay.getSettings(e.response); // persists to localStorage['clay-settings']
  } catch (err) {
    console.log('[huck] getSettings error: ' + err);
  }
  loadSettings();
  fetchLatest();
  scheduleNextPoll();
});
