#include "RootCanvas.h"
#include "RootStyle.h"
#include "PlotStyle.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QPainterPath>
#include <QWheelEvent>
#include <limits>

namespace compare {
namespace {
constexpr double nan = std::numeric_limits<double>::quiet_NaN();

QString axisLabel(const EnergyGroup &group, const QVector<PreparedSeries> &curves) {
    if (group.comparison.mode == ComparisonMode::Ratio)
        return QStringLiteral("Intensity ratio");
    const auto unit = [](const Normalization &settings) {
        switch (settings.mode) {
        case NormalizationMode::None: return QStringLiteral("Intensity");
        case NormalizationMode::Area:
            return settings.percent ? QStringLiteral("Intensity (%/eV)") : QStringLiteral("Intensity (eV⁻¹)");
        case NormalizationMode::Peak: return QStringLiteral("Relative intensity");
        case NormalizationMode::EdgeStep: return QStringLiteral("Relative to pre-edge");
        }
        return QString{};
    };
    QString label;
    for (const auto &curve : curves) {
        if (curve.plotted.isEmpty())
            continue;
        const auto current = unit(curve.effective.settings);
        if (!label.isEmpty() && current != label)
            return QStringLiteral("Intensity (per series)");
        label = current;
    }
    return label.isEmpty() ? unit(group.normalization) : label;
}

QString annotation(const EnergyGroup &group) {
    QString mode;
    switch (group.normalization.mode) {
    case NormalizationMode::None: mode = QStringLiteral("No normalisation"); break;
    case NormalizationMode::Area: mode = QStringLiteral("Area normalised"); break;
    case NormalizationMode::Peak: mode = QStringLiteral("Peak normalised"); break;
    case NormalizationMode::EdgeStep: mode = QStringLiteral("Pre-edge normalised"); break;
    }
    return QStringLiteral("%1, %2–%3 eV").arg(mode).arg(group.window.low).arg(group.window.high);
}

Range extent(double low, double high, bool log) {
    if (!std::isfinite(low) || !std::isfinite(high))
        return {0, 1};
    if (high == low) {
        const double padding = log ? .5 : std::max(1., std::abs(high) * .05);
        return {low - padding, high + padding};
    }
    return {low, high};
}

double axisValue(double value, bool log) {
    if (log)
        return value > 0 ? std::log10(value) : nan;
    return PlotStyle::transform(value, false);
}
} // namespace

QVector<PreparedSeries> prepare(const EnergyGroup &group, const QHash<QString, SpectrumFile> &files) {
    QVector<PreparedSeries> curves;
    const PreparedSeries *reference = nullptr;
    curves.reserve(group.series.size());
    for (const auto &series : group.series) {
        PreparedSeries curve;
        curve.style = series;
        curve.effective = series.normalizationOverride.value_or(SeriesNormalization{group.window, group.normalization});
        const auto found = files.constFind(series.sourcePath);
        if (!series.available)
            curve.error = QCoreApplication::translate("CompareCanvas", "源文件缺失。");
        else if (found == files.cend())
            curve.error = QCoreApplication::translate("CompareCanvas", "源文件未读取。");
        else if (!found->error.isEmpty())
            curve.error = found->error;
        else {
            curve.warnings = found->warnings;
            const auto channel = found->channels.indexOf(series.channel);
            if (channel < 0) {
                curve.error = QCoreApplication::translate("CompareCanvas", "找不到通道 %1。").arg(series.channel);
            } else {
                curve.energy = found->energy;
                curve.raw = found->values[channel];
                curve.normalized = normalize(curve.energy, curve.raw, curve.effective.window, curve.effective.settings);
                curve.error = curve.normalized.error;
                if (curve.normalized.coverage > 0 && curve.normalized.coverage < .9)
                    curve.warnings.append(QCoreApplication::translate("CompareCanvas", "能区覆盖率 %1%").arg(curve.normalized.coverage * 100, 0, 'f', 1));
            }
        }
        curves.append(std::move(curve));
    }
    if (group.comparison.mode == ComparisonMode::Ratio) {
        for (const auto &curve : std::as_const(curves))
            if (curve.style.id == group.comparison.reference && curve.error.isEmpty()) {
                reference = &curve;
                break;
            }
    }
    qsizetype count = 0;
    for (const auto &curve : std::as_const(curves))
        if (curve.style.visible && curve.error.isEmpty())
            ++count;
    qsizetype order = 0;
    for (auto &curve : curves) {
        if (!curve.style.visible || !curve.error.isEmpty())
            continue;
        if (group.comparison.mode == ComparisonMode::Ratio && !reference) {
            curve.warnings.append(QCoreApplication::translate("CompareCanvas", "请选择有效的参考系列。"));
            continue;
        }
        const double shift = group.comparison.mode == ComparisonMode::Waterfall
            ? group.comparison.offset * double(group.comparison.reverse ? count - 1 - order : order) : 0;
        ++order;
        curve.plotted.reserve(curve.energy.size());
        for (qsizetype i = 0; i < curve.energy.size(); ++i) {
            double value = curve.normalized.values[i];
            if (reference) {
                const double denominator = interpolate(reference->energy, reference->normalized.values, curve.energy[i]);
                value = denominator == 0 ? nan : value / denominator;
            }
            value = value * curve.style.scale + curve.style.offset + shift;
            curve.plotted.append(std::isfinite(value) ? value : nan);
        }
        if (reference && std::none_of(curve.plotted.begin(), curve.plotted.end(),
                                      [](double value) { return std::isfinite(value); }))
            curve.warnings.append(QCoreApplication::translate("CompareCanvas", "参考谱在共同区间没有可用除数。"));
    }
    return curves;
}

RootCanvas::RootCanvas(QWidget *parent) : QWidget(parent) {
    setMinimumSize(410, 260);
    setMouseTracking(true);
    setObjectName(QStringLiteral("compareCanvas"));
}

void RootCanvas::setData(const EnergyGroup &group, QVector<PreparedSeries> curves) {
    group_ = group;
    curves_ = std::move(curves);
    home_ = automaticView();
    zoom_.reset();
    cursor_.reset();
    update();
}

void RootCanvas::setAxisLabels(const QString &x, const QString &y) {
    xLabel_ = x;
    yLabel_ = y;
    update();
}

RootCanvas::View RootCanvas::automaticView() const {
    double xMin = std::numeric_limits<double>::infinity();
    double xMax = -xMin;
    double yMin = xMin;
    double yMax = xMax;
    for (const auto &curve : curves_) {
        for (qsizetype i = 0; i < curve.plotted.size(); ++i) {
            const double y = axisValue(curve.plotted[i], group_.plot.logY);
            const double x = curve.energy[i];
            if (!std::isfinite(y))
                continue;
            xMin = std::min(xMin, x);
            xMax = std::max(xMax, x);
            if (group_.plot.xRange && (x < group_.plot.xRange->low || x > group_.plot.xRange->high))
                continue;
            yMin = std::min(yMin, y);
            yMax = std::max(yMax, y);
        }
    }
    auto y = extent(yMin, yMax, group_.plot.logY);
    if (group_.plot.yRange)
        y = {axisValue(group_.plot.yRange->low, group_.plot.logY), axisValue(group_.plot.yRange->high, group_.plot.logY)};
    else {
        const double padding = (y.high - y.low) * .07;
        y.low -= padding;
        y.high += padding;
    }
    return {group_.plot.xRange.value_or(std::isfinite(xMin) ? extent(xMin, xMax, false) : group_.window), y};
}

QRectF RootCanvas::plotRect(QSizeF size) const {
    return QRectF(88, 19, std::max(1., size.width() - 110), std::max(1., size.height() - 81));
}

void RootCanvas::paintFigure(QPainter &p, QSizeF size) const {
    p.save();
    p.fillRect(QRectF(QPointF{}, size), Qt::white);
    const auto box = plotRect(size);
    const auto view = zoom_.value_or(home_);
    const auto atX = [&](double x) {
        const double f = (PlotStyle::transform(x, false) - view.x.low) / (view.x.high - view.x.low);
        return group_.plot.invertX ? box.right() - f * box.width() : box.left() + f * box.width();
    };
    const auto atY = [&](double y) {
        return box.bottom() - (y - view.y.low) / (view.y.high - view.y.low) * box.height();
    };

    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(RootStyle::font(14));
    const auto xs = PlotStyle::ticks(view.x.low, view.x.high, int(box.width() / 79));
    auto ys = PlotStyle::ticks(view.y.low, view.y.high, int(box.height() / 45));
    if (group_.plot.logY && view.y.high - view.y.low >= 1 && view.y.high - view.y.low < 16) {
        const int first = int(std::floor(view.y.low));
        const int last = int(std::ceil(view.y.high));
        ys.major.clear();
        ys.minor.clear();
        for (int decade = first; decade <= last; ++decade) {
            if (decade >= view.y.low && decade <= view.y.high)
                ys.major.append(decade);
            for (int multiple = 2; multiple <= 9; ++multiple) {
                const double tick = decade + std::log10(double(multiple));
                if (tick >= view.y.low && tick <= view.y.high)
                    ys.minor.append(tick);
            }
        }
    }
    if (group_.plot.grid) {
        p.setPen(QPen(QColor("#d2d2d2"), 1, Qt::DotLine));
        for (double tick : xs.major)
            p.drawLine(QPointF(atX(tick), box.top()), QPointF(atX(tick), box.bottom()));
        for (double tick : ys.major)
            p.drawLine(QPointF(box.left(), atY(tick)), QPointF(box.right(), atY(tick)));
    }

    p.save();
    p.setClipRect(box);
    for (const auto &curve : curves_) {
        if (curve.plotted.isEmpty())
            continue;
        QColor color(curve.style.colorKey);
        if (!color.isValid())
            color = Qt::black;
        p.setPen(QPen(color, curve.style.lineWidth));
        QPainterPath path;
        QVector<QPointF> markers;
        bool connected = false;
        for (qsizetype i = 0; i < curve.plotted.size(); ++i) {
            const QPointF point(atX(curve.energy[i]), atY(axisValue(curve.plotted[i], group_.plot.logY)));
            if (!std::isfinite(point.x()) || !std::isfinite(point.y())) {
                connected = false;
                continue;
            }
            if (connected)
                path.lineTo(point);
            else
                path.moveTo(point);
            connected = true;
            if (curve.style.marker != QStringLiteral("none") && box.contains(point))
                markers.append(point);
        }
        p.drawPath(path);
        p.setBrush(color);
        p.setPen(Qt::NoPen);
        for (const auto &point : markers)
            RootStyle::drawMarker(p, point, curve.style.marker);
        p.setBrush(Qt::NoBrush);
    }
    p.restore();

    p.setPen(Qt::black);
    p.drawRect(box);
    for (const auto &ticks : {xs.minor, xs.major}) {
        const bool major = ticks == xs.major;
        const int length = major ? 8 : 4;
        for (double tick : ticks) {
            const double x = atX(tick);
            p.drawLine(QPointF(x, box.top()), QPointF(x, box.top() + length));
            p.drawLine(QPointF(x, box.bottom()), QPointF(x, box.bottom() - length));
            if (major)
                p.drawText(QRectF(x - 45, box.bottom() + 3, 90, 22), Qt::AlignHCenter, PlotStyle::label(tick, xs));
        }
    }
    for (const auto &ticks : {ys.minor, ys.major}) {
        const bool major = ticks == ys.major;
        const int length = major ? 8 : 4;
        for (double tick : ticks) {
            const double y = atY(tick);
            p.drawLine(QPointF(box.left(), y), QPointF(box.left() + length, y));
            p.drawLine(QPointF(box.right(), y), QPointF(box.right() - length, y));
            if (major) {
                const auto label = group_.plot.logY ? QString::number(std::pow(10., tick), 'g', 3)
                                                   : PlotStyle::label(tick, ys);
                p.drawText(QRectF(19, y - 11, box.left() - 24, 22), Qt::AlignRight | Qt::AlignVCenter, label);
            }
        }
    }

    p.setFont(RootStyle::font(16));
    p.drawText(QRectF(box.left(), box.bottom() + 29, box.width(), 24), Qt::AlignCenter,
               xLabel_.isEmpty() ? QStringLiteral("Energy transfer (eV)") : xLabel_);
    p.save();
    p.translate(13, box.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-box.height() / 2, -12, box.height(), 24), Qt::AlignCenter,
               yLabel_.isEmpty() ? axisLabel(group_, curves_) : yLabel_);
    p.restore();

