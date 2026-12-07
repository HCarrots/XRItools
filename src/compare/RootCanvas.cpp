#include "RootCanvas.h"
#include "RootStyle.h"
#include "PlotStyle.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QApplication>
#include <QKeyEvent>
#include <QFrame>
#include <QPainterPath>
#include <QWheelEvent>
#include <limits>
#include <algorithm>

namespace compare {
namespace {
constexpr double nan = std::numeric_limits<double>::quiet_NaN();

QString axisLabel(const EnergyGroup &group, const QVector<PreparedSeries> &curves, bool display) {
    const auto text = [display](const char *source, const char *figure) {
        return display ? QCoreApplication::translate("CompareCanvas", source) : QString::fromUtf8(figure);
    };
    if (group.comparison.mode == ComparisonMode::Ratio)
        return text(QT_TRANSLATE_NOOP("CompareCanvas", "强度比"), "Intensity ratio");
    const auto unit = [&text](const Normalization &settings) {
        switch (settings.mode) {
        case NormalizationMode::None:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "强度"), "Intensity");
        case NormalizationMode::Area:
            return settings.percent ? text(QT_TRANSLATE_NOOP("CompareCanvas", "强度 (%/eV)"), "Intensity (%/eV)")
                : text(QT_TRANSLATE_NOOP("CompareCanvas", "强度 (eV⁻¹)"), u8"Intensity (eV⁻¹)");
        case NormalizationMode::Peak:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "相对强度"), "Relative intensity");
        case NormalizationMode::EdgeStep:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "相对前边强度"), "Relative to pre-edge");
        }
        return QString{};
    };
    QString label;
    for (const auto &curve : curves) {
        if (curve.plotted.isEmpty())
            continue;
        const auto current = unit(curve.effective.settings);
        if (!label.isEmpty() && current != label)
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "强度（按系列）"), "Intensity (per series)");
        label = current;
    }
    return label.isEmpty() ? unit(group.normalization) : label;
}

