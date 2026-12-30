#include "ScientificPlot.h"
#include "PlotStyle.h"
#include "PlotUi.h"
#include "UiTheme.h"
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
QString number(double v) {
    return QString::number(v, 'g', 5);
}
const QColor repeatColor("#bd2733"), gapColor("#bd6900"), otherColor("#773ab5");

// A 0.1 eV step can be smaller than a pixel on the full energy plot. Show
// signed, unsmoothed differences on the same frame axis. Frame 0 has no step.
void drawEnergySteps(QPainter &p, const QRectF &area, const QRectF &view, const QVector<double> &kev,
                     const ScanEnergy::Report &report, bool grid, int selected) {
    const auto step = [&](int i) { return (kev[i] - kev[i - 1]) * 1000.; };
    const int first = std::max(1, int(view.left()));
    const int last = std::min(int(kev.size()), int(std::ceil(view.right())) + 1);
    double lo = 0., hi = 0.;
    for (int i = first; i < last; ++i) {
        const double d = step(i);
        if (std::isfinite(d)) {
            lo = std::min(lo, d);
            hi = std::max(hi, d);
        }
    }
    const double pad = hi > lo ? (hi - lo) * .12 : .1;
    lo -= pad;
    hi += pad;
    p.save();
    p.fillRect(area, QColor("#f7fafd"));
    p.setPen(QPen(Qt::black, .9));
    p.setBrush(Qt::NoBrush);
    p.drawRect(area);
    PlotStyle::axis(p, area, PlotStyle::ticks(lo, hi, std::max(2, int(area.height() / 38))), lo, hi, false,
                    false, grid, false);
    p.save();
    p.translate(area.left() - 60., area.center().y());
    p.rotate(-90);
    p.setFont(UiTheme::font(9));
    p.drawText(QRectF(-46., -10., 92., 20.), Qt::AlignCenter, QStringLiteral("ΔE / eV"));
    p.restore();
    p.setClipRect(area);
    QPolygonF normal, repeats, jumps, other;
    QPointF highlight;
    for (int i = first; i < last; ++i) {
        const double d = step(i);
        if (!std::isfinite(d))
            continue;
        const QPointF point(area.left() + (i - view.left()) * area.width() / view.width(),
                            area.bottom() - (d - lo) * area.height() / (hi - lo));
        switch (report.marks.at(i)) {
        case ScanEnergy::Mark::Repeat: repeats.append(point); break;
        case ScanEnergy::Mark::Jump: jumps.append(point); break;
        case ScanEnergy::Mark::Normal: normal.append(point); break;
        default: other.append(point); break;
        }
        if (i == selected)
            highlight = point;
    }
    auto dots = [&](const QPolygonF &points, const QColor &c, double size) {
        p.setPen(QPen(c, size, Qt::SolidLine, Qt::RoundCap));
        p.drawPoints(points);
    };
    dots(normal, QColor("#195b9a"), 2.7);
    dots(repeats, repeatColor, 4.6);
    dots(jumps, gapColor, 4.6);
    dots(other, otherColor, 4.6);
    if (!highlight.isNull()) {
        p.setPen(QPen(Qt::black, 1.4));
        p.drawEllipse(highlight, 5., 5.);
    }
    p.restore();
}
} // namespace
ScientificPlot::ScientificPlot(QWidget *parent) : QWidget(parent) {
    setMinimumSize(360, 320);
    setMouseTracking(true);
    setToolTip(tr("滚轮缩放 · 双击复位"));
    setAutoFillBackground(true);
}
void ScientificPlot::setData(const DataSlice &data, const QString &title) {
    m_navigation = Navigation::Idle;
    m_profileDrag = ProfileDrag::None;
    unsetCursor();
    m_dragging = false;
    const bool reset = m_data.path != data.path || m_data.width != data.width ||
                       m_data.height != data.height || m_data.xAxis != data.xAxis ||
                       m_data.yAxis != data.yAxis;
    m_data = data;
    m_energy = {};
    m_title = title.isEmpty() ? m_data.path.section('/', -1) : title;
    m_highlight = {-1, -1};
    m_hover = {-1, -1};
    if (reset) {
        resetView();
    }
    rebuildImage();
    update();
}
void ScientificPlot::setLogarithmic(bool v) {
    m_log = v;
    rebuildImage();
    update();
}
void ScientificPlot::setPalette(int v) {
    m_palette = v;
    rebuildImage();
    update();
}
void ScientificPlot::setCurveStyle(CurveStyle style) {
    m_curveStyle = style;
    update();
}
void ScientificPlot::setEnergyReport(const ScanEnergy::Report &report) {
    m_energy = m_data.yAxis < 0 && report.marks.size() == m_data.width ? report : ScanEnergy::Report{};
    update();
}
bool ScientificPlot::drawsPoints() const {
    return m_data.yAxis < 0 && (m_curveStyle == CurveStyle::Points ||
        (m_curveStyle == CurveStyle::Auto && (!m_energy.empty() || m_view.width() > 2 * plotRect(rect()).width())));
}
void ScientificPlot::setColorScaleLocked(bool locked) {
    if (locked && m_data.yAxis >= 0 && m_data.finiteCount && m_data.maximum > m_data.minimum)
        m_lockedScale = qMakePair(m_data.minimum, m_data.maximum);
    else
        m_lockedScale.reset();
    rebuildImage();
    update();
}
QPair<double, double> ScientificPlot::colorRange() const {
    return m_lockedScale.value_or(qMakePair(m_data.minimum, m_data.maximum));
}
void ScientificPlot::setAspectLocked(bool v) {
    m_aspect = v;
    update();
}
void ScientificPlot::resetView() {
    m_navigation = Navigation::Idle;
    m_profileDrag = ProfileDrag::None;
    m_dragging = false;
    m_highlight = {-1, -1};
    unsetCursor();
    m_view = QRectF(0, 0, std::max(1, m_data.width), std::max(1, m_data.height));
    update();
}
void ScientificPlot::setNavigationEnabled(bool enabled) {
    m_navigationEnabled = enabled;
    setFocusPolicy(enabled ? Qt::StrongFocus : Qt::NoFocus);
    setToolTip(enabled ? tr("拖动框选放大 · Shift 拖动平移 · 双击复位 · Esc 取消")
                       : tr("滚轮缩放 · 双击复位"));
}

