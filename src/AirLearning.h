#pragma once
#include "AirImage.h"
#include <array>
#include <memory>

namespace AirImage {
// A moving-sample scan is optional. Images are in detector coordinates,
// grouped by incident energy. Never extrapolate to unmeasured energies.
struct MotionLibrary {
    int width = 0, height = 0, positions = 0, blocks = 0;
    std::vector<double> energyEv;
    std::vector<float> templates;
    bool interpolate(double eV, std::vector<double> &image) const;
};

class MotionTraining {
  public:
    MotionTraining(int width, int height, const std::vector<double> &energyEv,
                   const std::vector<double> &positions);
    void add(std::uint64_t index, const double *frame, int width, int height);
    MotionLibrary finish(const std::atomic_bool *cancel = nullptr) &&;

  private:
    MotionLibrary library_;
    std::vector<int> membership_, counts_;
    std::vector<float> sums_;
};

// Each frame has separate predictors for unprotected pixels, protected
// disks, and high-pass localization. The disk predictor trains on artificial
// holes elsewhere in the same image, using only exterior features.
using AirWeights = std::array<double, 12>;
struct LearnedFrame {
    static constexpr int minSamples = 4 * int(AirWeights{}.size());
    AirWeights nearWeights{}, holeWeights{}, locatorWeights{};
    int samples = 0, clipped = 0;
    double energyEv = 0., gridCorrelation = 0., gridGain = 0.;
    bool inRange = false;
};
struct LearningInfo {
    int radius = 0, protectedPeaks = 0, matchedFrames = 0, interpolationFrames = 0;
    std::uint64_t clippedReadings = 0;
    double ceiling = 0.;
    std::vector<unsigned> clippedHits;
    std::vector<LearnedFrame> fits;
    // A separate, short-range prediction suppresses streaks for localization.
    // Never use this high-pass image to measure or integrate a sample.
    std::vector<double> localization;
    // Bounded extra storage for per-frame quantitative export of short scans.
    std::vector<double> backgroundFrames, netFrames;
};
struct LearnedResult {
    Result field;
    LearningInfo info;
};

class LearnedReducer {
  public:
    LearnedReducer(const double *sum, int width, int height, std::uint64_t frameCount, Parameters parameters,
                   double ceiling = 0., const std::atomic_bool *cancel = nullptr);
    ~LearnedReducer();
    void add(std::uint64_t index, const double *frame, int width, int height, double energyEv = 0.,
             const MotionLibrary *library = nullptr, const std::atomic_bool *cancel = nullptr);
    LearnedResult finish(const double *rawSum, const std::atomic_bool *cancel = nullptr) &&;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace AirImage
