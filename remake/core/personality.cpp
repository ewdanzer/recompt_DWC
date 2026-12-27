#include "personality.hpp"

#include <algorithm>

namespace remake::core {

namespace {

void grow(uint32_t& one, uint32_t& other, uint32_t amount) {
    const uint32_t sum = one + amount;
    one = std::min(sum, kPersonalityTop);
    other -= std::min(other, sum - one);
}

}  // namespace

void grow_fierce(Digimon& d, uint32_t amount) { grow(d.fierce, d.gentle, amount); }
void grow_gentle(Digimon& d, uint32_t amount) { grow(d.gentle, d.fierce, amount); }

std::optional<Attribute> leaning(const Digimon& d) {
    if (d.fierce >= kLeanFrom && d.fierce >= d.gentle + kLeanLead) return Attribute::Virus;
    if (d.gentle >= kLeanFrom && d.gentle >= d.fierce + kLeanLead) return Attribute::Vaccine;
    if (d.fierce >= kLeanFrom && d.gentle >= kLeanFrom) return Attribute::Data;
    return std::nullopt;
}

bool pulled(const Digimon& d, const Evolution& path, const Species& target) {
    const auto to = leaning(d);
    return to && !path.is_default && target.attribute == to;
}

Requirement eased(Requirement r) {
    if ((r.kind == Requirement::Affinity || r.kind == Requirement::Battles) && r.value > 0)
        r.value = int32_t((int64_t(r.value) * 3 + 3) / 4);
    return r;
}

}  // namespace remake::core
