#include "item_icons.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <stdexcept>
#include <string>

namespace remake::rom {
namespace {

// By the record's group. The table's names ("itemiconL") with _main, the upper screen's set.
constexpr std::array<const char*, 4> kSets = {"ui/itemcage_main", "ui/itemiconL_main", "ui/setting_obj_plug_main",
                                              "ui/cage_shop_icon_main"};

std::span<const uint8_t> file_of(const ntr::Rom& rom, const std::string& path) {
    const std::optional<ntr::NitroFile> f = rom.find_file(path);
    if (!f) throw std::runtime_error("not in the ROM: " + path);
    return rom.fat_file(f->id);
}

// `image` without the empty rows and columns round it.
Rgba8Image cut(const Rgba8Image& image) {
    int left = image.width, top = image.height, right = 0, bottom = 0;
    for (int y = 0; y < image.height; y++)
        for (int x = 0; x < image.width; x++)
            if (image.rgba[(size_t(y) * image.width + x) * 4 + 3]) {
                left = std::min(left, x), right = std::max(right, x + 1);
                top = std::min(top, y), bottom = std::max(bottom, y + 1);
            }
    if (right <= left) throw std::runtime_error("an item's icon is empty");
    Rgba8Image out;
    out.width = right - left;
    out.height = bottom - top;
    for (int y = top; y < bottom; y++) {
        const auto row = image.rgba.begin() + (ptrdiff_t(y) * image.width + left) * 4;
        out.rgba.insert(out.rgba.end(), row, row + out.width * 4);
    }
    return out;
}

Rgba8Image centred(const Rgba8Image& image, int width, int height) {
    Rgba8Image out;
    out.width = width;
    out.height = height;
    out.rgba.assign(size_t(width) * height * 4, 0);
    const int x = (width - image.width) / 2, y = (height - image.height) / 2;
    for (int row = 0; row < image.height; row++)
        std::copy_n(image.rgba.begin() + ptrdiff_t(row) * image.width * 4, image.width * 4,
                    out.rgba.begin() + (ptrdiff_t(y + row) * width + x) * 4);
    return out;
}

}  // namespace

std::vector<Rgba8Image> read_item_icons(const ntr::Rom& rom, const std::vector<ShopRecord>& records) {
    std::vector<SpriteSet> sets;
    for (const std::string stem : kSets)
        sets.push_back(decode_sprite(file_of(rom, stem + ".nclr"), file_of(rom, stem + ".ncbr"),
                                     file_of(rom, stem + ".ncer"), file_of(rom, stem + ".nanr")));
    std::vector<Rgba8Image> out;
    std::array<std::array<int, 2>, kSets.size()> size{};
    for (const ShopRecord& r : records) {
        const SpriteSet& set = sets.at(r.group);
        // the kinds count from 1 in the groups that have them
        const uint32_t sequence = r.sub ? r.sub - 1 : 0;
        const int cell = set.animations.at(sequence).frames.at(r.number).cell;
        out.push_back(cut(set.cells.at(size_t(cell))));
        size[r.group] = {std::max(size[r.group][0], out.back().width), std::max(size[r.group][1], out.back().height)};
    }
    for (size_t i = 0; i < out.size(); i++)
        out[i] = centred(out[i], size[records[i].group][0], size[records[i].group][1]);
    return out;
}

}  // namespace remake::rom