void ScientificPlot::highlightSample(const QPoint &sample) {
    if (sample.x() < 0 || sample.x() >= m_data.width || sample.y() < 0 || sample.y() >= m_data.height)
        return;
    if (!m_view.contains(QPointF(sample.x() + (m_data.yAxis >= 0 ? .5 : 0.), sample.y() + .5)))
        resetView();
    m_highlight = sample;
    update();
}
void ScientificPlot::setProfilePosition(const QPoint &position) {
    m_profilePosition = position;
    update();
}
void ScientificPlot::setAxisLabels(const QString &x, const QString &y) {
    m_xLabel = x;
    m_yLabel = y;
    update();
}
void ScientificPlot::setImageCoordinates(double xFirst, double xStep, double yFirst, double yStep) {
    m_physicalAxes = std::isfinite(xFirst) && std::isfinite(yFirst) && std::isfinite(xStep) &&
                     std::isfinite(yStep) && xStep > 0 && yStep > 0;
    m_xOrigin = xFirst - .5 * xStep;
    m_yOrigin = yFirst - .5 * yStep;
    m_xStep = xStep;
    m_yStep = yStep;
    update();
}
QColor ScientificPlot::color(double t) const {
    t = std::clamp(t, 0.0, 1.0);
    if (m_palette == 2)
        return QColor::fromRgbF(t, t, t);
    const QVector<QColor> viridis{QColor("#440154"), QColor("#3b528b"), QColor("#21918c"), QColor("#5ec962"),
                                  QColor("#fde725")};
    const QVector<QColor> inferno{QColor("#000004"), QColor("#57106e"), QColor("#bc3754"), QColor("#f98e09"),
                                  QColor("#fcffa4")};
    const QVector<QColor> diverging{QColor("#183678"), QColor("#5791c3"), QColor("#ffffff"), QColor("#df7269"),
                                   QColor("#9b1727")};
    const auto &colors = m_palette == 3 ? diverging : m_palette == 1 ? inferno : viridis;
    double pos = t * 4;
    int i = std::min(3, int(pos));
    double a = pos - i;
    return QColor::fromRgbF(colors[i].redF() * (1 - a) + colors[i + 1].redF() * a,
                            colors[i].greenF() * (1 - a) + colors[i + 1].greenF() * a,
                            colors[i].blueF() * (1 - a) + colors[i + 1].blueF() * a);
}
void ScientificPlot::rebuildImage() {
    if (m_data.values.isEmpty() || m_data.yAxis < 0) {
        m_image = {};
        return;
    }
    m_image = QImage(m_data.width, m_data.height, QImage::Format_RGB32);
    auto [lo, hi] = colorRange();
    // Signed log1p preserves negative values and includes zero-count frames.
    auto transform = [this](double v) { return m_log ? std::copysign(std::log1p(std::abs(v)), v) : v; };
    lo = transform(lo);
    hi = transform(hi);
    QVector<QRgb> lut;
    for (int i = 0; i < 1024; ++i)
        lut.append(color(i / 1023.0).rgb());
    for (int y = 0; y < m_data.height; ++y) {
        auto row = reinterpret_cast<QRgb *>(m_image.scanLine(y));
        for (int x = 0; x < m_data.width; ++x) {
            double v = m_data.values[y * m_data.width + x];
            double t = hi > lo ? (transform(v) - lo) / (hi - lo) : 0;
            row[x] = std::isfinite(v) && std::isfinite(t)
                ? lut[int(std::clamp(t, 0.0, 1.0) * 1023)] : qRgb(210, 210, 210);
        }
    }
}
QRectF ScientificPlot::plotRect(const QRectF &b) const {
    const bool compact = b.width() < 480 || b.height() < 300;
    QRectF r = compact ? b.adjusted(60, 31, m_data.yAxis >= 0 ? -84 : -20, -51)
                       : b.adjusted(82, m_navigationEnabled ? 44 : 57, m_data.yAxis >= 0 ? -130 : -36, -66);
    if (m_data.yAxis >= 0 && m_aspect) {
        double w = m_view.width() * (m_physicalAxes ? m_xStep : 1),
               h = m_view.height() * (m_physicalAxes ? m_yStep : 1);
        double scale = std::min(r.width() / w, r.height() / h);
        QSizeF size(w * scale, h * scale);
        r = QRectF(r.center() - QPointF(size.width() / 2, size.height() / 2), size);
    }
    return r;
}
void ScientificPlot::paintEvent(QPaintEvent *) {
    QPainter p(this);
    draw(p, rect(), true);
}
void ScientificPlot::draw(QPainter &p, const QRectF &b, bool interaction) {
    p.fillRect(b, Qt::white);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_data.values.isEmpty()) {
        const auto &message = m_data.error.isEmpty() ? m_data.text : m_data.error;
        if (!message.isEmpty()) {
            p.setPen(QColor("#647080"));
            p.setFont(UiTheme::font(11));
            p.drawText(b.adjusted(30, 30, -30, -30), Qt::AlignCenter | Qt::TextWordWrap, message);
        }
        return;
    }
    const QRectF full = plotRect(b);
    QRectF r = full, stepArea;
    if (!m_energy.empty() && full.height() >= 170.) {
        stepArea = full;
        stepArea.setTop(full.bottom() - std::clamp(full.height() * .29, 65., 190.));
        r.setBottom(stepArea.top() - 14.);
    }
    const bool compact = b.width() < 480 || b.height() < 300;
    p.setFont(UiTheme::font(compact ? 9 : 10));
    p.setPen(Qt::black);
    p.drawText(QRectF(b.left() + 20, b.top() + (compact ? 2 : 16), b.width() - 40, 25), Qt::AlignCenter,
               p.fontMetrics().elidedText(m_title, Qt::ElideMiddle, int(b.width()) - 40));
    const bool image = m_data.yAxis >= 0;
    double ymin = m_data.minimum, ymax = m_data.maximum;
    auto tx = [this](double v) { return m_log ? std::copysign(std::log1p(std::abs(v)), v) : v; };
    auto inv = [this](double v) { return m_log ? std::copysign(std::expm1(std::abs(v)), v) : v; };
    ymin = tx(ymin);
    ymax = tx(ymax);
    if (!std::isfinite(ymin) || !std::isfinite(ymax)) {
        ymin = 0;
        ymax = 1;
    }
    if (ymin == ymax) {
        double delta = std::max(1.0, std::abs(ymin) * 0.05);
        ymin -= delta;
        ymax += delta;
    } else {
        double pad = (ymax - ymin) * 0.06;
        ymin -= pad;
        ymax += pad;
    }
    p.save();
    p.setClipRect(r);
    if (image) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(r, m_image, m_view);
    } else {
        QPainterPath path;
        const bool scatter = drawsPoints() && m_data.width > 1;
        QPolygonF points, repeats, jumps, other;
        bool active = false;
        int first = std::max(0, int(m_view.left())),
            last = std::min(m_data.width, int(std::ceil(m_view.right())) + 1);
        for (int x = first; x < last; ++x) {
            double v = m_data.values[x];
            const auto mark = m_energy.marks.value(x);
            const double px = r.left() + (x - m_view.left()) / m_view.width() * r.width();
            if (!std::isfinite(v)) {
                if (mark == ScanEnergy::Mark::Invalid)
                    other.append(QPointF(px, r.top() + 5));
                active = false;
                continue;
            }
            QPointF point(px, r.bottom() - (tx(v) - ymin) / (ymax - ymin) * r.height());
            // Even explicit line mode must not imply a continuous measurement
            // through repeated, skipped or reversed steps.
            if (mark != ScanEnergy::Mark::Normal) {
                active = false;
                if (mark == ScanEnergy::Mark::Repeat)
                    repeats.append(point);
                else if (mark == ScanEnergy::Mark::Jump)
                    jumps.append(point);
                else
                    other.append(point);
            }
            if (scatter || !m_energy.empty())
                points.append(point);
            if (scatter || mark == ScanEnergy::Mark::Invalid)
                continue;
            if (active)
                path.lineTo(point);
            else {
                path.moveTo(point);
                active = true;
            }
        }
        if (!scatter) {
            p.setPen(QPen(QColor("#195b9a"), 1.25));
            p.drawPath(path);
        }
        if (!points.isEmpty()) {
            const double size = !m_energy.empty() ? std::clamp(.68 * r.width() / m_view.width(), 1.1, 4.)
                                                   : m_view.width() > r.width() ? 2.0 : 4.0;
            p.setPen(QPen(QColor("#195b9a"), size, Qt::SolidLine, Qt::RoundCap));
            p.drawPoints(points);
        }
        if (!m_energy.empty()) {
            // Put the markers on opposite sides of the curve, with their tips
            // at the measured point. Adjacent repeat/jump pairs stay visible.
            const double w = std::clamp(r.width() / m_view.width() * .85, 2., 4.);
            p.setPen(Qt::NoPen);
            p.setBrush(repeatColor);
            for (const auto &q : repeats)
                p.drawPolygon(QPolygonF{q, q + QPointF(-w, -8), q + QPointF(w, -8)});
            p.setBrush(gapColor);
            for (const auto &q : jumps)
                p.drawPolygon(QPolygonF{q, q + QPointF(-w, 8), q + QPointF(w, 8)});
            p.setBrush(otherColor);
            for (const auto &q : other)
                p.drawRect(QRectF(q.x() - 3., q.y() - 3., 6., 6.));
            p.setBrush(Qt::NoBrush);
        }
        if (m_data.width == 1 && std::isfinite(m_data.values[0])) {
            p.setBrush(QColor("#195b9a"));
            p.drawEllipse(QPointF(r.center().x(),
                                  r.bottom() - (tx(m_data.values[0]) - ymin) / (ymax - ymin) * r.height()),
                          3.5, 3.5);
            p.setBrush(Qt::NoBrush);
        }
    }
    if (!stepArea.isEmpty()) {
        p.setClipping(false);
        drawEnergySteps(p, stepArea, m_view, m_data.values, m_energy, m_curveGrid, interaction ? m_highlight.x() : -1);
        p.setClipRect(full);
    }
    if (interaction && m_highlight.x() >= 0) {
        const int x = m_highlight.x(), y = m_highlight.y();
        const double posX = m_data.width == 1 ? r.center().x() :
            r.left() + (x + (image ? .5 : 0.) - m_view.left()) / m_view.width() * r.width();
        const double posY = image ? r.top() + (y + .5 - m_view.top()) / m_view.height() * r.height()
                                  : r.bottom() - (tx(m_data.values[x]) - ymin) / (ymax - ymin) * r.height();
        p.setPen(QPen(QColor("#dc5b12"), 1.2, Qt::DashLine));
        p.drawLine(QPointF(posX, full.top()), QPointF(posX, full.bottom()));
        if (std::isfinite(posY)) {
            if (image)
                p.drawLine(QPointF(r.left(), posY), QPointF(r.right(), posY));
            p.setPen(QPen(Qt::black, 2));
            p.drawEllipse(QPointF(posX, posY), 5, 5);
            p.setPen(QPen(Qt::white, 1.5));
            p.drawEllipse(QPointF(posX, posY), 4, 4);
        }
    }
    if (interaction && m_navigation == Navigation::Zoom) {
        QRectF selection = QRectF(m_navigationStart, m_hover).normalized().intersected(full);
        if (!image) {
            selection.setTop(r.top());
            selection.setBottom(full.bottom());
        }
        p.setPen(QPen(QColor("#1268bf"), 1.5, Qt::DashLine));
        p.setBrush(QColor(37, 132, 220, 46));
        p.drawRect(selection);
        p.setBrush(Qt::NoBrush);
    } else if (interaction && m_hover.x() >= 0 && full.contains(m_hover)) {
        p.setPen(QPen(QColor(160, 160, 160, 180), 0.8, Qt::DashLine));
        p.drawLine(QPointF(m_hover.x(), full.top()), QPointF(m_hover.x(), full.bottom()));
        if (image)
            p.drawLine(QPointF(r.left(), m_hover.y()), QPointF(r.right(), m_hover.y()));
    }
    // Overlays also belong in read-only mask/scan previews; selection permission
    // controls mouse editing independently.
    if (image && (!m_rois.isEmpty() || m_dragging)) {
        auto screenRect = [&](const QRectF &roi) {
            return QRectF(r.left() + (roi.x() - m_view.left()) / m_view.width() * r.width(),
                          r.top() + (roi.y() - m_view.top()) / m_view.height() * r.height(),
                          roi.width() / m_view.width() * r.width(),
                          roi.height() / m_view.height() * r.height());
        };
        const auto hovered = interaction && !m_dragging && m_navigation == Navigation::Idle
            ? overlayAt(sampleAt(m_hover)) : QString{};
        QVector<QRectF> occupied;
        for (const auto &roi : std::as_const(m_rois))
            if (!roi.rect.isEmpty() && roi.state != RoiState::Pending)
                occupied.append(screenRect(roi.rect));
        p.setFont(UiTheme::font(9));
        QRectF activeLabel;
        QString activeText;
        QColor activeInk;
        for (const auto &roi : std::as_const(m_rois)) {
            if (roi.rect.isEmpty() || roi.state == RoiState::Pending)
                continue;
            const bool hot = !hovered.isEmpty() && roi.label == hovered;
            const bool selected = m_selectedRois.contains(roi.label);
            const bool guide = m_guides.contains(roi.label);
            QColor ink = hot && !selected                 ? QColor("#ffe073")
                         : selected                        ? QColor("#00ffff")
                         : guide                          ? QColor("#ffd166")
                         : roi.state == RoiState::Invalid ? QColor("#999999")
                                                          : QColor("#ff655f");
            p.setPen(QPen(ink, selected || hot ? 2 : 1,
                          guide || roi.state == RoiState::Invalid ? Qt::DashLine : Qt::SolidLine));
            p.setBrush(Qt::NoBrush);
            auto sr = screenRect(roi.rect);
            if (!sr.intersects(r))
                continue;
            p.drawRect(sr);
            const int labelHeight = p.fontMetrics().height() + 2;
            QRectF label(sr.left(), sr.top() - labelHeight - 2,
                         p.fontMetrics().horizontalAdvance(roi.label) + 6, labelHeight);
            if (hot || (selected && m_selectedRois.size() == 1 && hovered.isEmpty())) {
                label.moveLeft(std::clamp(label.left(), r.left(), std::max(r.left(), r.right() - label.width())));
                if (label.top() < r.top())
                    label.moveTop(std::clamp(sr.bottom() + 2, r.top(), std::max(r.top(), r.bottom() - label.height())));
                activeLabel = label;
                activeText = roi.label;
                activeInk = ink;
            } else if (sr.width() >= label.width() && r.contains(label) &&
                       std::none_of(occupied.cbegin(), occupied.cend(), [&](const QRectF &other) {
                           return label.intersects(other);
                       })) {
                p.drawText(label, Qt::AlignCenter, roi.label);
                occupied.append(label);
            }
        }
        if (!activeText.isEmpty()) {
            p.fillRect(activeLabel, QColor(12, 22, 36, 222));
            p.setPen(activeInk);
            p.drawText(activeLabel, Qt::AlignCenter, activeText);
        }
        if (m_dragging) {
            p.setPen(QPen(QColor("#00ffff"), 1.5, Qt::DashLine));
            p.setBrush(QColor(0, 255, 255, 25));
            p.drawRect(screenRect(QRectF(m_dragStart, m_dragEnd).normalized()));
            p.setBrush(Qt::NoBrush);
        }
    }
    if (image && m_profilePosition.x() >= 0 && m_profilePosition.x() < m_data.width &&
        m_profilePosition.y() >= 0 && m_profilePosition.y() < m_data.height) {
        double x = r.left() + (m_profilePosition.x() + 0.5 - m_view.left()) / m_view.width() * r.width();
        double y = r.top() + (m_profilePosition.y() + 0.5 - m_view.top()) / m_view.height() * r.height();
        p.setPen(QPen(QColor("#00bfff"), 1.3, Qt::DashLine));
        p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
    }
    p.restore();
    p.setPen(QPen(Qt::black, 0.9));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    double sx = m_physicalAxes && image
                    ? m_xStep
                    : double(m_data.xAxis >= 0 ? m_data.strides.value(m_data.xAxis, 1) : 1),
           sy = m_physicalAxes && image
                    ? m_yStep
                    : double(m_data.yAxis >= 0 ? m_data.strides.value(m_data.yAxis, 1) : 1);
    const double xoffset = m_physicalAxes && image ? m_xOrigin : double(m_data.starts.value(m_data.xAxis, 0)),
                 yoffset = m_physicalAxes && image ? m_yOrigin : double(m_data.starts.value(m_data.yAxis, 0));
    const double xlo = xoffset + m_view.left() * sx, xhi = xoffset + m_view.right() * sx;
    const double ylo = image ? yoffset + m_view.top() * sy : inv(ymin),
                 yhi = image ? yoffset + m_view.bottom() * sy : inv(ymax);
    PlotStyle::axis(p, full, PlotStyle::ticks(xlo, xhi, std::max(2, int(r.width() / 100))), xlo, xhi, true,
                    false, image ? m_imageGrid : m_curveGrid, m_minorTicks);
    PlotStyle::axis(p, r, PlotStyle::ticks(ylo, yhi, std::max(2, int(r.height() / 65)), !image && m_log), ylo,
                    yhi, false, image, image ? m_imageGrid : m_curveGrid, m_minorTicks);
    p.drawText(QRectF(r.left() - 12, full.bottom() + (compact ? 28 : 36), r.width() + 24, 22), Qt::AlignCenter,
               !m_xLabel.isEmpty() ? m_xLabel
               : m_data.xAxis < 0  ? "Scalar"
               : compact          ? QString("Dim %1 / index").arg(m_data.xAxis)
                                   : QString("Dimension %1 / index").arg(m_data.xAxis));
    p.save();
    p.translate(b.left() + (compact ? 10 : 18), r.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-r.height() / 2 - 18, -10, r.height() + 36, 20), Qt::AlignCenter,
               !m_yLabel.isEmpty() ? m_yLabel
               : image && compact   ? QString("Dim %1 / index").arg(m_data.yAxis)
               : image             ? QString("Dimension %1 / index").arg(m_data.yAxis)
                                   : (m_log ? "Signal (a.u.; signed log1p scale)" : "Signal (a.u.)"));
    p.restore();
    if (image) {
        QRectF bar(r.right() + (compact ? 12 : 25), r.top(), compact ? 10 : 15, r.height());
        const auto [minimum, maximum] = colorRange();
        const bool constant = minimum == maximum;
        const bool showScale = m_lockedScale.has_value() || m_data.finiteCount;
        for (int i = 0; i < 256; ++i)
            p.fillRect(
                QRectF(bar.left(), bar.top() + i * bar.height() / 256, bar.width(), bar.height() / 256 + 1),
                showScale ? color(constant ? 0 : 1 - i / 255.0) : QColor(210, 210, 210));
        p.setPen(Qt::black);
        p.drawRect(bar);
        if (constant || !showScale)
            p.drawText(QRectF(bar.right() + 5, bar.center().y() - 10, 90, 20), Qt::AlignVCenter,
                       showScale ? number(minimum) : QString("—"));
        else {
            auto scale = PlotStyle::ticks(minimum, maximum, 4, m_log);
            double lo = tx(minimum), hi = tx(maximum);
            double previous = INFINITY;
            for (double v : scale.major) {
                double y = bar.bottom() - (tx(v) - lo) / (hi - lo) * bar.height();
                p.drawLine(QPointF(bar.left(), y), QPointF(bar.left() + 4, y));
                if (std::abs(y - previous) >= 24) {
                    p.drawText(QRectF(bar.right() + 5, y - 10, 90, 20), Qt::AlignVCenter,
                               PlotStyle::label(v, scale));
                    previous = y;
                }
            }
        }
        p.drawText(QRectF(bar.left(), bar.bottom() + 10, 80, 20), m_log ? "signed log1p" : "a.u.");
    }
}
QPointF ScientificPlot::toData(const QPointF &pos) const {
    const auto r = plotRect(rect());
    return QPointF(m_view.left() + (pos.x() - r.left()) / r.width() * m_view.width(),
                   m_view.top() + (pos.y() - r.top()) / r.height() * m_view.height());
}
QPoint ScientificPlot::sampleAt(const QPointF &point) const {
    if (m_data.values.isEmpty() || !plotRect(rect()).contains(point))
        return {-1, -1};
    // Image samples fill a pixel cell. Curve samples are centered on integer indices.
    const auto d = toData(point);
    const bool image = m_data.yAxis >= 0;
    const int x = image ? int(std::floor(d.x())) : qRound(d.x());
    return {std::clamp(x, 0, m_data.width - 1),
            image ? std::clamp(int(std::floor(d.y())), 0, m_data.height - 1) : 0};
}
void ScientificPlot::mouseMoveEvent(QMouseEvent *e) {
    m_hover = e->position();
    if (m_navigation == Navigation::Pan) {
        const auto delta = m_hover - m_navigationStart;
        const auto bounds = plotRect(rect());
        const auto x = m_initialView.left() - delta.x() * m_view.width() / bounds.width();
        const auto y = m_initialView.top() - delta.y() * m_view.height() / bounds.height();
        m_view.moveLeft(std::clamp(x, 0., std::max(0., m_data.width - m_view.width())));
        if (m_data.yAxis >= 0)
            m_view.moveTop(std::clamp(y, 0., std::max(0., m_data.height - m_view.height())));
        update();
        return;
    }
    if (m_profileDrag != ProfileDrag::None) {
        moveProfile(e->position());
        update();
        return;
    }
    auto hit = profileHit(e->position());
    if (hit == ProfileDrag::None && m_profilePicking &&
        (m_pickAnywhere || e->modifiers().testFlag(Qt::ControlModifier)) && m_data.yAxis >= 0 &&
        !m_data.values.isEmpty() && plotRect(rect()).contains(e->position()))
        hit = ProfileDrag::Both;
    if (hit == ProfileDrag::X)
        setCursor(Qt::SizeHorCursor);
    else if (hit == ProfileDrag::Y)
        setCursor(Qt::SizeVerCursor);
    else if (hit == ProfileDrag::Both)
        setCursor(Qt::SizeAllCursor);
    else if (m_navigationEnabled && plotRect(rect()).contains(m_hover) && !m_data.values.isEmpty())
        setCursor(Qt::CrossCursor);
    else
        unsetCursor();
    if (m_dragging) {
        const auto d = toData(m_hover);
        m_dragEnd = QPointF(std::clamp(d.x(), 0.0, double(m_data.width)),
                            std::clamp(d.y(), 0.0, double(m_data.height)));
    }
    const auto sample = sampleAt(m_hover);
    const int x = sample.x(), y = sample.y();
    if (x >= 0) {
        if (m_physicalAxes && m_data.yAxis >= 0)
            emit cursorChanged(QString("%1 = %2 mm   %3 = %4 mm   value = %5")
                                   .arg(m_xLabel.section(' ', 0, 0))
                                   .arg(m_xOrigin + (x + .5) * m_xStep, 0, 'g', 8)
                                   .arg(m_yLabel.section(' ', 0, 0))
                                   .arg(m_yOrigin + (y + .5) * m_yStep, 0, 'g', 8)
                                   .arg(m_data.values[y * m_data.width + x], 0, 'g', 12));
        else {
            const auto index = [this](int axis, int i) {
                return m_data.starts.value(axis, 0) + quint64(i) * m_data.strides.value(axis, 1);
            };
            auto text = QString("x = %1").arg(index(m_data.xAxis, x));
            if (!m_energy.empty()) {
                if (x)
                    text += QString("   ΔE = %1 eV").arg(1000. * (m_data.values[x] - m_data.values[x - 1]), 0, 'g', 6);
                if (m_energy.marks[x] != ScanEnergy::Mark::Normal)
                    text += "   " + ScanEnergy::label(m_energy.marks[x]);
            }
            if (m_data.yAxis >= 0)
                text += QString("   y = %1").arg(index(m_data.yAxis, y));
            const auto label = overlayAt(sample);
            if (!label.isEmpty())
                text.prepend(label + "   ");
            emit cursorChanged(text + QString("   value = %1").arg(m_data.values[y * m_data.width + x], 0, 'g', 12));
        }
    } else if (m_navigationEnabled)
        emit cursorChanged({});
    update();
}
void ScientificPlot::leaveEvent(QEvent *event) {
    if (m_navigation == Navigation::Idle && !m_dragging && m_profileDrag == ProfileDrag::None) {
        m_hover = {-1, -1};
        if (m_navigationEnabled)
            emit cursorChanged({});
        update();
    }
    QWidget::leaveEvent(event);
}
ScientificPlot::ProfileDrag ScientificPlot::profileHit(const QPointF &point) const {
    const auto r = plotRect(rect());
    if (!m_profilePicking || m_data.values.isEmpty() || m_data.yAxis < 0 || !r.contains(point) ||
        m_profilePosition.x() < 0 || m_profilePosition.y() < 0)
        return ProfileDrag::None;
    const double x = r.left() + (m_profilePosition.x() + 0.5 - m_view.left()) / m_view.width() * r.width();
    const double y = r.top() + (m_profilePosition.y() + 0.5 - m_view.top()) / m_view.height() * r.height();
    bool nearX = std::abs(point.x() - x) <= 6, nearY = std::abs(point.y() - y) <= 6;
    return nearX && nearY ? ProfileDrag::Both
           : nearX        ? ProfileDrag::X
           : nearY        ? ProfileDrag::Y
                          : ProfileDrag::None;
}
void ScientificPlot::moveProfile(const QPointF &point) {
    if (!m_profilePicking || m_data.values.isEmpty() || m_data.yAxis < 0)
        return;
    auto data = toData(point);
    QPoint next(std::clamp(int(std::floor(data.x())), 0, m_data.width - 1),
                std::clamp(int(std::floor(data.y())), 0, m_data.height - 1));
    if (m_profileDrag == ProfileDrag::X)
        next.setY(m_profilePosition.y());
    if (m_profileDrag == ProfileDrag::Y)
        next.setX(m_profilePosition.x());
    if (next != m_profilePosition)
        emit profilePointPicked(next);
}
void ScientificPlot::setRoiSelectionEnabled(bool enabled) {
    m_roiEnabled = enabled;
    m_dragging = false;
    setFocusPolicy(enabled ? Qt::StrongFocus : Qt::NoFocus);
    setToolTip(enabled ? tr("拖动框选当前晶体 · 滚轮缩放 · 双击复位 · Esc 取消框选")
                       : tr("滚轮缩放 · 双击复位"));
    update();
}
void ScientificPlot::setRoiOverlays(const QVector<CrystalRoi> &rois, const QString &selected) {
    setRoiEditorOverlays(rois, selected.isEmpty() ? QSet<QString>{} : QSet<QString>{selected}, {});
}
void ScientificPlot::setRoiEditorOverlays(const QVector<CrystalRoi> &rois, const QSet<QString> &selected,
                                           const QSet<QString> &guides) {
    m_rois = rois;
    m_selectedRois = selected;
    m_guides = guides;
    update();
}
void ScientificPlot::mousePressEvent(QMouseEvent *e) {
    const bool navigate = m_roiEnabled || m_profilePicking
        ? m_forceZoom && !e->modifiers().testFlag(Qt::ControlModifier)
        : m_navigationEnabled;
    if (navigate && !m_data.values.isEmpty() &&
        (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton) && plotRect(rect()).contains(e->position())) {
        setFocus(Qt::MouseFocusReason);
        m_navigationStart = m_hover = e->position();
        m_initialView = m_view;
        m_navigation = e->button() == Qt::MiddleButton || e->modifiers().testFlag(Qt::ShiftModifier)
                           ? Navigation::Pan : Navigation::Zoom;
        setCursor(m_navigation == Navigation::Pan ? Qt::ClosedHandCursor : Qt::CrossCursor);
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton && m_profilePicking && m_data.yAxis >= 0 && !m_data.values.isEmpty() &&
        !(m_roiEnabled && e->modifiers().testFlag(Qt::ShiftModifier)) &&
        plotRect(rect()).contains(e->position())) {
        auto hit =
            e->modifiers().testFlag(Qt::ControlModifier) ? ProfileDrag::Both : profileHit(e->position());
        if (m_pickAnywhere && hit == ProfileDrag::None)
            hit = ProfileDrag::Both;
        if (hit != ProfileDrag::None) {
            setFocus();
            m_dragging = false;
            m_profileDrag = hit;
            setCursor(hit == ProfileDrag::X   ? Qt::SizeHorCursor
                      : hit == ProfileDrag::Y ? Qt::SizeVerCursor
                                              : Qt::SizeAllCursor);
            moveProfile(e->position());
            e->accept();
            return;
        }
    }
    if (m_roiEnabled && !m_data.values.isEmpty() && m_data.yAxis >= 0 && e->button() == Qt::LeftButton &&
        plotRect(rect()).contains(e->position())) {
        setFocus();
        m_dragging = true;
        m_screenStart = e->position();
        m_dragStart = m_dragEnd = toData(e->position());
        update();
    } else
        QWidget::mousePressEvent(e);
}
QString ScientificPlot::overlayAt(const QPoint &pixel) const {
    QString guide;
    if (pixel.x() >= 0 && pixel.y() >= 0)
        for (const auto &roi : m_rois)
            if (roi.state != RoiState::Pending && roi.rect.contains(pixel)) {
                if (!m_guides.contains(roi.label))
                    return roi.label;
                guide = roi.label;
            }
    return guide;
}
void ScientificPlot::pickOverlay(const QPointF &position, bool toggle) {
    const auto label = overlayAt(sampleAt(position));
    if (!label.isEmpty())
        emit roiClicked(label, toggle);
}

