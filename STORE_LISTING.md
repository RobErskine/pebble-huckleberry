# Pebble App Store listing — Huckleberry

**Title:** Huckleberry

**Category:** Health & Fitness

**Short description (tagline):**
Your baby's latest activity, on your wrist.

**Description:**
See your newborn's latest activity at a glance. Four color cards show the last
diaper, feeding, sleep, and pump — each with a live "time ago" that updates on
your wrist. Tap any card for more detail, including how long ago the last poo,
pee, or bottle was.

Huckleberry for Pebble is read-only: it mirrors the activity already tracked in
your Huckleberry account. Works on every Pebble — color and black & white,
rectangular and round.

**Setup (include in description):**
Requires a Huckleberry Dashboard access code. Sign in at
huckleberry-dashboard.bfmw-dev.workers.dev, open "Application access codes",
choose "Generate access code", then paste the code into the app's Settings in the
Pebble phone app.

Already using the app? Access codes created before December 29, 2026 no longer
work. Create a new one and paste it in place of the old one.

**Release notes (1.1.0):**
Action needed: please create a new access code.

A bug in the Huckleberry Dashboard let any signed-in user see other users' access
codes. An access code allows reading and logging a child's Huckleberry data. The
bug is fixed, and on December 29, 2026 we revoked every existing code, so the
code you saved in this app no longer works.

To reconnect:
1. Sign in at huckleberry-dashboard.bfmw-dev.workers.dev
2. Open "Application access codes" and choose "Generate access code"
3. Paste the new code into this app's Settings in the Pebble phone app and save

Also in this version:
- The watch now tells you when your access code has stopped working, instead of
  continuing to show old activity.
- Activity refreshes each time you open the summary screen.
- Fixed the detail line on each card being cut off on smaller screens.
- Fixed older diapers and bottles appearing as if they were part of the latest
  one. They are now labeled, for example "Last poo: 5h 2m ago".

**Keywords:** baby, newborn, huckleberry, diaper, feeding, sleep, tracker, parenting

**Assets:**
- Menu/launcher icon: resources/images/menu_icon.png
- Marketing icons: icon_80.png (80x80), icon_144.png (144x144)
- Screenshots: capture from a real watch with a valid access code so the cards are
  populated (emulator without an access code shows the "Access code needed" screen).
