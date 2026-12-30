#include "RootStyle.h"

namespace compare::RootStyle {
QColor color(qsizetype index) {
    return seriesColor(index % 7);
}

QColor seriesColor(qsizetype index, SeriesPalette palette) {
    // Put the highest-contrast pair first. Keep the mapping stable as spectra are added.
    static const QRgb colors[][7] = {
        {0x1966ad, 0xd04435, 0x008571, 0x8055ac, 0xb47500, 0xbc4781, 0x34495e},
        {0x007e80, 0x8044a1, 0xca6208, 0x3c67bd, 0xac3156, 0x698521, 0x423d52},
        {0x0072b2, 0xd55e00, 0x009e73, 0xcc79a7, 0xe69f00, 0x56b4e9, 0x202020},
        {0x000000, 0xff0000, 0x0000ff, 0x009900, 0xff00ff, 0xff9900, 0x009999}
    };
    if (index < 7)
        return QColor::fromRgb(colors[int(palette)][index]);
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
