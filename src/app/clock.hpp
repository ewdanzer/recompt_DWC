// The DS's clock at power-on.
#pragma once

#include <ctime>
#include <string>

#include "ntr/runtime.hpp"

namespace app {

// "YYYY-MM-DDTHH:MM:SS", a date and time that exist, from 2000 to 2099 (the range of the DS's clock).
bool parse_clock(const std::string& text, ntr::ClockTime& out);
std::string clock_text(const ntr::ClockTime& t);

// The PC's local time at `now`, held to the DS's range.
ntr::ClockTime local_clock(std::time_t now);

}  // namespace app
