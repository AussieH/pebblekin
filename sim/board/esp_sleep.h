#pragma once
#include "Arduino.h"
enum esp_sleep_wakeup_cause_t { ESP_SLEEP_WAKEUP_UNDEFINED, ESP_SLEEP_WAKEUP_TIMER, ESP_SLEEP_WAKEUP_EXT0 };
extern esp_sleep_wakeup_cause_t wakeCause; extern uint64_t wakeTimer;
inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() { return wakeCause; }
inline void esp_sleep_enable_ext0_wakeup(int, int) {}
inline void esp_sleep_enable_timer_wakeup(uint64_t us) { wakeTimer = us; }
[[noreturn]] inline void esp_deep_sleep_start() { throw Slept{wakeTimer}; }
