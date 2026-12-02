#pragma once

#include <QColor>
#include <QFont>
#include <QPainter>

namespace compare::RootStyle {
void loadFonts();
QColor color(qsizetype index);
QFont font(int pixels);
void drawMarker(QPainter &painter, QPointF point, const QString &marker);
} // namespace compare::RootStyle
