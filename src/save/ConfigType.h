#pragma once

#include <cstddef>

namespace ConfigDoc {
enum class Type {
    ImagingConfig, ImagingResolved, IxsConfig, SpectroscopyConfig, Workspace, Run, RoiPlan, RoiDetection,
    Hdf5, ImagingCalibration, ImagingInputs, ImagingResult, ImagingDiagnostics, FoilPsf,
    BondV1, BondV2, BondInputs, BondCalibration, SpectrumHdf,
    SpatialVerification, FoilCache, PsfComparison, FoilLoo, BoundaryStability, PreparedFoil,
    CompareProject, CompareSpectra, Sample, Project, QMerge, Count, None
};

struct SchemaInfo {
    const char *name;
    int version;
};

inline constexpr SchemaInfo schemaInfo[]{
    {"xri.imaging.config", 1},
    {"xri.imaging.resolved", 1},
    {"xri.ixs.config", 1},
    {"xri.spectroscopy.config", 4},
    {"xri.workspace.session", 2},
    {"xri.run", 1},
    {"xri-crystal-roi", 2},
    {"xri.roi.maskrcnn.result.v1", 1},
    {"xri.hdf5", 1},
    {"XRI.calibration.v1", 1},
    {"XRI.inputs.v1", 1},
    {"XRI.result.v1", 1},
    {"xri.imaging.diagnostics", 1},
    {"xri.imaging.foil-psf", 1},
    {"XRI.bond.v1", 1},
    {"XRI.bond.v2", 2},
    {"xri.ixs.inputs", 1},
    {"xri.ixs.calibration", 1},
    {"xri-spectrum-1", 1},
    {"XRI.spatial-response-verification.v1", 1},
    {"XRI.foil-cache.v1", 1},
    {"XRI.psf-comparison.v1", 1},
    {"XRI.foil-loo.v1", 1},
    {"XRI.boundary-stability.v1", 1},
    {"XRI.prepared-foil.v1", 1},
    {"xri.compare.project", 1},
    {"xri.compare.spectra", 1},
    {"xri.sample", 1},
    {"xri.project", 1},
    {"xri.q_merge", 1},
};
static_assert(sizeof(schemaInfo) / sizeof(schemaInfo[0]) == std::size_t(Type::Count));

constexpr SchemaInfo info(Type type) {
    return type < Type::Count ? schemaInfo[std::size_t(type)] : SchemaInfo{"", 0};
}
} // namespace ConfigDoc
