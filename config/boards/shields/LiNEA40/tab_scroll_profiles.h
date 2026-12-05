#pragma once

/* Build profiles 1/2, 3/4 and 5/6 share a decay curve.
 * Even profiles also arm on smaller, shorter flicks. */
#ifndef TAB_SCROLL_PROFILE
#define TAB_SCROLL_PROFILE 3
#endif
#if TAB_SCROLL_PROFILE < 1 || TAB_SCROLL_PROFILE > 6
#error "Unknown Tab scroll profile"
#endif

#if TAB_SCROLL_PROFILE <= 2
#define TAB_DECAY 978
#define TAB_FRICTION 100
#elif TAB_SCROLL_PROFILE <= 4
#define TAB_DECAY 990
#define TAB_FRICTION 35
#else
#define TAB_DECAY 995
#define TAB_FRICTION 18
#endif

#if TAB_SCROLL_PROFILE % 2 == 0
#define TAB_START 24
#define TAB_MOVE 48
#define TAB_EVENTS 5
#else
#define TAB_START 40
#define TAB_MOVE 80
#define TAB_EVENTS 10
#endif

#define TAB_COAST_PROPERTIES \
    decay-fast = <TAB_DECAY>; \
    decay-slow = <TAB_DECAY>; \
    decay-tail = <TAB_DECAY>; \
    friction = <TAB_FRICTION>; \
    start = <TAB_START>; \
    move = <TAB_MOVE>; \
    min-events = <TAB_EVENTS>;
