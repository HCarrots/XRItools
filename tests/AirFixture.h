#pragma once
#include "SpectrumFixture.h"

// Independent, nonuniform illumination with two smoothly varying nonnegative
// spectra. The narrow, weak test line is confined to the sample aperture.
namespace AirFixture {
constexpr int side = 64;
constexpr int frames = 81;
inline CrystalRois rois() {
    CrystalRois result;
    for (int i = 0; i < 75; ++i)
        result.invalidate(i);
    result.assign(0, {28, 28, 8, 8}, {side, side});
    result.assign(60, {28, 28, 8, 8}, {side, side});
    return result;
}
inline double line(int i) {
    return .12 * std::exp(-.5 * std::pow((i - 53.) / 1.7, 2));
}
inline double diffuse(int i, double x, double y) {
    return (1. + .012 * (x - 31.5)) * (.6 + 3. * std::exp(-.5 * std::pow((i - 20.) / 2.5, 2))) +
           (1. + .012 * (y - 31.5)) * (.4 + 1.7 * std::exp(-.5 * std::pow((i - 53.) / 4., 2)));
}
enum Kind { Elastic, Sample, NoLine, Blank, ShortBlank, RotatedBlank, EmptyMini, Glitch };
inline QString create(const QString &directory, Kind kind) {
    if (directory.isEmpty() || !QDir(directory).exists())
        throw std::runtime_error("Air fixture needs a valid temporary directory");
    const auto path = QDir(directory).filePath(QString("%1_scan_20261106000000_1.nxs").arg(70 + int(kind)));
    const bool blank = kind == Blank || kind == ShortBlank || kind == RotatedBlank;
    const auto file = H5Fcreate(path.toUtf8().constData(), H5F_ACC_EXCL, H5P_DEFAULT, H5P_DEFAULT);
    if (file < 0)
        throw std::runtime_error("Air fixture creation failed");
    QVector<double> energy, monitor, image(frames * side * side);
    for (int i = 0; i < frames; ++i) {
        const int k = blank ? frames - i - 1 : i;
        const double flux = (blank ? 4. : 2.) + k * .003;
        const bool lost = kind == Glitch && k == 30;
        energy.append((kind == Elastic ? 9.680 : 9.685) + k * .000125 + (kind == ShortBlank ? .001 : 0.));
        monitor.append(lost ? -.1 : -flux);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const bool spot = x >= 28 && x < 36 && y >= 28 && y < 36;
                double v = kind == Elastic ? .1 : diffuse(k, x, y);
                if (spot && kind == Elastic)
                    v += 100. * std::exp(-.5 * std::pow((k - 40.) / 2.5, 2));
                if (spot && kind != Elastic && !blank)
                    v += (kind == NoLine ? 0. : line(k)) - (k == 10 ? .1 : 0.);
                image[(i * side + y) * side + x] = lost ? 0. : flux * v;
            }
    }
    SpectrumFixture::dataset(file, "/entry/instrument/M_DCM_B5Energy", {frames}, energy);
    SpectrumFixture::dataset(file, "/entry/data/D_SiC_Current1", {frames}, monitor);
    SpectrumFixture::dataset(file, "/entry/data/D_LAMBDA", {frames, side, side}, image);
    if (kind == EmptyMini)
        image.fill(0.);
    SpectrumFixture::dataset(file, "/entry/data/D_MINIPIX", {frames, side, side}, image);
    for (const auto &module : {"VB", "HL", "VU", "HB", "VD"})
        SpectrumFixture::dataset(file, QString("/entry/instrument/BL_ID33_XRS_m_%1_RBV").arg(module), {},
                                 {kind == RotatedBlank ? 92. : 90.});
    H5Fclose(file);
    if (kind == Elastic) {
        QFile json(QDir(directory).filePath("air.roi.json"));
        if (!json.open(QIODevice::WriteOnly) ||
            json.write(rois().serialize(path, {{side, side}, {side, side}})) < 0)
            throw std::runtime_error("Air ROI write failed");
    }
    return path;
}
} // namespace AirFixture
