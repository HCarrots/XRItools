#include "RootStyle.h"

namespace compare::RootStyle {
QColor color(qsizetype index) {
    static const QColor colors[] = {Qt::black, QColor("#ff0000"), QColor("#0000ff"),
        QColor("#009900"), QColor("#ff00ff"), QColor("#ff9900"), QColor("#009999")};
    return colors[index % 7];
}

QColor seriesColor(qsizetype index) {
    // Keep the manual palette intact and vary hue and brightness for large imports.
    if (index < 7)
        return color(index);
    const auto n = index - 7;
    return QColor::fromHsv(int((270 + n * 137) % 360), 188 + int(n % 3) * 25, n % 2 ? 148 : 203);
}

QFont font(int pixels) {
    QFont result;
    result.setFamilies({QStringLiteral("Noto Sans"), QStringLiteral("Source Han Sans CN")});
    result.setPixelSize(pixels);
    return result;
}

void drawMarker(QPainter &painter, QPointF point, const QString &marker) {
    constexpr double radius = 2.5;
    if (marker == QStringLiteral("circle"))
        painter.drawEllipse(point, radius, radius);
    else if (marker == QStringLiteral("square"))
        painter.drawRect(QRectF(point.x() - radius, point.y() - radius, 2 * radius, 2 * radius));
    else if (marker == QStringLiteral("triangle"))
        painter.drawPolygon(QPolygonF{point + QPointF(0, -radius), point + QPointF(radius, radius),
                                     point + QPointF(-radius, radius)});
    else if (marker == QStringLiteral("diamond"))
        painter.drawPolygon(QPolygonF{point + QPointF(0, -radius), point + QPointF(radius, 0),
                                     point + QPointF(0, radius), point + QPointF(-radius, 0)});
    else if (marker == QStringLiteral("cross") || marker == QStringLiteral("plus")) {
        painter.save();
        painter.setPen(QPen(painter.brush().color(), 1.1));
        const bool cross = marker == QStringLiteral("cross");
        const QPointF first = cross ? QPointF(radius, radius) : QPointF(radius, 0);
        const QPointF second = cross ? QPointF(radius, -radius) : QPointF(0, radius);
        painter.drawLine(point - first, point + first);
        painter.drawLine(point - second, point + second);
        painter.restore();
    }
}
} // namespace compare::RootStyle
