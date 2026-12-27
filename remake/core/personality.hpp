// The personality that pulls the evolution (invented, after Survive's karma: docs/desenho-remake-personalidade.md): how
// a Digimon is treated makes it fierce or gentle, and its leaning eases the paths to one attribute.
#pragma once

#include <cstdint>
#include <optional>

#include "digimon.hpp"
#include "growth_data.hpp"
#include "species.hpp"

namespace remake::core {

inline constexpr uint32_t kPersonalityTop = 100;
inline constexpr uint32_t kLeanFrom = 40, kLeanLead = 20;
inline constexpr uint32_t kFierceWin = 8, kFierceLoss = 4, kFierceTired = 4, kTiredFrom = 50;
inline constexpr uint32_t kGentlePet = 6, kGentleCure = 8;

// What passes the top is taken from the other.
void grow_fierce(Digimon&, uint32_t amount);
void grow_gentle(Digimon&, uint32_t amount);
// Virus (fierce), Vaccine (gentle), Data (both), or nothing yet.
std::optional<Attribute> leaning(const Digimon&);
// Whether its leaning pulls it to `target` along `path` (never a default path).
bool pulled(const Digimon&, const Evolution& path, const Species& target);
// The requirement as a pulled Digimon meets it: affinity and battles at three quarters, rounded up.
Requirement eased(Requirement);

}  // namespace remake::core
