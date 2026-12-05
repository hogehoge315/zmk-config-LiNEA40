#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/check.c" <<'C'
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <mach/mach_time.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

static volatile sig_atomic_t done;
static void stop(int sig) { (void)sig; done=1; }
static int horizontal, forward, pos, neg, run, longest;
static uint64_t last;
static mach_timebase_info_data_t timebase;

static void sample(void *ctx, IOReturn status, void *sender, IOHIDValueRef value) {
    if (status != kIOReturnSuccess) return;
    IOHIDElementRef e = IOHIDValueGetElement(value);
    uint32_t page = IOHIDElementGetUsagePage(e), usage = IOHIDElementGetUsage(e);
    if (IOHIDElementGetType(e) != kIOHIDElementTypeInput_Axis &&
        IOHIDElementGetType(e) != kIOHIDElementTypeInput_Misc) return;
    if (horizontal ? !(page==12 && usage==0x238) : !(page==1 && usage==0x38)) return;
    long delta = IOHIDValueGetIntegerValue(value);
    if (!delta) return;
    uint64_t now = IOHIDValueGetTimeStamp(value);
    double ms = last && now>=last ? (double)(now-last)*timebase.numer/timebase.denom/1e6 : 0;
    last=now;
    if (!forward) forward = delta>0 ? 1 : -1;
    int reverse = (delta>0 ? 1 : -1) != forward;
    if (reverse) { ++neg; if (++run > longest) longest=run; }
    else { ++pos; run=0; }
    printf("%s  delta=%+ld  間隔=%6.1f ms  逆連続=%d\n", reverse?"逆":"順",delta,ms,run);
}
int main(int argc, char **argv) {
    horizontal=argc==2 && !strcmp(argv[1],"h");
    if (argc>2 || (argc==2 && !horizontal && strcmp(argv[1],"v"))) {
        fprintf(stderr,"使い方: encoder-check [v|h]\n"); return 2;
    }
    mach_timebase_info(&timebase);
    IOHIDManagerRef m=IOHIDManagerCreate(NULL,0);
    const void *keys[]={CFSTR(kIOHIDProductKey)}, *vals[]={CFSTR("LiNEA40")};
    CFDictionaryRef match=CFDictionaryCreate(NULL,keys,vals,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    IOHIDManagerSetDeviceMatching(m,match);
    CFRelease(match);
    IOHIDManagerRegisterInputValueCallback(m,sample,NULL);
    IOHIDManagerScheduleWithRunLoop(m,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
    IOReturn rc=IOHIDManagerOpen(m,0);
    if (rc!=kIOReturnSuccess) {
        fprintf(stderr,"HIDを開けません (0x%x)。接続とターミナルの「入力監視」権限を確認してください。\n",rc);return 1;
    }
    CFSetRef devices=IOHIDManagerCopyDevices(m);
    if (!devices || !CFSetGetCount(devices)) {fprintf(stderr,"LiNEA40が見つかりません。接続を確認してください。\n");return 1;}
    CFRelease(devices);
    signal(SIGINT,stop); setvbuf(stdout,NULL,_IOLBF,0);
    printf("%sを監視中。最初の非ゼロ入力を順方向とします。一定方向に回し、Ctrl+Cで集計。\n",horizontal?"横":"縦");
    while(!done) CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.2,false);
    printf("\n順=%d  逆=%d  最長逆連続=%d（非ゼロHIDイベント）\n",pos,neg,longest);
    IOHIDManagerClose(m,0);CFRelease(m);return 0;
}
C
/usr/bin/clang "$tmp/check.c" -framework IOKit -framework CoreFoundation -o "$tmp/check"
"$tmp/check" "$@"
