#pragma once
#include <QVector>

namespace SpectrumProcessing {
QVector<double> savitzkyGolay(const QVector<double> &energy, const QVector<double> &intensity,
                             int windowPoints, int order, const QVector<qsizetype> &segmentStarts = {});
} // namespace SpectrumProcessing
