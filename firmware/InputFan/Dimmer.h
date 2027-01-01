#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
#include "FanControl.h"

namespace input_fan {
constexpr gpio_num_t Trigger = GPIO_NUM_5;
constexpr gpio_num_t ZeroCross = GPIO_NUM_4;
static portMUX_TYPE timerLock = portMUX_INITIALIZER_UNLOCKED;
static PhaseControl phase;

// Read the actual pad before each update. This also captures a stuck HIGH
// when the controller is requesting OFF. No diagnostic ever drives a pulse.
struct Measurements {
    uint32_t samples, requestedHigh, observedHigh, zcHigh;
};
static Measurements counters{};

static Measurements takeMeasurements() {
    portENTER_CRITICAL(&timerLock);
    Measurements result = counters;
    counters = {};
    portEXIT_CRITICAL(&timerLock);
    return result;
}

static void ARDUINO_ISR_ATTR tick() {
    portENTER_CRITICAL_ISR(&timerLock);
    bool zc = gpio_get_level(ZeroCross);
    counters.samples++;
    counters.observedHigh += gpio_get_level(Trigger);
    counters.zcHigh += zc;
    bool gate = phase.sample(zc, micros());
    counters.requestedHigh += gate;
    gpio_set_level(Trigger, gate);
    portEXIT_CRITICAL_ISR(&timerLock);
}

static bool beginDimmer() {
    gpio_set_level(Trigger, 0);
    pinMode(Trigger, OUTPUT);
    gpio_set_level(Trigger, 0);
    if (gpio_input_enable(Trigger) != ESP_OK) return false;
    pinMode(ZeroCross, INPUT_PULLUP);
    hw_timer_t *timer = timerBegin(1000000);
    if (!timer) return false;
    timerAttachInterrupt(timer, tick);
    timerAlarm(timer, 100, true, 0);
    return true;
}

static bool setSpeed(Speed speed) {
    portENTER_CRITICAL(&timerLock);
    bool accepted = phase.request(speed, micros());
    if (speed == Speed::Off) gpio_set_level(Trigger, 0);
    portEXIT_CRITICAL(&timerLock);
    return accepted;
}

struct State { Speed active, target; bool synced; };
static State snapshot() {
    portENTER_CRITICAL(&timerLock);
    State state{phase.active(micros()), phase.target(), phase.synced()};
    portEXIT_CRITICAL(&timerLock);
    return state;
}
}
