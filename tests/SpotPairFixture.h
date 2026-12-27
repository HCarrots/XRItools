#pragma once
#include "SpectrumFixture.h"
#include <QPoint>
#include <cstdint>

// Synthetic, regularly spaced spots for an end-to-end detector and ROI test.
// The mappings below are ground truth for this fixture only.
namespace SpotPairFixture {
inline QPoint center(int index) {
    const int group = index / 15;
    const int offset = group == 4 ? 0 : group;
    return {30 + 49 * ((index % 15) / 3) + 260 * (offset % 2),
            52 + 76 * (index % 3) + 260 * (offset / 2)};
}

inline void detector(hid_t file, bool mini, const QVector<double> &intensity) {
    const int width = mini ? 256 : 516;
    const int frames = int(intensity.size());
    const int area = width * width;
    QVector<quint16> data(frames * area, 0);
    for (int i = mini ? 60 : 0; i < (mini ? 75 : 60); ++i) {
        const auto c = center(i);
        const double angle = .27 * i;
        for (int y = -18; y <= 18; ++y) {
            for (int x = -18; x <= 18; ++x) {
                const double u = (std::cos(angle) * x - std::sin(angle) * y) / (3.9 + (i % 3) * .3);
                const double v = (std::sin(angle) * x + std::cos(angle) * y) / (2.6 + (i % 4) * .2);
                const double weight = (1. + (i % 7) * .05) * std::exp(-.5 * (u * u + v * v));
                const int pixel = (c.y() + y) * width + c.x() + x;
                for (int t = 0; t < frames; ++t)
                    data[t * area + pixel] = quint16(std::lround(weight * intensity[t]));
            }
        }
    }
    const hsize_t shape[] = {hsize_t(frames), hsize_t(width), hsize_t(width)};
    const hsize_t chunk[] = {1, hsize_t(width), hsize_t(width)};
    const auto space = H5Screate_simple(3, shape, nullptr);
    const auto properties = H5Pcreate(H5P_DATASET_CREATE);
    H5Pset_chunk(properties, 3, chunk);
    if (H5Zfilter_avail(H5Z_FILTER_DEFLATE) > 0)
        H5Pset_deflate(properties, 3);
    const auto ds = H5Dcreate2(file, mini ? "/entry/data/D_MINIPIX" : "/entry/data/D_LAMBDA",
                               H5T_STD_U16LE, space, H5P_DEFAULT, properties, H5P_DEFAULT);
    if (ds < 0 || H5Dwrite(ds, H5T_NATIVE_USHORT, H5S_ALL, H5S_ALL, H5P_DEFAULT, data.constData()) < 0)
        throw std::runtime_error("Could not create detector pair");
    H5Dclose(ds);
    H5Pclose(properties);
    H5Sclose(space);
}

inline QString create(const QString &directory, bool elastic) {
    const auto name = elastic ? "9001_scan_20261226000000_1.nxs" : "9002_scan_20261226000100_1.nxs";
    const auto path = QDir(directory).filePath(name);
    auto file = H5Fcreate(path.toUtf8().constData(), H5F_ACC_EXCL, H5P_DEFAULT, H5P_DEFAULT);
    if (file < 0)
        throw std::runtime_error("Synthetic scan already exists or directory not writable");
    QVector<double> energy, i0, signal;
    const int frames = elastic ? 41 : 81;
    for (int i = 0; i < frames; ++i) {
        const double x = elastic ? (i - 20) * .2 : 280. + i * .3;
        energy.append(9.685 + x / 1000.);
        i0.append(-1.);
        const auto peak = [x](double center, double width) {
            const auto z = (x - center) / width;
            return std::exp(-.5 * z * z);
        };
        signal.append(elastic ? 3200. / (1. + x*x / .16) + 3.
                              : 8. + 45. * peak(285.5, .65) + 90. * peak(291., 1.35) + 33. * peak(296., 2.35));
    }
    SpectrumFixture::dataset(file, "/entry/instrument/M_DCM_B5Energy_readback", {hsize_t(frames)}, energy);
    SpectrumFixture::dataset(file, "/entry/data/D_SiC_Current1", {hsize_t(frames)}, i0);
    for (const auto *module : {"VB", "HL", "VU", "HB", "VD"})
        SpectrumFixture::dataset(file, QString("/entry/instrument/BL_ID33_XRS_m_%1_RBV").arg(module), {}, {90});
    for (bool mini : {false, true})
        detector(file, mini, signal);
    H5Fclose(file);
    return path;
}
} // namespace SpotPairFixture
