/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../src/encoder_direct_math.h"
int main(void) {
    for (int dir = -1; dir <= 1; dir += 2) {
        for (int units = 8; units <= 24; units += 4) {
            int64_t rem = 0;
            int32_t total = 0;
            for (int i = 1; i <= 24; i++) {
                int32_t out = encoder_direct_accumulate(&rem, dir * INT64_C(15000000), units);
                total += out;
                assert(total == dir * (i * units / 24));
                if (units == 12) assert(out == (i % 2 == 0 ? dir : 0));
            }
            assert(total == dir * units);
            assert(rem == 0);
        }
        int64_t rem = 0;
        assert(encoder_direct_accumulate(&rem, dir * INT64_C(45000000), 12) == dir);
        assert(encoder_direct_accumulate(&rem, dir * INT64_C(15000000), 12) == dir);
        assert(rem == 0);
    }
    return 0;
}
