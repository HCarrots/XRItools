#pragma once
#include "RootCanvas.h"

namespace compare {
enum class ExportFormat { Png, Svg, Pdf, Tsv };

bool exportGroup(const QString &path, ExportFormat format, double widthMm, const EnergyGroup &group,
                 const RootCanvas &canvas, QString &error);
QString exportBaseName(QString name);
} // namespace compare
