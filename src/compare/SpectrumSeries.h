#pragma once

#include "Normalization.h"
#include "SpectrumImport.h"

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
    std::optional<SourceSnapshot> source;

    QString dataKey() const { return source ? QStringLiteral("sha256:") + QString::fromLatin1(source->sha256) : sourcePath; }
};
} // namespace compare
