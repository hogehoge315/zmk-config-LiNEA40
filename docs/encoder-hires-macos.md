# macOS physical scroll resolution experiment

Base: feature/encoder-direct-scroll, ZMK v0.2.1. No inertia, timer, predictive
movement or added acceleration. Encoder angle processing unchanged; use 24
units per configured revolution (one unit per nominal 15-degree sample).
Measured physical turns previously gave 43 net HID units at setting 12,
so actual electrical steps may differ from the configured 24. Do not
change steps, global triggers-per-rotation or debounce in this experiment.

Sources:
- https://github.com/zmkfirmware/zmk/pull/3483 (open PR, physical descriptor
  resolution tested by author on macOS trackball, adapted to v0.2.1).
- https://github.com/zmkfirmware/zmk/pull/2998 (merged BLE fix, backported).
- https://ploopyco.github.io/knob/appendices/macos/ (macOS limitations).

The physical resolution is declared as 120 counts/inch initially, rather
than the macOS fallback of 9. This is a tuning value for the encoder,
not a physical measurement. With logical range 65535 and physical
range floor(655350/120)=5461 in 0.1-inch units, the advertised resolution
is about 120.006. Wheel and AC Pan share the setting. HID Push/Pop isolates
global physical/unit fields for each axis; report IDs and payload sizes
are unchanged. The PR #2998 changes correct signed logical minima and
BLE feature report implementation, but Resolution Multipliers are OFF
to isolate the macOS physical-resolution test. No OS software required.

The descriptor applies to all scroll sources, including trackball scroll
and mouse scroll key bindings. Their firmware settings and cursor XY
processing remain unchanged, but macOS scroll distance may change.
Do not compensate them until the actual result is measured.

Build: local copy of upstream v0.2.1 reusable workflow, with one patch
step after west update. The script verifies exact source contexts and
supports already patched cached source. Dependencies remain pinned.
Flash both matching UF2 files, do not flash settings_reset. If the Mac
still reports 9, remove ONLY the Mac's LiNEA40 Bluetooth pairing and
pair again (HID descriptor can be cached). A stale pairing may require
clearing the selected ZMK BLE profile, not all settings.

Validate raw HID and CGEvent: same slow/fast turns, check no extra
reports after stopping, horizontal scroll, keyboard, trackball cursor
and scroll. Check ioreg HIDScrollResolution near 7864716 (120.006 * 65536),
not 589824. macOS may still accelerate scroll and does not guarantee
continuous=1. Roll back by flashing the prior direct-scroll UF2 pair.
