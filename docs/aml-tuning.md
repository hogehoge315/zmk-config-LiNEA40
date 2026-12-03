# AML tuning (main baseline)

Based on main 05fe0dbb23fe79d0e53954c29c9e4884daf7d059. No encoder, scroll, CPI, polling, hold-tap,
mouse combo, or key binding changes.

- Driver AML disabled with automouse-layer = <0>.
- ZMK zip_temp_layer targets Layer 1 with a 350 ms timeout (was 600 ms).
- require-prior-idle-ms = <200>: after a keyboard keycode press, suppress
  new AML activation for 200 ms. Pointer movement still passes through.
- Existing active AML is not forcibly cancelled by key presses. No
  excluded-positions, click extension or movement threshold is added.
- Existing layer 5 scroll override stays first; layer 2 bypasses AML
  without altering precision movement. As before, mouse mode is intended
  for normal pointer movement, not scroll or precision operations.
- ZMK v0.2.1 remains pinned. Backport upstream PR #2934 to prevent a
  mutex leak when a layer event arrives before the first AML activation.
  Build workflow is a local copy of the v0.2.1 upstream reusable workflow
  with one patch step after west update. Main remains unchanged.

References:
https://zenn.dev/kot149/articles/zmk-auto-mouse-layer
https://github.com/zmkfirmware/zmk/pull/2934

Test: type continuously and nudge trackball; J should remain J if AML
was not already active. After 200 ms idle, move trackball and click J.
Check J+K and J+K+L, then stop for 350 ms and type J. Check normal
scroll, layer 2 precision, and layer 5 behavior. Existing active AML
may still interpret J as a click during its remaining timeout.
350 ms is an initial tuning choice, not a measured optimum.
