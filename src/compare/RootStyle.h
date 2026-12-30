#pragma once
#include "CompareProject.h"

#include <QColor>
#include <QFont>
#include <QPainter>

namespace compare::RootStyle {
QColor color(qsizetype index);
QColor seriesColor(qsizetype index, SeriesPalette palette = SeriesPalette::BlueRed);
QFont font(int pixels);
void drawMarker(QPainter &painter, QPointF point, const QString &marker);
} // namespace compare::RootStyle
