/* SPDX-License-Identifier: MIT */
#ifndef ENCODER_DIRECT_MATH_H
#define ENCODER_DIRECT_MATH_H
#include <stdint.h>
#define ENCODER_TURN_UDEG INT64_C(360000000)
/* The remainder is in microdegrees multiplied by wheel units/turn.
 * Never round each sample separately. No movement without a new sample. */
static inline int32_t encoder_direct_accumulate(int64_t *remainder,
                                                int64_t signed_angle_udeg,
                                                int32_t units_per_turn) {
    *remainder += signed_angle_udeg * units_per_turn;
    int32_t whole = (int32_t)(*remainder / ENCODER_TURN_UDEG);
    *remainder -= (int64_t)whole * ENCODER_TURN_UDEG;
    return whole;
}
#endif
