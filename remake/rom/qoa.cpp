#include "qoa.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace remake::rom {
namespace {

// The format's constants (qoaformat.org/qoa-specification.pdf).
constexpr int kSlice = 20, kFrameSlices = 256, kFrame = kSlice * kFrameSlices, kTaps = 4;
constexpr std::array<double, 8> kSteps = {0.75, -0.75, 2.5, -2.5, 4.5, -4.5, 7.0, -7.0};
constexpr std::array<int, 17> kNearest = {7, 7, 7, 5, 5, 3, 3, 1, 0, 0, 2, 2, 4, 4, 6, 6, 6};  // -8..8 -> code

struct Tables {
    int factor[16];
    int residual[16][8];
};

const Tables& tables() {
    static const Tables t = [] {
        Tables x{};
        for (int s = 0; s < 16; s++) {
            x.factor[s] = int(std::lround(std::pow(s + 1, 2.75)));
            for (size_t c = 0; c < 8; c++) {
                const double v = x.factor[s] * kSteps[c];
                x.residual[s][c] = int(v < 0 ? std::ceil(v - 0.5) : std::floor(v + 0.5));
            }
        }
        return x;
    }();
    return t;
}

struct Predictor {
    int history[kTaps] = {0, 0, 0, 0};
    int weights[kTaps] = {0, 0, -(1 << 13), 1 << 14};

    int predict() const {
        int p = 0;
        for (int i = 0; i < kTaps; i++) p += weights[i] * history[i];
        return p >> 13;
    }
    void update(int sample, int residual) {
        const int delta = residual >> 4;
        for (int i = 0; i < kTaps; i++) weights[i] += history[i] < 0 ? -delta : delta;
        for (int i = 0; i + 1 < kTaps; i++) history[i] = history[i + 1];
        history[kTaps - 1] = sample;
    }
};

int divide(int v, int factor) {
    const int n = (std::abs(v) + factor / 2) / factor;
    return v < 0 ? -n : n;
}

void put(std::vector<uint8_t>& out, uint64_t v, int bytes) {
    for (int i = bytes - 1; i >= 0; i--) out.push_back(uint8_t(v >> (8 * i)));
}

}  // namespace

std::vector<uint8_t> qoa_encode(std::span<const int16_t> samples, int channels, int rate) {
    const Tables& t = tables();
    const size_t total = samples.size() / size_t(channels);
    std::vector<uint8_t> out;
    put(out, 0x716F6166, 4);
    put(out, total, 4);
    std::vector<Predictor> state(static_cast<size_t>(channels));
    std::vector<int> previous(size_t(channels), 0);
    for (size_t first = 0; first < total; first += size_t(kFrame)) {
        const size_t count = std::min<size_t>(size_t(kFrame), total - first), slices = (count + kSlice - 1) / kSlice;
        put(out, uint64_t(channels), 1);
        put(out, uint64_t(rate), 3);
        put(out, count, 2);
        put(out, 8 + size_t(channels) * (16 + 8 * slices), 2);
        for (Predictor& p : state) {
            // The weights may not grow without bound: past this size the format's encoder starts them again.
            int64_t power = 0;
            for (int w : p.weights) power += int64_t(w) * w;
            if (power > 0x2FFFFFFF) p = [&] {
                Predictor q;
                std::copy_n(p.history, kTaps, q.history);
                return q;
            }();
            for (int h : p.history) put(out, uint16_t(h), 2);
            for (int w : p.weights) put(out, uint16_t(w), 2);
        }
        for (size_t at = 0; at < count; at += kSlice) {
            const size_t n = std::min<size_t>(kSlice, count - at);
            for (int c = 0; c < channels; c++) {
                uint64_t best = 0;
                int64_t best_error = INT64_MAX;
                int best_factor = 0;
                Predictor after;
                for (int k = 0; k < 16; k++) {  // the last slice's factor first: it is most often the best again
                    const int s = (k + previous[size_t(c)]) & 15;
                    Predictor p = state[size_t(c)];
                    uint64_t slice = uint64_t(s);
                    int64_t error = 0;
                    for (size_t i = 0; i < n && error < best_error; i++) {
                        const int sample = samples[(first + at + i) * size_t(channels) + size_t(c)], predicted = p.predict();
                        const int scaled = std::clamp(divide(sample - predicted, t.factor[s]), -8, 8);
                        const int code = kNearest[size_t(scaled + 8)], residual = t.residual[s][code];
                        const int got = std::clamp(predicted + residual, -32768, 32767);
                        error += int64_t(sample - got) * (sample - got);
                        p.update(got, residual);
                        slice = slice << 3 | uint64_t(code);
                    }
                    if (error < best_error) {
                        best_error = error;
                        best = slice << (3 * (kSlice - n));
                        best_factor = s;
                        after = p;
                    }
                }
                state[size_t(c)] = after;
                previous[size_t(c)] = best_factor;
                put(out, best, 8);
            }
        }
    }
    return out;
}

std::vector<int16_t> qoa_decode(std::span<const uint8_t> file) {
    const Tables& t = tables();
    size_t at = 0;
    const auto take = [&](int bytes) {
        if (at + size_t(bytes) > file.size()) throw std::runtime_error("qoa: cut short");
        uint64_t v = 0;
        while (bytes--) v = v << 8 | file[at++];
        return v;
    };
    if (take(4) != 0x716F6166) throw std::runtime_error("qoa: not a file");
    const size_t total = take(4);
    std::vector<int16_t> out;
    size_t done = 0;
    while (done < total) {
        const size_t channels = take(1);
        take(3);
        const size_t count = take(2);
        take(2);
        if (!channels || !count) throw std::runtime_error("qoa: an empty frame");
        std::vector<Predictor> state(channels);
        for (Predictor& p : state) {
            for (int& h : p.history) h = int16_t(take(2));
            for (int& w : p.weights) w = int16_t(take(2));
        }
        out.resize((done + count) * channels);
        for (size_t i = 0; i < count; i += kSlice)
            for (size_t c = 0; c < channels; c++) {
                const uint64_t slice = take(8);
                const size_t s = slice >> 60;
                for (size_t k = 0; k < kSlice && i + k < count; k++) {
                    const int residual = t.residual[s][slice >> (57 - 3 * k) & 7];
                    const int sample = std::clamp(state[c].predict() + residual, -32768, 32767);
                    out[(done + i + k) * channels + c] = int16_t(sample);
                    state[c].update(sample, residual);
                }
            }
        done += count;
    }
    return out;
}

}  // namespace remake::rom
