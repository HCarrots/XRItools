#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

// Full-detector counts. No spectrum, energy axis, ROI list or calibration is
// used in this calculation. Coordinates refer to the original detector pixels.
namespace AirImage {
enum class Method { SumPlane, FrameDark, FrameRateDark, FrameLearned };
struct Parameters {
    int radius = 24;
    int guard = 5;
    double threshold = 6.;
    Method method = Method::SumPlane;
};
struct FrameInfo {
    std::uint64_t index = 0;
    int zeros = 0, darkZeros = 0;
    double input = 0., airlight = 0., meanTransmission = 1.;
    double rootOffset = 0., estimated = 0., residual = 0.;
};
struct Spot {
    double x = 0., y = 0.;
    double excess = 0.; // Smoothed peak height, relative to a local ring for frame methods
    double score = 0.;  // local contrast in noise units, not a significance test
};
struct Result {
    int width = 0, height = 0;
    std::vector<double> background, net, preview;
    std::vector<unsigned char> invalid, excluded;
    std::vector<Spot> spots;
    std::vector<FrameInfo> frames; // Processing order, including empty frames
    std::vector<double> radiance;  // Direct DCP only. Never used as detector net counts.
    double noise = 0.;
    int invalidCount = 0, excludedCount = 0, fallbackCount = 0;
};
Result estimate(const double *counts, int width, int height, Parameters options = {},
                const std::atomic_bool *cancel = nullptr);
} // namespace AirImage
