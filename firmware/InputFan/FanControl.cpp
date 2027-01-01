#include "FanControl.h"

namespace input_fan {

Command parseCommand(std::string_view input) {
    while (!input.empty() && (input.back() == '\r' || input.back() == '\n')) {
        input.remove_suffix(1);
    }

    if (input == "STATUS") {
        return {CommandType::Status};
    }
    if (input.size() == 7 && input.substr(0, 6) == "SPEED:" && input[6] >= '0' && input[6] <= '3') {
        return {CommandType::SetSpeed, static_cast<Speed>(input[6] - '0')};
    }
    return {CommandType::Invalid};
}

}
