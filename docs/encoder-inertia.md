# Experimental encoder inertia (ZMK v0.2.1)

The scroll bindings on layers 0, 1 and 2 use raw EC11 angular samples
instead of the 20 ms sensor-rotate queue. Global triggers-per-rotation
remains 8; other encoder bindings and the trackball/AML are unchanged.

The algorithm is independently implemented from the published MIT
[mjmjm0101 scroll-inertia math](https://github.com/mjmjm0101/zmk-input-processor-scroll-inertia/blob/main/src/scroll_inertia_math.h)
and [amgskobo inertia](https://github.com/amgskobo/zmk-input-inertia).
It uses Q16 wheel units, elapsed-time weighted EMA (65 ms time constant
approximation), at least three same-direction samples, a 75 rpm initial
threshold, adaptive 35–180 ms release, 8 ms decay ticks, 0.990 retention
and constant friction of 0.067 wheel units/s per tick. Stops below
5 units/s or after 1600 ms. These are initial tuning choices, not measured
LiNEA40 or macOS values. No acceleration or high-resolution HID change.

Tune the encoder_inertia node in config/LiNEA40.keymap. The initial
16 wheel units/turn is an estimate of the previous scroll amount.
Reversal, change to another encoder axis, or selection of volume/
brightness cancels coast. Default/MOUSE transitions preserve coast.
Normal HID reports are delivered through the ZMK input listener.
BLE central timestamps are receipt times, not physical encoder times.

## Validation
- Build all existing matrix targets; flash both halves from the same build.
- Check one-step/slow rotation, quick rotation, reverse while coasting,
  horizontal scroll, layer 0/1 switching, volume/brightness, trackball,
  typing, and Bluetooth/USB. Compare scroll distance with main.
- No macOS driver is required; standard HID wheel events are not native
  Magic Mouse touch gestures.
- Revert by flashing the prior main firmware (no settings reset intended).
