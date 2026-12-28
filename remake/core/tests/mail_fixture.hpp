// For the core's tests: a letters layer in the format of letters.schema.json with the original's record numbers
// (docs/rom-facts.md, "Cartas (`ov018`)") and invented texts, prices and amounts. Nothing here comes from the ROM.
//   record n: "Letter n", but the offers' "Letter n: [5] for [4]"; found money n: 10 * (n - 184); species price 1000,
//   numemon 2000; a challenge asks for stage 3 up to rank 4 and 4 from there.
#pragma once

#include <string>

inline std::string letters_layer() {
    std::string s = R"({"layer": "base", "format": 1, "extractor": 8, "senders": ["Boss", "Boss 2", "Elder", "Keeper",
        "Ann", "Ben", "Cid", "Dot", "Eve", "Fay", "Gil", "Info"], "letters": [)";
    for (int n = 0; n < 200; n++) {
        const std::string k = std::to_string(n);
        const bool buy = n >= 94 && n <= 105, battle = n >= 123 && n <= 174, found = n >= 185 && n <= 195;
        const bool forced = n == 90 || n == 91 || n == 173 || (n >= 109 && n <= 116);
        std::string attachment;
        if (buy) attachment = R"({"kind": "buy", "value": 0})";
        if (found && n < 190) attachment = R"({"kind": "money", "value": )" + std::to_string(10 * (n - 184)) + "}";
        if (found && n >= 190) attachment = R"({"kind": "item", "value": 1})";
        if (n >= 109 && n <= 116) attachment = R"({"kind": "digimon", "value": 0})";
        if (battle) {
            const std::string fight = std::to_string(n < 173 ? 101 + (n - 123) : 151);
            attachment = R"({"kind": "battle", "value": )" + fight + R"(, "challenge": "challenge_)" + fight + "\"}";
        }
        s += (n ? ", " : "") + ("{\"record\": " + k) + ", \"sender\": " +
             (battle ? n >= 173 ? "1" : std::to_string(5 + (n - 123) / 10) : n <= 2 ? "0" : n <= 81 ? "3" : "12") +
             ", \"text\": \"Letter " + k + (buy ? ": [5] for [4]" : found ? ": [5] found [4]" : "") +
             "\", \"minutes\": " + (forced ? "0" : "360") + ", \"forced\": " + (forced ? "true" : "false") +
             (attachment.empty() ? "" : ", \"attachment\": " + attachment) + "}";
    }
    s += "], \"prices\": [";
    bool first = true;
    for (const char* id : {"botamon", "koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"}) {
        s += std::string(first ? "" : ", ") + "{\"species\": \"" + id + "\", \"price\": " +
             (std::string(id) == "numemon" ? "2000" : "1000") + "}";
        first = false;
    }
    return s + "], \"challenge_stages\": [3, 3, 3, 3, 3, 4, 4, 4, 4, 4]}";
}
