// Training (docs/desenho-remake-ciclo-treino.md, "Treino"; docs/rom-facts.md, "Treino"): the gain step, what a session
// can change (the preview) and Farm::train.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

// The gain step of ov018:0x0211B77C: season 1 (summer) adds m.summer and a 0 then becomes -1; season 3 (winter) adds
// m.winter; level 1 multiplies by m.level1, level 2 by m.level2; then the variation jitter_draw - m.jitter (a draw of
// 0..2j-1, so -j..j-1) is added unless it is 0 or would make the amount 0. Without jitter the draw is 0.
int32_t modified_amount(int32_t amount, uint32_t season, uint32_t level, int32_t jitter_draw, const Modifier& m);
// The same step for a facility effect (ov018:0x0211C0EC): no 0 -> -1, and the variation is added even when it makes
// the amount 0.
int32_t modified_effect(int32_t amount, uint32_t season, uint32_t level, int32_t jitter_draw, const Modifier& m);
// One facility effect on the Digimon within its limits (ov018:0x0211C45C: HP from 1 to the maximum); what it moved.
int32_t apply_effect(Digimon& d, EffectKind kind, int32_t amount);

// What train() would refuse, None when it would train.
Refusal training_refusal(const Farm&, uint32_t digimon, std::string_view facility, const GrowthData&);

struct GainRange {
    Category category = Category::Virus;
    int32_t low = 0, high = 0;  // as applied: after the modifiers, every draw and the limits
};
struct EffectRange {
    EffectKind kind = EffectKind::Satiety;
    int32_t low = 0, high = 0;
};
struct OutcomePreview {
    uint32_t weight = 0;
    std::vector<GainRange> gains;
};
struct TrainingPreview {
    Refusal refusal = Refusal::None;  // what train would refuse; nothing else is filled then
    std::vector<OutcomePreview> outcomes;
    uint32_t fail_weight = 0;          // out of 100: the roll past the weights, which changes nothing
    std::vector<EffectRange> effects;  // over every outcome that trains
};
// What train(digimon, facility) can do from this farm, without changing it.
TrainingPreview preview(const Farm&, uint32_t digimon, std::string_view facility, const GrowthData&);

}  // namespace remake::core
