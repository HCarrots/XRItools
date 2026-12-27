#pragma once

#include "ComptonProcessing.h"
#include <optional>

class SpectroscopyDialog;

// Scientific arrays are independent of the widgets and of the external
// detector files. Keep the unrounded samples, fitted terms and provenance.
struct SpectroscopySession {
    ElasticCalibration calibration;
    QVector<SpectrumScan> scans;
    SpectrumResult result;
    ProcessedSpectrum wide, stitched, analysisInput, referenceWide;
    std::optional<ValenceReference> reference;
    ValenceSettings referenceSettings;
    QMap<QString, StagedSpectrumFit> previews;
    StagedBackgroundResult analysis;
    bool calibrated = false, subtracted = false;

    static QJsonObject capture(const SpectroscopyDialog &dialog);
    static void restore(SpectroscopyDialog &dialog, const QJsonObject &snapshot);
    static SpectroscopySession decode(const QJsonObject &snapshot);
    static QStringList comparisonTables(const QJsonObject &snapshot, const QString &directory);
    QJsonObject encode();
    void validate() const;
};
