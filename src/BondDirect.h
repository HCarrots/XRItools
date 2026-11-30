#pragma once
#include "BondVolume.h"

struct DirectSpatial {
    BondInputs inputs;
    QJsonObject config, diagnostics;
    QVector<CrystalGeometry> crystals;
    QVector<double> x;
    quint64 rateBytes = 0;
};

struct DirectProjections {
    std::shared_ptr<const DirectSpatial> spatial;
    QVector<QVector<double>> counts;
    QVector<double> dwell, dose;
    QVector<bool> covered;
    QJsonObject diagnostics;
};

namespace BondDirect {
QJsonObject configuration(QJsonObject, const QString &directory);
QJsonObject sourceRevision(const QJsonObject &);
void checkSources(const DirectSpatial &);
void setGrid(DirectSpatial &, const QVector<CrystalGeometry> &);
QString units(bool monitorNormalized, double reference);
QJsonObject crystalJson(const CrystalGeometry &, const std::atomic_bool &);
}
