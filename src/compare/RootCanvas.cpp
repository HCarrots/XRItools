#include "RootCanvas.h"
#include "RootStyle.h"
#include "PlotStyle.h"
#include "SpectrumSmoothing.h"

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
QString referenceLabel(const EnergyGroup &group) {
    if (!group.comparison.reference.isEmpty())
        for (const auto &series : group.series)
            if (series.id == group.comparison.reference)
                return series.displayName;
    return {};
}

namespace {
constexpr double nan = std::numeric_limits<double>::quiet_NaN();

QString areaUnit(const Normalization &settings) {
    if (settings.mode != NormalizationMode::Area)
        return {};
    return settings.percent ? QStringLiteral(" %/eV") : QStringLiteral(" eV⁻¹");
}

bool sameUnits(const Normalization &a, const Normalization &b) {
    if (a.mode == NormalizationMode::Area || b.mode == NormalizationMode::Area)
        return a.mode == b.mode && a.percent == b.percent;
    return (a.mode == NormalizationMode::None) == (b.mode == NormalizationMode::None);
}

QString axisLabel(const EnergyGroup &group, const QVector<PreparedSeries> &curves, bool display) {
    const auto text = [display](const char *source, const char *figure) {
        return display ? QCoreApplication::translate("CompareCanvas", source) : QString::fromUtf8(figure);
    };
    if (group.comparison.mode == ComparisonMode::Ratio)
        return text(QT_TRANSLATE_NOOP("CompareCanvas", "强度比"), "Intensity ratio");
    const auto unit = [&text, &group](const Normalization &settings) {
        if (group.comparison.mode == ComparisonMode::Difference) {
            const auto label = text(QT_TRANSLATE_NOOP("CompareCanvas", "强度差"), "Intensity difference");
            const auto suffix = areaUnit(settings);
            return suffix.isEmpty() ? label : label + QStringLiteral(" (%1)").arg(suffix.trimmed());
        }
        switch (settings.mode) {
        case NormalizationMode::None:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "强度"), "Intensity");
        case NormalizationMode::Area:
            return settings.percent ? text(QT_TRANSLATE_NOOP("CompareCanvas", "强度 (%/eV)"), "Intensity (%/eV)")
                : text(QT_TRANSLATE_NOOP("CompareCanvas", "强度 (eV⁻¹)"), u8"Intensity (eV⁻¹)");
        case NormalizationMode::Peak:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "相对强度"), "Relative intensity");
        case NormalizationMode::EdgeJump:
            return text(QT_TRANSLATE_NOOP("CompareCanvas", "跳高归一化强度"), "Edge-normalised intensity");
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
    case NormalizationMode::EdgeJump: {
        const auto pre = group.normalization.preRange(group.window);
        const auto post = group.normalization.postRange(group.window);
        const auto label = display ? QCoreApplication::translate("CompareCanvas", "跳高归一化") : QStringLiteral("Edge jump");
        return QStringLiteral("%1, %2–%3 / %4–%5 eV").arg(label).arg(pre.low).arg(pre.high).arg(post.low).arg(post.high);
    }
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
            if (series.source) {
                const auto warning = sourceWarning(*series.source);
                if (!warning.isEmpty())
                    curve.warnings.append(warning);
            }
            const auto channel = found->channels.indexOf(series.channel);
            if (channel < 0) {
                curve.error = QCoreApplication::translate("CompareCanvas", "找不到通道 %1。").arg(series.channel);
            } else {
                curve.energy = found->energy;
                curve.raw = found->values[channel];
                if (series.energyShiftEv != 0.) {
                    curve.originalEnergy = curve.energy;
                    for (double &e : curve.energy)
                        e += series.energyShiftEv;
                }
                if (series.smoothingWindow > curve.raw.size()) {
                    curve.error = QCoreApplication::translate("CompareCanvas", "平滑窗口超过谱线点数，请减小窗口或关闭平滑。");
                } else {
                    if (series.smoothingWindow) {
                        curve.smoothed = SpectrumProcessing::savitzkyGolay(
                            found->energy, curve.raw, series.smoothingWindow, series.smoothingOrder);
                    }
                    curve.normalized = normalize(curve.energy, series.smoothingWindow ? curve.smoothed : curve.raw,
                                                 curve.effective.window, curve.effective.settings);
                    curve.error = curve.normalized.error;
                }
                if (curve.normalized.coverage > 0 && curve.normalized.coverage < .9)
                    curve.warnings.append(QCoreApplication::translate("CompareCanvas", "能区覆盖率 %1%").arg(curve.normalized.coverage * 100, 0, 'f', 1));
            }
        }
        curves.append(std::move(curve));
    }
    const auto mode = group.comparison.mode;
    if (usesReference(mode) && !group.comparison.reference.isEmpty()) {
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
        if (!curve.error.isEmpty())
            continue;
        if (usesReference(mode) && !reference) {
            curve.warnings.append(QCoreApplication::translate("CompareCanvas", "请选择有效的参考系列。"));
            continue;
        }
        if (reference) {
            if (mode == ComparisonMode::Difference &&
                !sameUnits(curve.effective.settings, reference->effective.settings)) {
                curve.warnings.append(QCoreApplication::translate("CompareCanvas", "归一化单位与参考谱不同，无法计算差谱。"));
                continue;
            }
            curve.compared.reserve(curve.energy.size());
            for (qsizetype i = 0; i < curve.energy.size(); ++i) {
                const double value = curve.normalized.values.at(i);
                const double other = interpolate(reference->energy, reference->normalized.values, curve.energy.at(i));
                const double result = mode == ComparisonMode::Difference ? value - other
                                                                         : (other == 0 ? nan : value / other);
                curve.compared.append(std::isfinite(result) ? result : nan);
            }
            if (std::none_of(curve.compared.cbegin(), curve.compared.cend(),
                             [](double value) { return std::isfinite(value); }))
                curve.warnings.append(mode == ComparisonMode::Difference
                    ? QCoreApplication::translate("CompareCanvas", "与参考谱没有可计算差值的共同能量点。")
                    : QCoreApplication::translate("CompareCanvas", "参考谱在共同区间没有可用除数。"));
        }
        if (!curve.style.visible)
            continue;
        const double shift = mode == ComparisonMode::Waterfall
            ? group.comparison.offset * double(group.comparison.reverse ? count - 1 - order : order) : 0;
        ++order;
        const auto &values = reference ? curve.compared : curve.normalized.values;
        curve.plotted.reserve(values.size());
        for (double value : values) {
            value = value * curve.style.scale + curve.style.offset + shift;
            curve.plotted.append(std::isfinite(value) ? value : nan);
        }
        if (!usesReference(mode) && curve.style.showOriginalPoints && !curve.smoothed.isEmpty()) {
            // Use exactly the same fitted baseline, offset and divisor. Fitting
            // the original points again would hide the effect of smoothing.
            const auto &norm = curve.effective.settings;
            const double multiplier = norm.mode == NormalizationMode::Area && norm.percent ? 100. : 1.;
            const double factor = multiplier * curve.style.scale / curve.normalized.divisor;
            curve.originalPoints.reserve(curve.plotted.size());
            for (qsizetype i = 0; i < curve.plotted.size(); ++i)
                curve.originalPoints.append(curve.plotted[i] + (curve.raw[i] - curve.smoothed[i]) * factor);
        }
    }
    return curves;
}

