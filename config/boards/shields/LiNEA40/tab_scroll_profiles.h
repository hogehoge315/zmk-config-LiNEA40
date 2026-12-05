#pragma once

/* Original 01 arming thresholds and 8 ms tick for every build. */
#ifndef TAB_SCROLL_PROFILE
#define TAB_SCROLL_PROFILE 2
#endif
#if TAB_SCROLL_PROFILE == 1
#define TAB_DECAY 978
#define TAB_FRICTION 100
#elif TAB_SCROLL_PROFILE == 2
#define TAB_DECAY 974
#define TAB_FRICTION 125
#elif TAB_SCROLL_PROFILE == 3
#define TAB_DECAY 970
#define TAB_FRICTION 160
#else
#error "Unknown Tab scroll profile"
#endif

#define TAB_COAST_PROPERTIES \
    decay-fast = <TAB_DECAY>; \
    decay-slow = <TAB_DECAY>; \
    decay-tail = <TAB_DECAY>; \
    friction = <TAB_FRICTION>; \
    start = <40>; \
    move = <80>; \
    min-events = <10>;
