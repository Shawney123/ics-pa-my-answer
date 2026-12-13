#include <am.h>
#include <nemu.h>

static uint64_t boot;
static uint64_t now(void) {
    uint64_t hi = inl(RTC_ADDR + 4); // Reading high latches both halves.
    return (hi << 32) | inl(RTC_ADDR);
}
void __am_timer_init() { boot = now(); }

void __am_timer_uptime(AM_TIMER_UPTIME_T* uptime) { uptime->us = now() - boot; }

void __am_timer_rtc(AM_TIMER_RTC_T* rtc) {
    rtc->second = 0;
    rtc->minute = 0;
    rtc->hour = 0;
    rtc->day = 0;
    rtc->month = 0;
    rtc->year = 1900;
}
