#include "letter_tables.hpp"

#include <stdexcept>

#include "arm9_image.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace json = remake::core::json;

namespace {

constexpr uint32_t kLetters = 0x020F1B94, kLetterSize = 0x18, kLetterCount = 200;
constexpr uint32_t kAttachments = 0x020F2E6C, kAttachmentSize = 0x1C, kAttachmentCount = 86;
constexpr uint32_t kSenders = 12;                                 // the texts 1..12
constexpr uint32_t kPrices = 0x020C19F8, kSpeciesSize = 0x84;     // the species record's +0x80
constexpr uint32_t kRanks = 0x020E3230, kRankSize = 0x24, kRankStage = 0x1C;  // ov018:0x0212D96C
const char* const kKinds[] = {"buy", "battle", "digimon", "item", "money", "food"};

}  // namespace

std::string one_line(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '\\') {
            if (i + 1 < text.size() && text[i + 1] == 'n') i++;
            c = ' ';
        } else if (c == '\n' || c == '\r') {
            c = ' ';
        }
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::vector<Attachment> read_attachments(const ntr::Rom& rom) {
    const Arm9Image image(rom.load_arm9());
    std::vector<Attachment> out;
    for (uint32_t k = 0; k < kAttachmentCount; k++) {
        const uint32_t a = kAttachments + kAttachmentSize * k;
        const uint32_t kind = image.u32(a);
        if (kind > Attachment::Food) throw std::runtime_error("letters: an attachment's kind out of range");
        out.push_back({Attachment::Kind(kind), image.s32(a + 0x10), image.s32(a + 0x14)});
    }
    return out;
}

LetterTables read_letters(const ntr::Rom& rom, const std::vector<SpeciesEntry>& species) {
    const Arm9Image image(rom.load_arm9());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/mail_text_txt.dat");
    const std::vector<Attachment> attachments = read_attachments(rom);
    LetterTables out;
    for (uint32_t k = 1; k <= kSenders; k++) out.senders.push_back(one_line(text.at(k)));
    for (uint32_t n = 0; n < kLetterCount; n++) {
        const uint32_t a = kLetters + kLetterSize * n;
        LetterRecord r;
        r.index = n;
        r.sender = image.u32(a);
        r.text = one_line(text.at(image.u32(a + 0x04)));
        r.forced = image.u32(a + 0x08) != 0;
        r.minutes = image.u32(a + 0x0C);
        if (int32_t(r.minutes) < 0) r.minutes = 0;  // records 0 and 1, the tutorial's
        if (r.sender > kSenders) throw std::runtime_error("letters: a sender out of range");
        if (const int32_t k = image.s32(a + 0x10); k >= 0) r.attachment = attachments.at(size_t(k));
        out.letters.push_back(std::move(r));
    }
    for (const SpeciesEntry& s : species) out.prices.push_back(image.u32(kPrices + kSpeciesSize * s.index));
    for (uint32_t r = 0; r < out.challenge_stages.size(); r++)
        out.challenge_stages[r] = image.u32(kRanks + kRankSize * r + kRankStage);
    return out;
}

std::string letters_layer_json(const LetterTables& t, const std::vector<SpeciesEntry>& species) {
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& e : species) names.emplace_back(e.name, e.index);
    const std::vector<std::string> ids = core::base_ids(names);
    json::Value v = json::Value::object();
    v.set("layer", "base");
    v.set("format", int64_t(1));
    v.set("extractor", int64_t(kBaseLayerExtractor));
    json::Value senders = json::Value::array();
    for (const std::string& s : t.senders) senders.push(s);
    v.set("senders", senders);
    json::Value letters = json::Value::array();
    for (const LetterRecord& r : t.letters) {
        json::Value o = json::Value::object();
        o.set("record", int64_t(r.index));
        o.set("sender", int64_t(r.sender));
        o.set("text", r.text);
        o.set("minutes", int64_t(r.minutes));
        o.set("forced", r.forced);
        if (r.attachment) {
            json::Value a = json::Value::object();
            a.set("kind", kKinds[r.attachment->kind]);
            a.set("value", int64_t(r.attachment->value));
            if (r.attachment->kind == Attachment::Battle)
                a.set("challenge", "challenge_" + std::to_string(r.attachment->value));
            o.set("attachment", a);
        }
        letters.push(o);
    }
    v.set("letters", letters);
    json::Value prices = json::Value::array();
    for (size_t i = 0; i < species.size(); i++) {
        json::Value o = json::Value::object();
        o.set("species", ids[i]);
        o.set("price", int64_t(t.prices.at(i)));
        prices.push(o);
    }
    v.set("prices", prices);
    json::Value stages = json::Value::array();
    for (const uint32_t s : t.challenge_stages) stages.push(int64_t(s));
    v.set("challenge_stages", stages);
    return json::write(v);
}

}  // namespace remake::rom
