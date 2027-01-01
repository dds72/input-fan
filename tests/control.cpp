#include "FanControl.h"
#include <cassert>
#include <cstdio>
using namespace input_fan;

static void simulate(uint32_t base, Speed speed, unsigned phase) {
    PhaseControl fan;
    assert(!fan.request(speed, base));
    for (unsigned t=0; t<2200000; t+=100) {
        uint32_t now = base + t;
        bool output = fan.sample(t%10000<500,now);
        if(t==90000) assert(fan.request(speed,now));
        unsigned delay = t < 2090000 ? 600 : phase;
        unsigned width = delay == 600 ? 2100 : 300;
        bool pulse = t>=90000 && t%10000>=delay && t%10000<delay+width;
        assert(output==pulse);
    }
    assert(fan.active(base+2200000)==speed);
    assert(!fan.sample(false,base+2201000));
    assert(!fan.synced() && fan.target()==Speed::Off);
    for(unsigned t=2210000;t<=2310000;t+=100)
        assert(!fan.sample(t%10000<500, base+t));
    assert(fan.synced() && fan.target()==Speed::Off);
    assert(fan.request(speed,base+2310000));
    assert(fan.sample(false,base+2310600));
    assert(!fan.sample(true,base+2310700)); // early edge
    assert(!fan.synced() && fan.target()==Speed::Off);
}

int main() {
    assert(parseCommand("STATUS").type==CommandType::Status);
    assert(parseCommand("SPEED:0\r\n").speed==Speed::Off);
    assert(parseCommand("SPEED:3").speed==Speed::High);
    for(auto invalid: {"", "SPEED:4", "SPEED:-1", "SPEED:1x", "ON"})
        assert(parseCommand(invalid).type==CommandType::Invalid);
    simulate(0,Speed::Low,3500);
    simulate(UINT32_MAX-100000,Speed::Medium,2400);
    simulate(0,Speed::High,600);
    simulate(UINT32_MAX-2100100,Speed::High,600);
    PhaseControl f;
    for(unsigned t=0;t<100000;t+=100) assert(!f.sample(t%10000<500,t));
    assert(f.request(Speed::High,100000));
    assert(!f.sample(true,100000));
    assert(f.sample(false,100600));
    assert(f.sample(false,100900));
    assert(f.sample(false,102400));
    assert(f.request(Speed::Off,102401));
    assert(!f.sample(false,102500));
    puts("PASS parser, startup, presets, OFF, sync loss, noise, rollover");
}