    p.setFont(RootStyle::font(14));
    const QFontMetricsF metrics(p.font());
    QStringList names;
    double legendWidth = 0;
    const double nameSpace = std::max(10., box.width() * .65 - 46);
    for (const auto &curve : curves_) {
        if (curve.plotted.isEmpty())
            continue;
        const auto name = metrics.elidedText(curve.style.displayName, Qt::ElideRight, nameSpace);
        legendWidth = std::max(legendWidth, metrics.horizontalAdvance(name));
        names.append(name);
    }
    const double lineHeight = metrics.height() + 2;
    const auto legend = QRectF(box.right() - legendWidth - 48, box.top() + lineHeight + 11, legendWidth + 40,
                               names.size() * lineHeight + 8);
    if (yLabel_.isEmpty())
        p.drawText(QRectF(box.left() + 9, box.top() + 8, box.width() - 18, lineHeight), Qt::AlignVCenter,
                   metrics.elidedText(annotation(group_), Qt::ElideRight, box.width() - 18));
    if (!names.isEmpty()) {
        p.save();
        p.setClipRect(box.adjusted(1, 1, -1, -1));
        p.drawRect(legend);
        qsizetype i = 0;
        for (const auto &curve : curves_) {
            if (curve.plotted.isEmpty())
                continue;
            const double y = legend.top() + 4 + (i + .5) * lineHeight;
            const QColor color(curve.style.colorKey);
            p.setPen(QPen(color, curve.style.lineWidth));
            p.drawLine(QPointF(legend.left() + 6, y), QPointF(legend.left() + 28, y));
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            RootStyle::drawMarker(p, QPointF(legend.left() + 17, y), curve.style.marker);
            p.setBrush(Qt::NoBrush);
            p.setPen(Qt::black);
            p.drawText(QRectF(legend.left() + 34, y - lineHeight / 2, legendWidth, lineHeight),
                       Qt::AlignVCenter, names[i]);
            ++i;
        }
        p.restore();
    }
    p.restore();
}

