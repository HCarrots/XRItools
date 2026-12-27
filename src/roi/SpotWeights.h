#pragma once

#include "SpotModel.h"
#include <QJsonArray>
#include <QString>

namespace SpotRoi {
struct Weights {
    Parameters parameters;
    QJsonArray training;
};
Weights readWeights(const QString &path);
} // namespace SpotRoi
