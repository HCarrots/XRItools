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

// EdgeStep preserves the pre-edge division used by older projects.
enum class NormalizationMode { None, Area, Peak, EdgeJump, EdgeStep };
struct Normalization {
    NormalizationMode mode = NormalizationMode::Area;
    bool percent = false;
    Range edge{280, 285};
    bool baselineEnabled = false;
    Range baseline{280, 285};
    std::optional<Range> preEdge, postEdge;

    Range preRange(Range window) const;
    Range postRange(Range window) const;
};

struct NormalizedSpectrum {
    QVector<double> values;
    double area = std::numeric_limits<double>::quiet_NaN();
    double coverage = 0;
    double divisor = 1;
    double preMean = std::numeric_limits<double>::quiet_NaN();
    double postMean = std::numeric_limits<double>::quiet_NaN();
    QString error;
};

QString modeKey(NormalizationMode mode);
NormalizedSpectrum normalize(const QVector<double> &x, const QVector<double> &y,
                             Range window, const Normalization &settings);
} // namespace compare
