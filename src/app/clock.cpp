#include "clock.hpp"

#include <algorithm>
#include <cstdio>

namespace app {

bool parse_clock(const std::string& text, ntr::ClockTime& out) {
    ntr::ClockTime t;
    if (std::sscanf(text.c_str(), "%d-%d-%dT%d:%d:%d", &t.year, &t.month, &t.day, &t.hour, &t.minute, &t.second) != 6)
        return false;
    if (clock_text(t) != text) return false;  // trailing text, missing zeros
    if (t.year < 2000 || t.year > 2099 || t.month < 1 || t.month > 12) return false;
    const int february = t.year % 4 ? 28 : 29;  // right for all of 2000 to 2099
    const int days[12] = {31, february, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (t.day < 1 || t.day > days[t.month - 1]) return false;
    if (t.hour < 0 || t.hour > 23 || t.minute < 0 || t.minute > 59 || t.second < 0 || t.second > 59) return false;
    out = t;
    return true;
}

std::string clock_text(const ntr::ClockTime& t) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
    return buf;
}

ntr::ClockTime local_clock(std::time_t now) {
    std::tm tm{};
    if (!localtime_r(&now, &tm) || tm.tm_year < 100) return {};
    if (tm.tm_year > 199) return {2099, 12, 31, 23, 59, 59};
    return {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, std::min(tm.tm_sec, 59)};  // leap second
}

}  // namespace app