void ScientificPlot::mouseReleaseEvent(QMouseEvent *e) {
    if (m_navigation != Navigation::Idle) {
        const auto delta = e->position() - m_navigationStart;
        const bool image = m_data.yAxis >= 0;
        if (m_navigation == Navigation::Zoom && delta.manhattanLength() < 4) {
            if (e->modifiers().testFlag(Qt::ControlModifier)) {
                const auto sample = sampleAt(e->position());
                if (sample.x() >= 0)
                    emit samplePicked(sample);
            } else if (image)
                pickOverlay(e->position());
        } else if (m_navigation == Navigation::Zoom && std::abs(delta.x()) >= 5 &&
            (!image || std::abs(delta.y()) >= 5)) {
            auto selection = QRectF(toData(m_navigationStart), toData(e->position())).normalized();
            if (!image) {
                selection.setTop(0);
                selection.setBottom(1);
            }
            selection = selection.intersected(m_view);
            if (selection.width() >= 1 && selection.height() >= 1)
                m_view = selection;
        }
        m_navigation = Navigation::Idle;
        unsetCursor();
        update();
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton && m_profileDrag != ProfileDrag::None) {
        moveProfile(e->position());
        m_profileDrag = ProfileDrag::None;
        unsetCursor();
        e->accept();
        return;
    }
    if (!m_dragging || e->button() != Qt::LeftButton)
        return;
    m_dragging = false;
    auto end = toData(e->position());
    auto area = QRectF(m_dragStart, end).normalized();
    int x1 = std::max(0, int(std::floor(area.left()))), y1 = std::max(0, int(std::floor(area.top())));
    int x2 = std::min(m_data.width, int(std::ceil(area.right()))),
        y2 = std::min(m_data.height, int(std::ceil(area.bottom())));
    if ((e->position() - m_screenStart).manhattanLength() >= 4 && x2 > x1 && y2 > y1)
        emit rectangleSelected(QRect(x1, y1, x2 - x1, y2 - y1));
    else if ((e->position() - m_screenStart).manhattanLength() < 4) {
        if (e->modifiers().testFlag(Qt::ShiftModifier)) {
            const auto sample = sampleAt(e->position());
            if (sample.x() >= 0)
                emit samplePicked(sample);
        } else {
            pickOverlay(e->position(), e->modifiers().testFlag(Qt::ControlModifier));
        }
    }
    update();
}
void ScientificPlot::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape && m_navigation != Navigation::Idle) {
        m_navigation = Navigation::Idle;
        m_view = m_initialView;
        unsetCursor();
        update();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_profileDrag != ProfileDrag::None) {
        m_profileDrag = ProfileDrag::None;
        unsetCursor();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape && m_dragging) {
        m_dragging = false;
        update();
        e->accept();
    } else
        QWidget::keyPressEvent(e);
}
void ScientificPlot::mouseDoubleClickEvent(QMouseEvent *) {
    resetView();
}
void ScientificPlot::wheelEvent(QWheelEvent *e) {
    if (m_navigation != Navigation::Idle)
        return;
    m_profileDrag = ProfileDrag::None;
    unsetCursor();
    m_dragging = false;
    if (m_data.values.isEmpty() || !plotRect(rect()).contains(e->position()))
        return;
    auto center = toData(e->position());
    double factor = e->angleDelta().y() > 0 ? 0.8 : 1.25;
    double w = std::clamp(m_view.width() * factor, std::min(4.0, double(m_data.width)), double(m_data.width));
    double h = m_data.yAxis >= 0 ? std::clamp(m_view.height() * factor, std::min(4.0, double(m_data.height)),
                                              double(m_data.height))
                                 : 1;
    double left = std::clamp(center.x() - (center.x() - m_view.left()) * w / m_view.width(), 0.0,
                             double(m_data.width) - w);
    double top = std::clamp(center.y() - (center.y() - m_view.top()) * h / m_view.height(), 0.0,
                            double(m_data.height) - h);
    m_view = QRectF(left, top, w, h);
    update();
    e->accept();
}

