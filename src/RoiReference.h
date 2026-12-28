#pragma once

#include "HdfFile.h"
#include "SpotRoiPlan.h"

namespace RoiReference {
inline QString builtinPath() {
    return QStringLiteral(":/assets/roi/ROI_20261228.json");
}

// A reference supplies positions only. It is never merged into a working
// scheme when it is loaded, and can originate from a different scan.
bool load(const QString &path, const QVector<QSize> &sizes, CrystalRois &reference, QString &error);

struct Spot {
    QPointF center{-1., -1.};
    int index = -1; // Local index in Detection, never the displayed id.
    int id = 0;
    QVector<QPoint> mask;
};
QVector<Spot> localPeaks(const DataSlice &image);
QVector<Spot> detectedSpots(const SpotRoiPlan::Detection &detection);

struct Options {
    int radius = 18;
    bool estimateShift = true;
    bool automatic = false;
    bool clip = false;
};
struct Proposal {
    int row = -1;
    CrystalRoi origin, target;
    QPointF shift;
    Spot spot;
    double residual = 0.;
    QString issue;
    bool available() const {
        return target.state == RoiState::Valid;
    }
};

// Use global crystal row numbers throughout, even when solving one detector.
// Neighbouring crystals also take part in the uniqueness test for a single pick.
QVector<Proposal> suggest(int detector, const QSize &size, const CrystalRois &current,
                          const CrystalRois &reference, const QVector<int> &rows, const QVector<Spot> &spots,
                          const Options &options);
} // namespace RoiReference
