# Huckleberry for Pebble

A Pebble smartwatch app that shows your baby's most recent activity at a glance —
the last **diaper**, **feeding**, **sleep**, and **pump**, each with a live
"time ago" that updates right on your wrist.

Inspired by the Huckleberry iOS "recent activity" widget, rebuilt for Pebble.

**📲 [Download on the Pebble App Store](https://apps.repebble.com/7fd2ec0472eb43a589c03d7a)**

> ⚠️ **Not affiliated with Huckleberry.** This is an unofficial, community-built
> app. It is **not** affiliated with, endorsed by, sponsored by, or connected to
> Huckleberry Labs, Inc. in any way. "Huckleberry" is a trademark of its
> respective owner. Use at your own risk.

<p align="center">
  <img src="emery_screenshot.png" alt="Huckleberry for Pebble — diaper, feeding, sleep, and pump cards" width="200">
</p>

> 🔑 **Access codes created before December 29, 2026 no longer work.** If the app
> says "Access code expired", [create a new code](#get-an-access-code) and paste
> it into the app's settings. See [Why old codes stopped working](#why-old-codes-stopped-working).

## Features

- **Four activity cards** — diaper (🟡), feeding (🟠), sleep (🔵), and pump (🟣),
  each showing the last event and how long ago it happened.
- **Live "time ago"** — computed on the watch from each event's timestamp, so it
  stays current between refreshes.
- **Tap for detail** — the latest event in full, plus how long ago the last poo,
  pee, or bottle was when that was an earlier event.
- **Works on every Pebble** — color and black & white, rectangular and round
  (aplite, basalt, chalk, diorite, emery).
- **Read-only** — it mirrors what's already tracked in your Huckleberry account;
  it never changes your data.

## How it works

Pebble's phone-side JavaScript can't talk to Huckleberry directly (Huckleberry
uses Firebase/gRPC, which the Pebble JS sandbox can't run). So the app talks to a
small **dashboard Worker** that wraps the [`huckleberry-js`](https://www.npmjs.com/package/huckleberry-js)
library and exposes a simple HTTP endpoint, authenticated with an access code.

```
Pebble watch (C)
   ⇅  AppMessage
Phone (PebbleKit JS)
   ⇅  HTTPS  GET /api/latest   (Authorization: Bearer <access code>)
Huckleberry Dashboard Worker  ──uses──▶  huckleberry-js  ──▶  Huckleberry
```

- The **watch** is a thin renderer: it draws the cards and computes "time ago."
- The **phone JS** fetches `GET /api/latest`, flattens the payload, and sends it
  to the watch over AppMessage.
- The **dashboard** does the actual Huckleberry work via `huckleberry-js` and
  returns a flat, render-ready JSON snapshot.

## Requirements & setup

1. A Huckleberry account with data.
2. Access to a **Huckleberry Dashboard** deployment (the backend that runs
   `huckleberry-js`), and an [access code](#get-an-access-code) from it.
3. Install the app — from the
   [Pebble App Store](https://apps.repebble.com/7fd2ec0472eb43a589c03d7a) or by
   sideloading the `.pbw` — then open its **Settings** in the Pebble phone app
   and paste:
   - **Access code** (required)
   - **Dashboard URL** (defaults to the hosted dashboard; change it if you
     self-host)
   - **Child ID** (optional — defaults to the child the access code is bound to)

Once saved, the four cards populate with your baby's latest activity.

### Get an access code

1. Sign in to the [dashboard](https://huckleberry-dashboard.bfmw-dev.workers.dev)
   (or your own deployment).
2. Open **Application access codes**.
3. Choose **Generate access code**.
4. Copy the code (it is shown only once), paste it into the app's **Settings** in
   the Pebble phone app, and save.

### Why old codes stopped working

A bug in the hosted dashboard let any signed-in user see other users' access
codes. An access code allows reading and logging a child's Huckleberry data. The
bug is fixed, and on December 29, 2026 every existing code was revoked, so
everyone needs to create a new one.

When a code stops working, or none is set, the watch shows a full-screen message
in place of the activity cards until a working code is saved.

## Build from source

Requires the [Pebble SDK](https://github.com/coredevices/pebble-tool) (Core
Devices tooling) with the ARM toolchain.

```bash
npm install          # pulls pebble-clay (the settings framework)
pebble build         # -> build/huckleberry.pbw

# test in the emulator
pebble install --emulator emery
pebble emu-app-config --emulator emery   # opens the settings page in a browser

# install to a real watch (enable Developer Connection in the Pebble app first)
pebble install --phone <YOUR_PHONE_IP>
pebble logs --phone <YOUR_PHONE_IP>
```

App icons are generated from the logo with `python3 generate_icon.py` (requires
Pillow).

## Project layout

| Path | Purpose |
|------|---------|
| `src/c/main.c` | Watch app — cards, live "time ago", detail view, persistence |
| `src/pkjs/index.js` | Phone JS — fetches `/api/latest`, sends to the watch |
| `src/pkjs/config.js` | Clay settings form (access code, dashboard URL, child ID) |
| `package.json` | App metadata, target platforms, message keys |
| `generate_icon.py` | Regenerates the launcher + marketing icons |

## Roadmap

v1 is **read-only**. Logging entries from the watch (diaper with
type/amount/color/consistency/rash, feeding, sleep, pump) is designed and ready
to add once the dashboard exposes write routes that accept an access code.

## Related projects

- **[huckleberry-js](https://www.npmjs.com/package/huckleberry-js)** — the
  library that powers the dashboard backend
  ([source on GitHub](https://github.com/RobErskine/huckleberry-js)).

## Disclaimer

This project is an independent, unofficial integration. It is **not affiliated
with, endorsed by, or connected to Huckleberry Labs, Inc.** It talks to
Huckleberry using unofficial, reverse-engineered methods via `huckleberry-js`,
and may stop working if Huckleberry changes its backend. All product names,
logos, and trademarks are the property of their respective owners. Provided
as-is, with no warranty. Use at your own risk.

## License

MIT