RootCanvas::RootCanvas(QWidget *parent) : QWidget(parent) {
    setMinimumSize(370, 240);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setObjectName("PlotCanvas");
    const QStringList names{"NormalizationBand", "PreEdgeBand", "PostEdgeBand", "BaselineBand"};
    const QStringList descriptions{tr("归一化窗口"), tr("边前区窗口"), tr("边后区窗口"), tr("基线窗口")};
    for (int i = 0; i < BandCount; ++i) {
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
    legendHits_.clear();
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
            if (!curve.originalPoints.isEmpty()) {
                const double original = axisValue(curve.originalPoints[i], group_.plot.logY);
                if (std::isfinite(original)) {
                    yMin = std::min(yMin, original);
                    yMax = std::max(yMax, original);
                }
            }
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
    auto x = std::isfinite(xMin) ? extent(xMin, xMax, false) : group_.window;
    // Keep the first and last measured samples clear of the vertical frame.
    if (xMax > xMin) {
        const double margin = (xMax - xMin) * .01;
        x.low -= margin;
        x.high += margin;
    }
    return {group_.plot.xRange.value_or(x), y};
}

QRectF RootCanvas::plotRect(QSizeF size) const {
    return QRectF(88, 30, std::max(1., size.width() - 110), std::max(1., size.height() - 92));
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

    QVector<const PreparedSeries *> regular, highlighted;
    for (const auto &curve : curves_) {
        if (std::none_of(curve.plotted.cbegin(), curve.plotted.cend(), [this](double y) {
                return std::isfinite(y) && (!group_.plot.logY || y > 0);
            }))
            continue;
        if (interactive && selected_.contains(curve.style.id))
            highlighted.append(&curve);
        else
            regular.append(&curve);
    }
    p.save();
    p.setClipRect(box);
    for (const auto &curve : curves_) {
        if (curve.originalPoints.isEmpty())
            continue;
        QColor ink(curve.style.colorKey);
        ink.setAlphaF(.45f);
        p.setPen(QPen(ink, 3.5, Qt::SolidLine, Qt::RoundCap));
        QVector<QPointF> points;
        points.reserve(curve.originalPoints.size());
        for (qsizetype i = 0; i < curve.originalPoints.size(); ++i) {
            const QPointF pt(atX(curve.energy[i]), atY(axisValue(curve.originalPoints[i], group_.plot.logY)));
            if (box.contains(pt))
                points.append(pt);
        }
        p.drawPoints(points.constData(), int(points.size()));
    }
    const auto drawCurve = [&](const PreparedSeries &curve, bool selected) {
        QColor color(curve.style.colorKey);
        if (!color.isValid())
            color = Qt::black;
        if (!selected && !highlighted.isEmpty())
            color.setAlphaF(.75f);
        p.setPen(QPen(color, curve.style.lineWidth + (selected ? .75 : 0)));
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
    };
    for (const auto *curve : std::as_const(regular))
        drawCurve(*curve, false);
    for (const auto *curve : std::as_const(highlighted))
        drawCurve(*curve, true);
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
    const bool external = std::any_of(group_.series.cbegin(), group_.series.cend(), [](const SpectrumSeries &series) {
        return series.source && series.source->external;
    });
    const auto xLabel = external ? (interactive ? tr("能量 (eV)") : QStringLiteral("Energy (eV)"))
                                 : (interactive ? tr("能量损失 (eV)") : QStringLiteral("Energy transfer (eV)"));
    p.drawText(QRectF(box.left(), box.bottom() + 29, box.width(), 24), Qt::AlignCenter, xLabel);
    p.save();
    p.translate(13, box.center().y());
    p.rotate(-90);
    const auto yLabel = axisLabel(group_, curves_, interactive);
    const auto labelWidth = QFontMetricsF(p.font()).horizontalAdvance(yLabel);
    if (labelWidth > box.height())
        p.setFont(RootStyle::font(std::max(10, int(16 * box.height() / labelWidth))));
    p.drawText(QRectF(-box.height() / 2, -12, box.height(), 24), Qt::AlignCenter, yLabel);
    p.restore();

    p.setFont(RootStyle::font(14));
    const QFontMetricsF metrics(p.font());
    const double lineHeight = metrics.height() + 2;
    auto heading = annotation(group_, interactive);
    if (usesReference(group_.comparison.mode)) {
        const auto label = referenceLabel(group_);
        const auto caption = (interactive ? tr("参考谱 %1") : QStringLiteral("Ref. %1"))
            .arg(label.isEmpty() ? QStringLiteral("—") : label);
        heading = metrics.elidedText(caption, Qt::ElideMiddle, box.width() * .55) + QStringLiteral("  ·  ") + heading;
    }
    p.drawText(QRectF(box.left(), 0, box.width(), box.top()), Qt::AlignVCenter,
               metrics.elidedText(heading, Qt::ElideRight, box.width()));

    // Bound the legend by both plot dimensions, keeping the selected traces first.
    const auto entries = highlighted + regular;
    const qsizetype rows = std::clamp(int((box.height() * .32 - 8) / lineHeight), 3, 6);
    const auto shown = entries.size() > rows ? rows - 1 : entries.size();
    const auto omitted = entries.size() - shown;
    const auto suffix = omitted ? (interactive ? tr("另有 %1 条谱") : QStringLiteral("+%1 more")).arg(omitted)
                                : QString{};
    QStringList names;
    double legendWidth = std::max(0., metrics.horizontalAdvance(suffix) - 28);
    const double nameSpace = std::max(10., box.width() * (omitted ? .42 : .55) - 40);
    for (qsizetype i = 0; i < shown; ++i) {
        const auto name = metrics.elidedText(entries[i]->style.plotLabel(), Qt::ElideMiddle, nameSpace);
        legendWidth = std::max(legendWidth, metrics.horizontalAdvance(name));
        names.append(name);
    }
    if (!names.isEmpty()) {
        const auto legend = QRectF(box.right() - legendWidth - 50, box.top() + 10, legendWidth + 40,
                                   (shown + (omitted ? 1 : 0)) * lineHeight + 8);
        p.save();
        p.setClipRect(box.adjusted(1, 1, -1, -1));
        p.fillRect(legend, QColor(255, 255, 255, 224));
        p.setPen(QPen(QColor("#b9bfc6"), .8));
        p.drawRect(legend);
        for (qsizetype i = 0; i < shown; ++i) {
            const auto &curve = *entries[i];
            const double y = legend.top() + 4 + (i + .5) * lineHeight;
            if (interactive)
                legendHits_.append({QRectF(legend.left(), y - lineHeight / 2, legend.width(), lineHeight)
                    .intersected(box), curve.style.id});
            const QColor color(curve.style.colorKey);
            p.setPen(QPen(color, curve.style.lineWidth + (i < highlighted.size() ? 1.5 : 0)));
            p.drawLine(QPointF(legend.left() + 6, y), QPointF(legend.left() + 28, y));
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            RootStyle::drawMarker(p, QPointF(legend.left() + 17, y), curve.style.marker);
            p.setBrush(Qt::NoBrush);
            p.setPen(Qt::black);
            p.drawText(QRectF(legend.left() + 34, y - lineHeight / 2, legendWidth, lineHeight),
                       Qt::AlignVCenter, names[i]);
        }
        if (omitted) {
            p.setPen(QColor("#475569"));
            p.drawText(QRectF(legend.left() + 6, legend.top() + 4 + shown * lineHeight, legend.width() - 12, lineHeight),
                       Qt::AlignVCenter, suffix);
        }
        p.restore();
    }
    p.restore();
}

QColor RootCanvas::bandColor(Band band) {
    static const QColor colors[] = {QColor("#164d90"), QColor("#16704a"), QColor("#8549a6"), QColor("#674800")};
    return colors[band];
}

namespace {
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
    for (int i = 0; i < BandCount; ++i) {
        auto *band = bands_[i];
        if (band->isHidden())
            continue;
        const auto rect = band->geometry().adjusted(0, 0, -1, -1);
        auto color = bandColor(Band(i));
        painter.setPen(QPen(color, band->hasFocus() ? 2 : 1));
        color.setAlpha(65);
        painter.fillRect(rect, color);
        painter.drawRect(rect);
        painter.drawLine(rect.left() + 3, rect.top() + 2, rect.left() + 3, rect.bottom() - 2);
        painter.drawLine(rect.right() - 3, rect.top() + 2, rect.right() - 3, rect.bottom() - 2);
    }
}

Range RootCanvas::bandRange(const EnergyGroup &group, Band band) {
    if (band == PreEdge)
        return group.normalization.preRange(group.window);
    if (band == PostEdge)
        return group.normalization.postRange(group.window);
    return band == Baseline ? group.normalization.baseline : group.window;
}

void RootCanvas::positionBands() {
    const auto box = plotRect(size());
    const auto mode = group_.normalization.mode;
    int row = 0;
    for (int i = 0; i < BandCount; ++i) {
        auto *band = bands_[i];
        const bool active = i == Window || (i == Baseline && group_.normalization.baselineEnabled)
            || (i == PreEdge && mode == NormalizationMode::EdgeStep)
            || ((i == PreEdge || i == PostEdge) && mode == NormalizationMode::EdgeJump);
        band->setVisible(editing_ && active);
        if (!editing_ || !active)
            continue;
        const auto range = bandRange(group_, Band(i));
        const double a = toScreen(range.low, 0).x();
        const double b = toScreen(range.high, 0).x();
        const int left = qRound(std::clamp(std::min(a, b), box.left(), box.right() - 12));
        const int right = qRound(std::clamp(std::max(a, b), double(left + 12), box.right()));
        band->setGeometry(left, qRound(box.bottom()) - 14 * ++row, right - left, 12);
        band->setAccessibleDescription(tr("%1 – %2 eV").arg(range.low).arg(range.high));
        band->setToolTip(tr("%1：%2").arg(band->accessibleName(), band->accessibleDescription()));
    }
}

int RootCanvas::hitBand(QPointF point) const {
    if (editing_)
        for (int i = 0; i < BandCount; ++i)
            if (!bands_[i]->isHidden() && bands_[i]->geometry().contains(point.toPoint()))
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

const PreparedSeries *RootCanvas::hitSeries(QPointF point) const {
    for (const auto &[rect, id] : legendHits_) {
        if (!rect.contains(point))
            continue;
        for (const auto &curve : curves_)
            if (curve.style.id == id)
                return &curve;
    }
    if (!plotRect(size()).contains(point))
        return nullptr;
    constexpr double radius = 6;
    const auto view = zoom_.value_or(home_);
    const auto [low, high] = std::minmax({screenEnergy(point.x() - radius, view),
                                          screenEnergy(point.x() + radius, view)});
    double best = radius * radius;
    const PreparedSeries *hit = nullptr;
    for (auto curve = curves_.crbegin(); curve != curves_.crend(); ++curve) {
        if (curve->plotted.isEmpty())
            continue;
        // Only segments intersecting the cursor's horizontal tolerance can be hit.
        const auto &energy = curve->energy;
        auto start = std::lower_bound(energy.cbegin(), energy.cend(), low);
        if (start != energy.cbegin())
            --start;
        QPointF last(nan, nan);
        for (auto it = start; it != energy.cend(); ++it) {
            const auto next = toScreen(*it, curve->plotted[it - energy.cbegin()]);
            if (std::isfinite(next.y())) {
                const auto distance = segmentDistance(point, std::isfinite(last.y()) ? last : next, next);
                if (distance < best || (hit && distance == best && selected_.contains(curve->style.id) &&
                                         !selected_.contains(hit->style.id))) {
                    best = distance;
                    hit = &*curve;
                }
            }
            if (*it > high)
                break;
            last = next;
        }
    }
    return hit;
}

void RootCanvas::mouseMoveEvent(QMouseEvent *event) {
    const auto point = event->position();
    if (plotRect(size()).contains(point)) {
        const auto position = toData(point);
        double value = group_.plot.logY ? std::pow(10., position.y()) : position.y();
        const auto *hit = !dragStart_ && hitBand(point) < 0 ? hitSeries(point) : nullptr;
        QString prefix;
        if (hit) {
            value = interpolate(hit->energy, hit->plotted, position.x());
            prefix = fontMetrics().elidedText(hit->style.displayName, Qt::ElideMiddle, 170) + QStringLiteral("  ·  ");
        }
        QString unit;
        if (group_.comparison.mode != ComparisonMode::Ratio)
            unit = areaUnit(hit ? hit->effective.settings : group_.normalization);
        const auto y = std::isfinite(value) && (!group_.plot.logY || value > 0)
            ? QString::number(value, 'g', 5) : QStringLiteral("—");
        emit cursorMoved(prefix + tr("x = %1 eV, y = %2%3").arg(position.x(), 0, 'f', 2).arg(y, unit));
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
        const auto range = bandRange(group_, Band(band));
        bandDrag_ = BandDrag{band, group_.plot.invertX ? -edge : edge, range, range};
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
        const auto *hit = hitSeries(event->position());
        emit seriesClicked(hit ? hit->style.id : QString{}, event->modifiers());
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
    for (int i = 0; i < BandCount; ++i) {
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