void RootCanvas::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    paintFigure(painter, size());
    if (cursor_ && plotRect(size()).contains(*cursor_)) {
        const auto position = toData(*cursor_);
        painter.setFont(RootStyle::font(12));
        painter.setPen(QColor("#515151"));
        painter.drawText(QRectF(0, height() - 22, width() - 22, 18), Qt::AlignRight,
                         QStringLiteral("%1 eV   %2").arg(position.x(), 0, 'g', 8)
                             .arg(group_.plot.logY ? std::pow(10., position.y()) : position.y(), 0, 'g', 6));
    }
}

QPointF RootCanvas::toData(QPointF position) const {
    const auto box = plotRect(size());
    const auto view = zoom_.value_or(home_);
    const double u = (position.x() - box.left()) / box.width();
    const double v = (box.bottom() - position.y()) / box.height();
    return {view.x.low + (group_.plot.invertX ? 1 - u : u) * (view.x.high - view.x.low),
            view.y.low + v * (view.y.high - view.y.low)};
}

void RootCanvas::mouseMoveEvent(QMouseEvent *event) {
    cursor_ = event->position();
    if (dragStart_) {
        const auto box = plotRect(size());
        const auto delta = *cursor_ - *dragStart_;
        const double dx = delta.x() / box.width() * (dragView_.x.high - dragView_.x.low)
            * (group_.plot.invertX ? 1 : -1);
        const double dy = delta.y() / box.height() * (dragView_.y.high - dragView_.y.low);
        const View moved{{dragView_.x.low + dx, dragView_.x.high + dx},
                         {dragView_.y.low + dy, dragView_.y.high + dy}};
        if (moved.x.valid() && moved.y.valid())
            zoom_ = moved;
    }
    update();
}

void RootCanvas::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && plotRect(size()).contains(event->position())) {
        dragStart_ = event->position();
        dragView_ = zoom_.value_or(home_);
        setCursor(Qt::ClosedHandCursor);
    }
}

void RootCanvas::mouseReleaseEvent(QMouseEvent *) {
    dragStart_.reset();
    unsetCursor();
}

void RootCanvas::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        zoom_.reset();
        dragStart_.reset();
        update();
    }
}

void RootCanvas::wheelEvent(QWheelEvent *event) {
    if (!plotRect(size()).contains(event->position()))
        return;
    const auto center = toData(event->position());
    const double factor = std::pow(.85, event->angleDelta().y() / 120.);
    const auto view = zoom_.value_or(home_);
    const auto around = [factor](Range range, double point) {
        return Range{point + (range.low - point) * factor, point + (range.high - point) * factor};
    };
    const View next{around(view.x, center.x()), around(view.y, center.y())};
    if (next.x.valid() && next.y.valid())
        zoom_ = next;
    event->accept();
    update();
}

void RootCanvas::leaveEvent(QEvent *) {
    cursor_.reset();
    update();
}
} // namespace compare
