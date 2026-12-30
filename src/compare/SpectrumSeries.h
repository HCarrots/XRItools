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
    QString colorKey = QStringLiteral("#1966ad");
    QString legend; // Optional English figure label; the original name is retained.
    QString marker = QStringLiteral("none");
    double lineWidth = 2;
    bool visible = true;
    double offset = 0;
    double scale = 1;
    std::optional<SeriesNormalization> normalizationOverride;
    bool available = false;
    QString originalPath;
    std::optional<SourceSnapshot> source;
    // Applied to the selected curve only, before normalization and comparisons.
    double energyShiftEv = 0.;
    int smoothingWindow = 0;
    int smoothingOrder = 2;
    bool showOriginalPoints = true;
    QString plotLabel(QString title = {}) const {
        if (title.isEmpty())
            title = displayName;
        if (smoothingWindow)
            title += QStringLiteral("  [SG %1/%2]").arg(smoothingWindow).arg(smoothingOrder);
        if (energyShiftEv != 0.)
            title += QStringLiteral("  [%1%2 eV]").arg(energyShiftEv > 0. ? "+" : "").arg(energyShiftEv, 0, 'g', 8);
        return title;
    }

    QString dataKey() const { return source ? QStringLiteral("sha256:") + QString::fromLatin1(source->sha256) : sourcePath; }
};
} // namespace compare
