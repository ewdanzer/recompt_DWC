// read_farm: the farm's state read out of the recompiled game's main RAM (docs/rom-facts.md, "Farm state").
//   test_farm_snapshot                 synthetic RAM: every field, an empty farm, two Digimon
//   test_farm_snapshot --dump FILE     the real RAM of the slice save at frame 1951 (remake/oracle/tests/farm_oracle.sh)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "farm_snapshot.hpp"

using namespace remake::oracle;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

constexpr uint32_t kBase = 0x02000000;

struct FakeRam {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(4 * 1024 * 1024);
    void u32(uint32_t address, uint32_t value) { std::memcpy(&bytes[address - kBase], &value, 4); }
    void str(uint32_t address, const char* s) { std::memcpy(&bytes[address - kBase], s, std::strlen(s) + 1); }
};

// A farm with `count` Digimon in the list; the first record holds the values the checks expect.
FakeRam make_farm(uint32_t count) {
    FakeRam ram;
    const uint32_t state = 0x021CFB00, list = 0x021DA2A0, record = 0x021EDCC4;
    ram.u32(0x0210CEB0, 3);       // scene: base
    ram.u32(0x02112518, 2000);    // minutes since the start of the year
    ram.u32(0x02103468, state);
    ram.u32(state + 0x08, 1);     // year
    ram.u32(state + 0x1574, 12345);  // money
    ram.u32(state + 0x1B98, 9);   // days
    ram.u32(0x0211247C, list);
    ram.u32(list + 0x04, count);
    ram.u32(list + 0x0C, record);
    const uint32_t species = 27, entry = 0x020C1978 + 0x84 * species;
    ram.u32(entry + 0x00, 0x020D0000);
    ram.u32(entry + 0x04, 0x020D0010);
    ram.u32(entry + 0x0C, 2);     // stage: Baby II
    ram.str(0x020D0000, "PYOKOMON");
    ram.str(0x020D0010, "m108_pyokomon");
    ram.u32(record + 0x00, species);
    ram.u32(record + 0x08, 7);    // satiety
    const uint32_t stats[8] = {300, 20, 350, 25, 40, 41, 42, 43};
    for (int i = 0; i < 8; i++) ram.u32(record + 0x58 + 4 * i, stats[i]);
    ram.u32(record + 0x13C, 1);   // injured
    ram.u32(record + 0x140, 0);   // sick
    ram.u32(record + 0x144, 1);   // near death
    return ram;
}

void test_one_digimon() {
    FakeRam ram = make_farm(1);
    DumpReader reader(ram.bytes);
    FarmSnapshot s = read_farm(reader, 77);
    CHECK(s.frame == 77);
    CHECK(s.scene == 3);
    CHECK(s.minutes == 2000);
    CHECK(s.year == 1);
    CHECK(s.money == 12345);
    CHECK(s.days == 9);
    CHECK(s.digimon.size() == 1);
    if (s.digimon.empty()) return;
    const DigimonState& d = s.digimon[0];
    CHECK(d.species == 27);
    CHECK(d.name == "PYOKOMON");
    CHECK(d.sprite_base == "m108_pyokomon");
    CHECK(d.stage == 2);
    CHECK(d.satiety == 7);
    CHECK(d.hp == 300 && d.tp == 20 && d.max_hp == 350 && d.max_tp == 25);
    CHECK(d.attack == 40 && d.defense == 41 && d.wisdom == 42 && d.speed == 43);
    CHECK(d.injured && !d.sick && d.near_death);
}

void test_empty_farm() {
    FakeRam ram = make_farm(0);
    DumpReader reader(ram.bytes);
    CHECK(read_farm(reader, 1).digimon.empty());
}

void test_two_digimon_reads_the_first() {
    FakeRam ram = make_farm(2);
    DumpReader reader(ram.bytes);
    FarmSnapshot s = read_farm(reader, 1);
    CHECK(s.digimon.size() == 1);  // the stride between records is not known yet (docs/rom-facts.md)
    CHECK(!s.digimon.empty() && s.digimon[0].name == "PYOKOMON");
}

void test_out_of_range_read_is_empty() {
    FakeRam ram = make_farm(1);
    DumpReader reader(ram.bytes);
    CHECK(reader.read(0x01FFFFFC, 4).empty());
    CHECK(reader.read(0x023FFFFE, 4).empty());
    CHECK(reader.read(0x023FFFFC, 4).size() == 4);
}

// The slice save, continued to the base (tests/scenarios/continue_to_base.txt), RAM after frame 1951.
void test_slice_dump(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(bytes.size() == 4 * 1024 * 1024);
    if (bytes.size() != 4 * 1024 * 1024) return;
    DumpReader reader(std::move(bytes));
    FarmSnapshot s = read_farm(reader, 1951);
    std::printf("scene %u minutes %u year %u money %u days %u digimon %zu\n", s.scene, s.minutes, s.year, s.money,
                s.days, s.digimon.size());
    CHECK(s.scene == 3);
    CHECK(s.minutes == 530);
    CHECK(s.digimon.size() == 1);
    if (s.digimon.empty()) return;
    const DigimonState& d = s.digimon[0];
    std::printf("species %u %s %s stage %u satiety %u hp %u/%u tp %u/%u atk %u def %u wis %u spd %u\n", d.species,
                d.name.c_str(), d.sprite_base.c_str(), d.stage, d.satiety, d.hp, d.max_hp, d.tp, d.max_tp, d.attack,
                d.defense, d.wisdom, d.speed);
    CHECK(d.species == 14);
    CHECK(d.name == "BOTAMON");
    CHECK(d.sprite_base == "m007_botamon");
    CHECK(d.stage == 1);
    CHECK(d.satiety == 4);
    CHECK(d.hp == 320 && d.max_hp == 320 && d.tp == 11 && d.max_tp == 11);
    CHECK(d.attack == 10 && d.defense == 11 && d.wisdom == 11 && d.speed == 11);
    CHECK(!d.injured && !d.sick && !d.near_death);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--dump") == 0) {
        test_slice_dump(argv[2]);
    } else {
        test_one_digimon();
        test_empty_farm();
        test_two_digimon_reads_the_first();
        test_out_of_range_read_is_empty();
    }
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("farm snapshot: all checks passed\n");
    return 0;
}
