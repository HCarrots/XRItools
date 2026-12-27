#pragma once

#include "BondDirect.h"
#include "Isosurface.h"

// Preserve numerical work that has no separate file, such as the calibration
// before binning and the optional linear/Compton processing of a 4D volume.
struct ProjectArchive {
    std::optional<ImagingValidation> imaging;
    std::optional<BondInputs> inputs;
    std::optional<DirectSpatial> spatial;
    QVector<double> processed;
    QVector<BondSpectralSettings> crystals;
    std::optional<BondSpectralSettings> mean;
    std::optional<BondReferenceSlice> reference;
    std::array<QVector<SurfaceTriangle>, 2> surfaces;

    QJsonObject encode();
    static ProjectArchive decode(const QJsonObject &record);
    void validate() const;
};
