#pragma once

#include <QString>
#include <QVector>

namespace compare {
struct Range {
    double low = 280;
    double high = 310;
    bool valid() const;
};

enum class NormalizationMode { None, Area, Peak, EdgeStep };
struct Normalization {
    NormalizationMode mode = NormalizationMode::Area;
    bool percent = false;
    Range edge{280, 285};
    bool baselineEnabled = false;
    Range baseline{280, 285};
};

struct NormalizedSpectrum {
    QVector<double> values;
    double area = 0;
    double coverage = 0;
    double divisor = 1;
    QString error;
};

QString modeKey(NormalizationMode mode);
NormalizedSpectrum normalize(const QVector<double> &x, const QVector<double> &y,
                             Range window, const Normalization &settings);
} // namespace compare
