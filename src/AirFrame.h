#pragma once
#include "AirImage.h"

namespace AirImage {
namespace detail {
// Shared detector checks and display-only filtering. A learned model builds
// its own exclusion mask after inspecting the sum, before visiting the frames.
double inspectSum(Result &out, const double *counts, const std::atomic_bool *cancel);
std::vector<double> locator(const Result &out, const double *counts, const std::atomic_bool *cancel);
void finishMarkers(Result &out, const double *rawSum, double typical, double threshold,
                   const std::atomic_bool *cancel, const std::vector<double> *locatorInput = nullptr);
} // namespace detail

// Frame-local dark-channel processing. The only state passed between frames
// consists of accumulated output images and diagnostics, never a fitted model.
class FrameReducer {
  public:
    static constexpr int patchRadius = 7, rateRadius = 4, guideRadius = 20, tileSide = 16;
    static constexpr double omega = .95, epsilon = .001, tFloor = .1;

    explicit FrameReducer(Method method);
    void add(std::uint64_t index, const double *counts, int width, int height,
             const std::atomic_bool *cancel = nullptr);
    // Raw sum is used only to flag bad pixels and estimate noise for the preview/markers.
    Result finish(const double *rawSum, double threshold = 6., const std::atomic_bool *cancel = nullptr) &&;

  private:
    const Method method_;
    Result sum_;
};
} // namespace AirImage
