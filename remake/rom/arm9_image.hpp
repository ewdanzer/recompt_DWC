// Words, halfwords, bytes and NUL-terminated names of the ARM9 static image, by RAM address; nothing outside it.
#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

#include "ntr/rom.hpp"

namespace remake::rom {

class Arm9Image {
public:
    explicit Arm9Image(ntr::Arm9Image image) : image_(std::move(image)) {}

    bool contains(uint32_t address, uint32_t size = 1) const {
        return address >= image_.ram_addr && uint64_t(address - image_.ram_addr) + size <= image_.static_image.size();
    }

    uint8_t u8(uint32_t address) const { return at(address, 1)[0]; }
    uint16_t u16(uint32_t address) const {
        uint16_t v;
        std::memcpy(&v, at(address, 2), 2);
        return v;
    }
    uint32_t u32(uint32_t address) const {
        uint32_t v;
        std::memcpy(&v, at(address, 4), 4);
        return v;
    }
    int32_t s32(uint32_t address) const { return int32_t(u32(address)); }

    // Empty when it leaves the image, is longer than max_size or holds a byte that is not printable.
    std::string name(uint32_t address, size_t max_size = 32) const {
        std::string s;
        for (uint32_t a = address; contains(a) && s.size() <= max_size; a++) {
            const uint8_t c = image_.static_image[a - image_.ram_addr];
            if (c == 0) return s;
            if (c < 0x20 || c > 0x7E) return {};
            s.push_back(char(c));
        }
        return {};
    }

private:
    const uint8_t* at(uint32_t address, uint32_t size) const {
        if (!contains(address, size)) throw std::runtime_error("ARM9 read outside the image");
        return image_.static_image.data() + (address - image_.ram_addr);
    }

    ntr::Arm9Image image_;
};

}  // namespace remake::rom