void ScientificPlot::contextMenuEvent(QContextMenuEvent *e) {
    QMenu menu(this);
    menu.addAction(tr("复位"), this, &ScientificPlot::resetView);
    if (m_roiEnabled || m_profilePicking) {
        auto *zoom = menu.addAction(tr("左键框选放大"));
        zoom->setObjectName("PlotBoxZoomMode");
        zoom->setCheckable(true);
        zoom->setChecked(m_forceZoom);
        connect(zoom, &QAction::toggled, this, [this](bool enabled) { m_forceZoom = enabled; });
    }
    const bool image = m_data.yAxis >= 0;
    auto grid = menu.addAction(tr("网格"));
    grid->setCheckable(true);
    grid->setChecked(image ? m_imageGrid : m_curveGrid);
    connect(grid, &QAction::toggled, this, [this, image](bool v) {
        (image ? m_imageGrid : m_curveGrid) = v;
        update();
    });
    auto minor = menu.addAction(tr("次刻度"));
    minor->setCheckable(true);
    minor->setChecked(m_minorTicks);
    connect(minor, &QAction::toggled, this, [this](bool v) {
        m_minorTicks = v;
        update();
    });
    menu.addSeparator();
    PlotUi::addSaveImageAction(menu, this, QStringLiteral("plot.png"), [this] {
        QImage image(size(), QImage::Format_RGB32);
        QPainter painter(&image);
        draw(painter, rect(), false);
        painter.end();
        return image;
    })->setEnabled(!m_data.values.isEmpty());
    menu.exec(e->globalPos());
}