QString annotation(const EnergyGroup &group, bool display) {
    QString mode;
    switch (group.normalization.mode) {
    case NormalizationMode::None:
        mode = display ? QCoreApplication::translate("CompareCanvas", "未归一化") : QStringLiteral("No normalisation");
        break;
    case NormalizationMode::Area:
        mode = display ? QCoreApplication::translate("CompareCanvas", "面积归一化") : QStringLiteral("Area normalised");
        break;
    case NormalizationMode::Peak:
        mode = display ? QCoreApplication::translate("CompareCanvas", "峰值归一化") : QStringLiteral("Peak normalised");
        break;
    case NormalizationMode::EdgeStep:
        mode = display ? QCoreApplication::translate("CompareCanvas", "前边区归一化") : QStringLiteral("Pre-edge normalised");
        break;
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
        const auto found = files.constFind(series.dataKey());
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
    setMinimumSize(370, 240);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setObjectName("PlotCanvas");
    const QStringList names{"NormalizationBand", "PreEdgeBand", "BaselineBand"};
    const QStringList descriptions{tr("归一化窗口"), tr("前边区窗口"), tr("基线窗口")};
    for (int i = 0; i < 3; ++i) {
        auto *band = new QWidget(this);
        bands_[i] = band;
        band->setObjectName(names[i]);
        band->setAccessibleName(descriptions[i]);
        band->setToolTip(descriptions[i]);
        band->setAttribute(Qt::WA_TransparentForMouseEvents);
        band->setFocusPolicy(Qt::StrongFocus);
        band->installEventFilter(this);
        band->hide();
    }
}

void RootCanvas::setData(const EnergyGroup &group, QVector<PreparedSeries> curves) {
    group_ = group;
    curves_ = std::move(curves);
    home_ = automaticView();
    positionBands();
    update();
}

void RootCanvas::setView(std::optional<View> view) {
    zoom_ = view;
    positionBands();
    update();
}

void RootCanvas::lockView() {
    setView(zoom_.value_or(home_));
}

void RootCanvas::setEditing(bool enabled) {
    editing_ = enabled;
    positionBands();
    update();
}

void RootCanvas::setSelection(const QStringList &ids) {
    selected_ = ids;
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
    paintPlot(p, size, false);
}

void RootCanvas::paintDisplay(QPainter &p, QSizeF size) const {
    paintPlot(p, size, true);
}

void RootCanvas::paintPlot(QPainter &p, QSizeF size, bool interactive) const {
    if (interactive)
        legendHits_.clear();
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
        p.setPen(QPen(color, curve.style.lineWidth + (interactive && selected_.contains(curve.style.id) ? 1 : 0)));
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
               xLabel_.isEmpty() ? (interactive ? tr("能量损失 (eV)") : QStringLiteral("Energy transfer (eV)")) : xLabel_);
    p.save();
    p.translate(13, box.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-box.height() / 2, -12, box.height(), 24), Qt::AlignCenter,
               yLabel_.isEmpty() ? axisLabel(group_, curves_, interactive) : yLabel_);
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
                   metrics.elidedText(annotation(group_, interactive), Qt::ElideRight, box.width() - 18));
    if (!names.isEmpty()) {
        p.save();
        p.setClipRect(box.adjusted(1, 1, -1, -1));
        p.drawRect(legend);
        qsizetype i = 0;
        for (const auto &curve : curves_) {
            if (curve.plotted.isEmpty())
                continue;
            const double y = legend.top() + 4 + (i + .5) * lineHeight;
            if (interactive)
                legendHits_.append({QRectF(legend.left(), y - lineHeight / 2, legend.width(), lineHeight)
                    .intersected(box), curve.style.id});
            const QColor color(curve.style.colorKey);
            p.setPen(QPen(color, curve.style.lineWidth + (interactive && selected_.contains(curve.style.id) ? 1 : 0)));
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

namespace {
const QColor bandColors[] = {QColor("#164d90"), QColor("#14552f"), QColor("#674800")};

double segmentDistance(QPointF point, QPointF first, QPointF second) {
    const auto delta = second - first;
    const auto length = QPointF::dotProduct(delta, delta);
    const auto t = length > 0 ? std::clamp(QPointF::dotProduct(point - first, delta) / length, 0., 1.) : 0.;
    const auto offset = point - first - t * delta;
    return QPointF::dotProduct(offset, offset);
}
}

void RootCanvas::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    paintPlot(painter, size(), true);
    for (int i = 0; i < 3; ++i) {
        auto *band = bands_[i];
        if (band->isHidden())
            continue;
        const auto rect = band->geometry().adjusted(0, 0, -1, -1);
        auto color = bandColors[i];
        const bool active = i == Window || (i == PreEdge && group_.normalization.mode == NormalizationMode::EdgeStep)
                            || (i == Baseline && group_.normalization.baselineEnabled);
        color.setAlpha(active ? 65 : 30);
        painter.fillRect(rect, color);
        painter.setPen(QPen(bandColors[i], band->hasFocus() ? 2 : 1, active ? Qt::SolidLine : Qt::DashLine));
        painter.drawRect(rect);
        painter.drawLine(rect.left() + 3, rect.top() + 2, rect.left() + 3, rect.bottom() - 2);
        painter.drawLine(rect.right() - 3, rect.top() + 2, rect.right() - 3, rect.bottom() - 2);
    }
}

Range RootCanvas::bandRange(int band) const {
    return band == Window ? group_.window : band == PreEdge ? group_.normalization.edge : group_.normalization.baseline;
}

void RootCanvas::positionBands() {
    const auto box = plotRect(size());
    for (int i = 0; i < 3; ++i) {
        auto *band = bands_[i];
        band->setVisible(editing_);
        if (!editing_)
            continue;
        const auto range = bandRange(i);
        const double a = toScreen(range.low, 0).x();
        const double b = toScreen(range.high, 0).x();
        const int left = qRound(std::clamp(std::min(a, b), box.left(), box.right() - 12));
        const int right = qRound(std::clamp(std::max(a, b), double(left + 12), box.right()));
        band->setGeometry(left, qRound(box.bottom()) - 14 * (i + 1), right - left, 12);
        band->setAccessibleDescription(tr("%1 – %2 eV").arg(range.low).arg(range.high));
        band->setToolTip(tr("%1：%2").arg(band->accessibleName(), band->accessibleDescription()));
    }
}

int RootCanvas::hitBand(QPointF point) const {
    if (editing_)
        for (int i = 0; i < 3; ++i)
            if (bands_[i]->geometry().contains(point.toPoint()))
                return i;
    return -1;
}

double RootCanvas::screenEnergy(double x, const View &view) const {
    const auto box = plotRect(size());
    const double u = (x - box.left()) / box.width();
    return view.x.low + (group_.plot.invertX ? 1 - u : u) * (view.x.high - view.x.low);
}

QPointF RootCanvas::toData(QPointF position) const {
    const auto box = plotRect(size());
    const auto view = zoom_.value_or(home_);
    return {screenEnergy(position.x(), view),
            view.y.low + (box.bottom() - position.y()) / box.height() * (view.y.high - view.y.low)};
}

QPointF RootCanvas::toScreen(double energy, double intensity) const {
    const auto box = plotRect(size());
    const auto view = zoom_.value_or(home_);
    const double u = (energy - view.x.low) / (view.x.high - view.x.low);
    return {box.left() + (group_.plot.invertX ? 1 - u : u) * box.width(),
            box.bottom() - (axisValue(intensity, group_.plot.logY) - view.y.low) / (view.y.high - view.y.low) * box.height()};
}

QString RootCanvas::hitSeries(QPointF point) const {
    for (const auto &[rect, id] : legendHits_)
        if (rect.contains(point))
            return id;
    if (!plotRect(size()).contains(point))
        return {};
    double best = 36.;
    QString hit;
    for (auto curve = curves_.crbegin(); curve != curves_.crend(); ++curve) {
        QPointF last(nan, nan);
        for (qsizetype i = 0; i < curve->plotted.size(); ++i) {
            const auto next = toScreen(curve->energy[i], curve->plotted[i]);
            if (std::isfinite(next.y())) {
                const auto distance = segmentDistance(point, std::isfinite(last.y()) ? last : next, next);
                if (distance < best) {
                    best = distance;
                    hit = curve->style.id;
                }
            }
            last = next;
        }
    }
    return hit;
}

void RootCanvas::mouseMoveEvent(QMouseEvent *event) {
    const auto point = event->position();
    if (plotRect(size()).contains(point)) {
        const auto position = toData(point);
        const auto value = group_.plot.logY ? std::pow(10., position.y()) : position.y();
        QString unit;
        if (group_.comparison.mode != ComparisonMode::Ratio && group_.normalization.mode == NormalizationMode::Area)
            unit = group_.normalization.percent ? " %/eV" : QStringLiteral(" eV⁻¹");
        emit cursorMoved(tr("x = %1 eV, y = %2%3").arg(position.x(), 0, 'f', 1).arg(value, 0, 'g', 5).arg(unit));
    } else {
        emit cursorMoved({});
    }
    if (!dragStart_) {
        const int band = hitBand(point);
        if (band >= 0) {
            const auto rect = bands_[band]->geometry();
            setCursor(point.x() - rect.left() <= 6 || rect.right() - point.x() <= 6
                ? Qt::SizeHorCursor : Qt::OpenHandCursor);
        } else {
            unsetCursor();
        }
        return;
    }
    const auto delta = point - *dragStart_;
    if (!moved_ && (std::abs(delta.x()) + std::abs(delta.y()) < QApplication::startDragDistance()))
        return;
    moved_ = true;
    if (bandDrag_) {
        auto &drag = *bandDrag_;
        const double dx = screenEnergy(point.x(), dragView_) - screenEnergy(dragStart_->x(), dragView_);
        const double minimum = std::min(.001, (drag.initial.high - drag.initial.low) / 2);
        drag.current = drag.initial;
        if (drag.edge <= 0)
            drag.current.low = drag.edge < 0 ? std::min(drag.initial.low + dx, drag.initial.high - minimum)
                                             : drag.initial.low + dx;
        if (drag.edge >= 0)
            drag.current.high = drag.edge > 0 ? std::max(drag.initial.high + dx, drag.initial.low + minimum)
                                              : drag.initial.high + dx;
        emit bandPreview(Band(drag.band), drag.current);
        return;
    }
    const auto box = plotRect(size());
    const double dx = screenEnergy(dragStart_->x(), dragView_) - screenEnergy(point.x(), dragView_);
    const double dy = delta.y() / box.height() * (dragView_.y.high - dragView_.y.low);
    const View moved{{dragView_.x.low + dx, dragView_.x.high + dx},
                     {dragView_.y.low + dy, dragView_.y.high + dy}};
    if (moved.x.valid() && moved.y.valid()) {
        setView(moved);
        emit viewChanged();
    }
    setCursor(Qt::ClosedHandCursor);
}

void RootCanvas::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton)
        return;
    if (!plotRect(size()).contains(event->position())) {
        emit seriesClicked({}, event->modifiers());
        return;
    }
    dragStart_ = event->position();
    moved_ = false;
    dragView_ = zoom_.value_or(home_);
    const int band = hitBand(*dragStart_);
    if (band >= 0) {
        emit seriesClicked({}, Qt::NoModifier);
        bands_[band]->setFocus(Qt::MouseFocusReason);
        const auto rect = bands_[band]->geometry();
        const int edge = dragStart_->x() - rect.left() <= 6 ? -1 : rect.right() - dragStart_->x() <= 6 ? 1 : 0;
        bandDrag_ = BandDrag{band, group_.plot.invertX ? -edge : edge, bandRange(band), bandRange(band)};
    }
}

void RootCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton)
        return;
    if (bandDrag_) {
        const auto drag = *bandDrag_;
        bandDrag_.reset();
        if (moved_)
            emit bandCommitted(Band(drag.band), drag.current);
    } else if (dragStart_ && !moved_) {
        emit seriesClicked(hitSeries(event->position()), event->modifiers());
    }
    dragStart_.reset();
    unsetCursor();
}

void RootCanvas::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton)
        return;
    const int band = hitBand(event->position());
    bandDrag_.reset();
    dragStart_.reset();
    if (band >= 0) {
        emit bandEditRequested(Band(band), event->globalPosition().toPoint());
    } else if (plotRect(size()).contains(event->position())) {
        emit resetRequested();
    }
}

void RootCanvas::wheelEvent(QWheelEvent *event) {
    if (!plotRect(size()).contains(event->position()) || !event->angleDelta().y())
        return;
    const auto center = toData(event->position());
    const double factor = std::pow(.85, event->angleDelta().y() / 120.);
    const auto view = zoom_.value_or(home_);
    const auto around = [factor](Range range, double point) {
        return Range{point + (range.low - point) * factor, point + (range.high - point) * factor};
    };
    const View next{around(view.x, center.x()), around(view.y, center.y())};
    if (next.x.valid() && next.y.valid()) {
        setView(next);
        emit viewChanged();
    }
    event->accept();
}

void RootCanvas::leaveEvent(QEvent *) {
    emit cursorMoved({});
}

void RootCanvas::resizeEvent(QResizeEvent *) {
    positionBands();
}

bool RootCanvas::eventFilter(QObject *watched, QEvent *event) {
    for (int i = 0; i < 3; ++i) {
        if (bands_[i] != watched)
            continue;
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
            update();
        if (event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
                emit bandStepped(Band(i), (key->key() == Qt::Key_Up ? 1 : -1) *
                    (key->modifiers().testFlag(Qt::ShiftModifier) ? 2. : .2));
                return true;
            }
            if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
                emit bandEditRequested(Band(i), mapToGlobal(bands_[i]->geometry().center()));
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}
} // namespace compare
