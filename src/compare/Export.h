#pragma once
#include "RootCanvas.h"

namespace compare {
enum class ExportFormat { Png, Svg, Pdf, Tsv };

bool exportGroup(const QString &path, ExportFormat format, double widthMm, const EnergyGroup &group,
                 const RootCanvas &canvas, QString &error);
bool exportOverview(const QString &path, ExportFormat format, const QList<EnergyGroup> &groups,
                    const QHash<QString, SpectrumFile> &files, QString &error);
QString exportBaseName(QString name);
} // namespace compare
