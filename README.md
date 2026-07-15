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

## Features

- **Four activity cards** — diaper (🟡), feeding (🟠), sleep (🔵), and pump (🟣),
  each showing the last event and how long ago it happened.
- **Live "time ago"** — computed on the watch from each event's timestamp, so it
  stays current between refreshes.
- **Tap for detail** — a read-only breakdown per card (pee/poo, bottle vs.
  breast, etc.).
- **Works on every Pebble** — color and black & white, rectangular and round
  (aplite, basalt, chalk, diorite, emery).
- **Read-only** — it mirrors what's already tracked in your Huckleberry account;
  it never changes your data.

## How it works

Pebble's phone-side JavaScript can't talk to Huckleberry directly (Huckleberry
uses Firebase/gRPC, which the Pebble JS sandbox can't run). So the app talks to a
small **dashboard Worker** that wraps the [`huckleberry-js`](https://www.npmjs.com/package/huckleberry-js)
library and exposes a simple, token-authenticated HTTP endpoint.

```
Pebble watch (C)
   ⇅  AppMessage
Phone (PebbleKit JS)
   ⇅  HTTPS  GET /api/latest   (Authorization: Bearer <token>)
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
   `huckleberry-js`). Sign in there and **create an access token**.
3. Install the app — from the
   [Pebble App Store](https://apps.repebble.com/7fd2ec0472eb43a589c03d7a) or by
   sideloading the `.pbw` — then open its **Settings** in the Pebble phone app
   and paste:
   - **Access token** (required)
   - **Dashboard URL** (defaults to the hosted dashboard; change it if you
     self-host)
   - **Child ID** (optional — defaults to the child the token is bound to)

Once saved, the four cards populate with your baby's latest activity.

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
| `src/pkjs/config.js` | Clay settings form (token, dashboard URL, child ID) |
| `package.json` | App metadata, target platforms, message keys |
| `generate_icon.py` | Regenerates the launcher + marketing icons |

## Roadmap

v1 is **read-only**. Logging entries from the watch (diaper with
type/amount/color/consistency/rash, feeding, sleep, pump) is designed and ready
to add once the dashboard exposes token-authenticated write routes.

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
