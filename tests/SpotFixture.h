#pragma once
#include "SpectrumFixture.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest/QTest>
#include <limits>

namespace SpotFixture {
// Fixed synthetic 14 x 19 image with non-finite pixels. The measurements
// were recorded with the original detector before the native port.
inline QJsonObject reference() {
    QFile data(QFINDTESTDATA("spot-detection.json"));
    if (!data.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not open the synthetic spot fixture.");
    return QJsonDocument::fromJson(data.readAll()).object();
}

inline QString scan(const QString &directory) {
    const auto rows = reference()["input_yx"].toArray();
    QVector<double> pixels;
    for (const auto &row : rows) {
        for (const auto &v : row.toArray()) {
            if (v.isDouble())
                pixels.append(v.toDouble());
            else if (v.toString() == "NaN")
                pixels.append(std::numeric_limits<double>::quiet_NaN());
            else if (v.toString() == "Infinity" || v.toString() == "-Infinity")
                pixels.append((v.toString().startsWith('-') ? -1. : 1.) * std::numeric_limits<double>::infinity());
            else
                throw std::runtime_error("Invalid synthetic pixel.");
        }
    }
    if (rows.size() != 14 || pixels.size() != 14 * 19)
        throw std::runtime_error("Invalid synthetic detector dimensions.");
    const auto path = QDir(directory).filePath(QStringLiteral("光斑 1.nxs"));
    auto file = H5Fcreate(path.toUtf8().constData(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
    if (file < 0)
        throw std::runtime_error("Could not create detector file.");
    SpectrumFixture::dataset(file, "/entry/data/D_LAMBDA", {1, 14, 19}, pixels);
    H5Fclose(file);
    return path;
}
} // namespace SpotFixture
