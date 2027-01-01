#pragma once
#include <cstdint>
#include <string_view>

namespace input_fan {
enum class Speed : uint8_t { Off, Low, Medium, High };
enum class CommandType : uint8_t { SetSpeed, Status, Invalid, QueueFull };
struct Command {
    CommandType type;
    Speed speed = Speed::Off;
};
Command parseCommand(std::string_view input);

// Single owner at a time: the timer ISR or a task holding the timer lock.
// Times are unsigned microseconds. The board supplies one pulse per half-cycle.
class PhaseControl {
    bool sampled_ = false, previous_ = false, seen_ = false;
    uint32_t lastEdge_ = 0, started_ = 0;
    unsigned good_ = 0;
    Speed requested_ = Speed::Off;
public:
    bool synced() const { return good_ >= 6; }
    Speed target() const { return requested_; }
    Speed active(uint32_t now) const {
        return requested_ != Speed::Off && now - started_ < 2000000 ? Speed::High : requested_;
    }
    bool request(Speed speed, uint32_t now) {
        if (speed != Speed::Off && !synced()) return false;
        if (requested_ == Speed::Off) started_ = now;
        requested_ = speed;
        return true;
    }
    bool sample(bool level, uint32_t now) {
        const bool rising = sampled_ && level && !previous_;
        previous_ = level;
        sampled_ = true;
        const uint32_t interval = now - lastEdge_;
        if (seen_ && (interval > 10800 || (rising && interval < 9200))) {
            good_ = 0;
            seen_ = false;
            requested_ = Speed::Off; // require a new command after sync loss
        }
        if (rising) {
            if (seen_ && good_ < 6) ++good_;
            seen_ = true;
            lastEdge_ = now;
        }
        if (!synced() || requested_ == Speed::Off) return false;
        // Saturate the startup interval so micros() wrap cannot repeat the boost.
        if (now - started_ >= 2000000) started_ = now - 2000000;
        const Speed speed = active(now);
        // A longer high pulse also covers lagging motor current at startup.
        // Adjust the medium delay independently of the high pulse width.
        const uint32_t delayUs = speed == Speed::High ? 600 : speed == Speed::Medium ? 3000 : 3500;
        const uint32_t endUs = delayUs + (speed == Speed::High ? 2100 : 300);
        const uint32_t elapsed = now - lastEdge_;
        return elapsed >= delayUs && elapsed < endUs;
    }
};
}
