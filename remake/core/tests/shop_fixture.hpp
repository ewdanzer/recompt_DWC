// For the core's shop tests: a shop layer in the format of shop.schema.json with a record for every index the remake's
// items.json names, with invented names, prices and unlocks. Nothing here comes from the ROM.
//   record k: "Item k", price 10 + k, none at the start, 99 at most up to 49 and 1 from there, always on sale; but
//   17 (shot_b) opens at rank 2, 24 (shot_burst_a) with title_0, 19 (rapid_shot_b) with a password.
#pragma once

#include <string>

inline std::string shop_base_layer(int records = 82) {
    std::string s = R"({"layer": "base", "format": 1, "extractor": 7, "records": [)";
    for (int k = 0; k < records; k++) {
        const std::string n = std::to_string(k);
        const std::string unlock = k == 17   ? R"({"kind": "rank", "value": 2})"
                                   : k == 24 ? R"({"kind": "title", "value": 0, "title": "title_0"})"
                                   : k == 19 ? R"({"kind": "password", "value": 5})"
                                             : R"({"kind": "always", "value": 0})";
        s += (k ? ", " : "") + ("{\"index\": " + n) + ", \"group\": 1, \"sub\": 0, \"number\": " + n +
             ", \"name\": \"Item " + n + "\", \"price\": " + std::to_string(10 + k) + ", \"start\": 0, \"max\": " +
             (k < 50 ? "99" : "1") + ", \"unlock\": " + unlock + "}";
    }
    return s + "]}";
}
