#pragma once

#include "Normalization.h"

#include <optional>

namespace compare {
struct SeriesNormalization {
    Range window;
    Normalization settings;
};

struct SpectrumSeries {
    QString id;
    QString sourcePath;
    QString displayName;
    QString channel;
    QString colorKey = QStringLiteral("#000000");
    QString marker = QStringLiteral("none");
    double lineWidth = 2;
    bool visible = true;
    double offset = 0;
    double scale = 1;
    std::optional<SeriesNormalization> normalizationOverride;
    bool available = false;
    QString originalPath;
};
} // namespace compare
