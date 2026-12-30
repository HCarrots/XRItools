#pragma once

#include <QString>
#include <QVector>
#include <limits>
#include <optional>

namespace compare {
struct Range {
    double low = 280;
    double high = 310;
    bool valid() const;
};

// EdgeStep and MeanJump preserve the two older algorithms on project load.
enum class NormalizationMode { None, Area, Peak, EdgeJump, EdgeStep, MeanJump };
struct Normalization {
    NormalizationMode mode = NormalizationMode::Area;
    bool percent = false;
    Range edge{280, 285};
    bool baselineEnabled = false;
    Range baseline{280, 285};
    std::optional<Range> preEdge, postEdge;
    std::optional<double> e0;     // eV on the shifted axis, empty = per spectrum
    std::optional<int> postOrder; // degree of the pre-subtracted fit, empty = automatic
    bool larchSampling = false;

    Range preRange(Range window) const;
    Range postRange(Range window) const;
    bool jump() const { return mode == NormalizationMode::EdgeJump || mode == NormalizationMode::MeanJump; }
    bool useBaseline() const { return baselineEnabled && mode != NormalizationMode::EdgeJump; }
};

struct EdgeFit {
    double e0 = 0;
    double preAtE0 = 0, preSlope = 0;
    // Polynomial fitted to I - pre, in powers of (E - E0).
    double jump = 0, slope = 0, curvature = 0;
    double postDrift = 0; // change of the unconstrained line over the post-edge points
    int order = 0;
    qsizetype preCount = 0, postCount = 0;
    Range preSamples, postSamples;

    double pre(double energy) const { return preAtE0 + preSlope * (energy - e0); }
    double post(double energy) const {
        const double u = energy - e0;
        return pre(energy) + jump + u * (slope + u * curvature);
    }
};

struct NormalizedSpectrum {
    QVector<double> values;
    double area = std::numeric_limits<double>::quiet_NaN();
    double coverage = 0;
    double divisor = 1;
    double preMean = std::numeric_limits<double>::quiet_NaN();
    double postMean = std::numeric_limits<double>::quiet_NaN();
    std::optional<EdgeFit> fit;
    QString error;
};

QString modeKey(NormalizationMode mode);
NormalizedSpectrum normalize(const QVector<double> &x, const QVector<double> &y,
                             Range window, const Normalization &settings);
} // namespace compare
