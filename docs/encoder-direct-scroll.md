# Direct encoder scroll — test build

This replaces the experimental inertia behavior with direct angular
input. There are no timers, velocity estimates, acceleration, or
synthetic motion after the last sensor event.

The default 12 wheel units/revolution is 25% less than the inertia
prototype's direct-input amount of 16 (not counting its coast).
With 24 equal physical samples per revolution, 12 emits exactly one
standard wheel unit every two samples. 8 emits one every three and
24 emits one every sample. This is a tuning starting point, not a
measured macOS scrolling distance. Fractional wheel units are retained
exactly between same-direction samples and discarded when reversing
or switching axis/control. Input queue overflow drops reports instead
of accumulating a software backlog.

Standard mouse HID cannot represent a fraction of a wheel unit. Lowering
the units per revolution therefore cannot also guarantee finer scroll
events. This test deliberately leaves the HID descriptor and trackball
configuration unchanged. ZMK 0.2.1 high-resolution HID over BLE has
known upstream defects (https://github.com/zmkfirmware/zmk/pull/2998);
macOS support also varies (https://ploopyco.github.io/knob/appendices/macos/).
High-resolution HID needs a separate verified experiment, not fake
interpolation or speculative wheel events.

Layer 0/1 vertical, layer 2 horizontal; other encoder actions, global
triggers-per-rotation (8), AML and trackball unchanged.

Test the pure accumulator with:
cc -std=c99 -Wall -Wextra -Werror tests/encoder_direct_math_test.c -o /tmp/encoder-direct-test && /tmp/encoder-direct-test

Flash matching firmware halves from a successful build and compare the
same application on the Mac. Test low and high speed, stop, reverse,
and horizontal scrolling. No settings reset is intended.
