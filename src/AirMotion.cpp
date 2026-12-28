#include "AirLearning.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace AirImage {
namespace {
// Setpoints are exact on the beamline. The tolerance below is ONLY for
// matching a target readback to an endpoint, never for pooling positions.
constexpr double endpointTolerance = .015;
constexpr std::size_t budget = 192 * 1024 * 1024 / sizeof(float);

std::vector<double> levels(std::vector<double> values) {
    for (double v : values)
        if (!std::isfinite(v))
            throw std::invalid_argument("Non-finite motion-scan setpoint");
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    return values;
}
} // namespace

MotionTraining::MotionTraining(int width, int height, const std::vector<double> &energyEv,
                               const std::vector<double> &positions) {
    if (width < 4 || height < 4 || width > 2048 || height > 2048 || positions.empty() ||
        energyEv.size() != positions.size() || energyEv.size() > 100000)
        throw std::invalid_argument("Expected a motion scan with energy and position per frame");
    auto &lib = library_;
    lib.width = width;
    lib.height = height;
    lib.energyEv = levels(energyEv);
    const auto x = levels(positions);
    lib.positions = int(x.size());
    if (lib.energyEv.front() <= 0. || x.size() < 7 || lib.energyEv.size() * x.size() != energyEv.size())
        throw std::invalid_argument(
            "Training requires one complete energy scan per stage position (at least seven positions)");
    const auto pixels = std::size_t(width) * height * lib.energyEv.size();
    lib.blocks = std::min({21, lib.positions, int(budget / pixels)});
    if (lib.blocks % 2 == 0)
        --lib.blocks;
    if (lib.blocks < 7)
        throw std::invalid_argument("Motion scan exceeds the template memory limit");
    std::vector<bool> seen(positions.size());
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const int j = int(std::lower_bound(x.begin(), x.end(), positions[i]) - x.begin());
        const auto k =
            std::lower_bound(lib.energyEv.begin(), lib.energyEv.end(), energyEv[i]) - lib.energyEv.begin();
        const auto cell = k * x.size() + j;
        if (seen[cell])
            throw std::invalid_argument("Duplicate energy/position pair in motion scan");
        seen[cell] = true;
        membership_.push_back(int(k) * lib.blocks + j * lib.blocks / lib.positions);
    }
    sums_.resize(pixels * lib.blocks);
    counts_.resize(lib.energyEv.size() * lib.blocks);
}

void MotionTraining::add(std::uint64_t index, const double *frame, int width, int height) {
    if (!frame || width != library_.width || height != library_.height || index >= membership_.size() ||
        membership_[index] < 0)
        throw std::invalid_argument("Training frames do not match the motion grid or detector");
    const int cell = membership_[index], n = width * height;
    membership_[index] = -1;
    auto *dst = sums_.data() + std::size_t(cell) * n;
    bool any = false;
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(frame[i]) || frame[i] < 0. || frame[i] > 1.e20)
            throw std::invalid_argument("Expected finite non-negative motion-scan counts");
        any |= frame[i] > 0.;
        dst[i] += float(frame[i]);
    }
    counts_[cell] += any;
}

MotionLibrary MotionTraining::finish(const std::atomic_bool *cancel) && {
    auto &lib = library_;
    if (std::any_of(membership_.begin(), membership_.end(), [](int k) { return k >= 0; }) ||
        std::find(counts_.begin(), counts_.end(), 0) != counts_.end())
        throw std::invalid_argument("Missing training frames or empty position block");
    const int n = lib.width * lib.height;
    lib.templates.resize(n * lib.energyEv.size());
    // The blockwise median is the L1 fit of the stationary image. Adjacent
    // positions are kept together so moving foci contaminate few blocks.
    std::array<float, 21> sample{};
    for (std::size_t k = 0; k < lib.energyEv.size(); ++k) {
        for (int p = 0; p < n; ++p) {
            if (p % 2048 == 0 && cancel && cancel->load())
                throw std::runtime_error("Cancelled");
            for (int b = 0; b < lib.blocks; ++b) {
                const auto cell = k * lib.blocks + b;
                sample[b] = sums_[cell * n + p] / float(counts_[cell]);
            }
            auto mid = sample.begin() + lib.blocks / 2;
            std::nth_element(sample.begin(), mid, sample.begin() + lib.blocks);
            lib.templates[k * n + p] = *mid;
        }
    }
    return std::move(lib);
}

bool MotionLibrary::interpolate(double eV, std::vector<double> &image) const {
    if (energyEv.empty() || !std::isfinite(eV) || eV < energyEv.front() - endpointTolerance ||
        eV > energyEv.back() + endpointTolerance)
        return false;
    const auto hi = std::min<std::size_t>(
        std::lower_bound(energyEv.begin(), energyEv.end(), eV) - energyEv.begin(), energyEv.size() - 1);
    const auto lo = hi > 0 ? hi - 1 : hi;
    // Do not bridge a missing part of a scan, even between two valid endpoints.
    const double gap = energyEv[hi] - energyEv[lo];
    if (gap > 1. && std::min(std::abs(eV - energyEv[lo]), std::abs(eV - energyEv[hi])) > endpointTolerance)
        return false;
    const double alpha = gap > 0. ? std::clamp((eV - energyEv[lo]) / gap, 0., 1.) : 0.;
    const int n = width * height;
    if (n <= 0 || templates.size() != energyEv.size() * n)
        throw std::invalid_argument("Invalid motion library shape");
    image.resize(n);
    for (int p = 0; p < n; ++p)
        image[p] = (1. - alpha) * templates[lo * n + p] + alpha * templates[hi * n + p];
    return true;
}
} // namespace AirImage
