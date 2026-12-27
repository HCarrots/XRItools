#include "PlotStyle.h"
#include "SpectrumPlot.h"
#include "SpectrumStyle.h"
#include "WorkflowUi.h"
#include <QLabel>
#include <QPainterPath>
#include <QResizeEvent>
#include <QToolButton>
#include <algorithm>
#include <cmath>

namespace {
using Draw = SpectrumCurve::Draw;
using Role = SpectrumCurve::Role;
using SpectrumStyle::Symbol;
using SpectrumStyle::Trace;

const QColor ink("#213750"), tickInk("#40556e"), axisInk("#697f97");

void mark(QPainterPath &path, const QPointF &c, Symbol type, qreal radius) {
    const double x = c.x(), y = c.y(), r = radius;
    switch (type) {
    case Symbol::Circle:
        path.addEllipse(c, r, r);
        break;
    case Symbol::Square:
        path.addRect(QRectF(x - .85 * r, y - .85 * r, 1.7 * r, 1.7 * r));
        break;
    case Symbol::Diamond:
        path.moveTo(x, y - 1.2 * r);
        path.lineTo(x + 1.2 * r, y);
        path.lineTo(x, y + 1.2 * r);
        path.lineTo(x - 1.2 * r, y);
        path.closeSubpath();
        break;
    case Symbol::Triangle:
        path.moveTo(x, y - 1.1 * r);
        path.lineTo(x + r, y + .8 * r);
        path.lineTo(x - r, y + .8 * r);
        path.closeSubpath();
        break;
    case Symbol::Cross:
        path.moveTo(x - .75 * r, y - .75 * r);
        path.lineTo(x + .75 * r, y + .75 * r);
        path.moveTo(x - .75 * r, y + .75 * r);
        path.lineTo(x + .75 * r, y - .75 * r);
        break;
    }
}

QPen stroke(const Trace &trace, bool highlight = false) {
    QPen pen(trace.color, trace.width + (highlight ? .75 : 0), trace.line, Qt::RoundCap, Qt::RoundJoin);
    if (trace.line == Qt::DashLine)
        pen.setDashPattern({4.2, 2.8});
    return pen;
}

} // namespace

void SpectrumPlot::drawKey(QPainter &p, const SpectrumCurve &curve, int index) const {
    const auto trace = SpectrumStyle::trace(curve, index);
    if (curve.draw != Draw::Circles) {
        p.setPen(stroke(trace));
        p.drawLine(QPointF(1.5, 8), QPointF(25.5, 8));
    }
    if (curve.draw == Draw::Circles || (curve.draw == Draw::Samples && m_markers != Markers::None)) {
        p.setPen(QPen(trace.color, 1.5));
        p.setBrush(Qt::white);
        QPainterPath shape;
        mark(shape, {13.5, 8}, trace.symbol, curve.draw == Draw::Circles ? 3.5 : 2.55);
        p.drawPath(shape);
    }
}

QIcon SpectrumPlot::keyIcon(int index) const {
    QPixmap icon(QSize(27, 16) * devicePixelRatioF());
    icon.setDevicePixelRatio(devicePixelRatioF());
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.setRenderHint(QPainter::Antialiasing);
    drawKey(p, m_curves[index], index);
    return QIcon(icon);
}

namespace {
struct YRange {
    double lo = INFINITY, hi = -INFINITY;
    void include(double y) {
        lo = std::min(lo, y);
        hi = std::max(hi, y);
    }
    void apply(QRectF &range, bool keepEmpty, double fraction) {
        if (!std::isfinite(lo)) {
            if (keepEmpty)
                return;
            lo = 0;
            hi = 1;
        }
        if (hi <= lo) {
            lo -= .5;
            hi += .5;
        }
        const double margin = (hi - lo) * fraction;
        range.setRect(range.x(), lo - margin, range.width(), hi - lo + 2 * margin);
    }
};
} // namespace

void SpectrumPlot::invalidateLayer() {
    m_layer = {};
    update();
}

bool SpectrumPlot::canSplit() const {
    return m_detailAvailable && height() >= 320;
}
bool SpectrumPlot::inDetail(int index) const {
    const auto role = m_curves[index].role;
    return m_split && (role == Role::Corrected || role == Role::Smoothed);
}
bool SpectrumPlot::curveVisible(int index) const {
    return m_solo < 0 || m_solo == index || inDetail(m_solo) != inDetail(index);
}

void SpectrumPlot::fitVerticalRanges(bool visibleEnergy) {
    YRange main, detail;
    for (int k = 0; k < m_curves.size(); ++k) {
        if (!curveVisible(k))
            continue;
        const auto &curve = m_curves[k];
        auto &range = inDetail(k) ? detail : main;
        for (qsizetype i = 0; i < std::min(curve.x.size(), curve.y.size()); ++i) {
            if (std::isfinite(curve.x[i]) && std::isfinite(curve.y[i]) &&
                (!visibleEnergy || (curve.x[i] >= m_view.left() && curve.x[i] <= m_view.right())))
                range.include(curve.y[i]);
        }
    }
    if (!visibleEnergy) {
        main.apply(m_extent, false, m_style == Style::Spectroscopy ? .085 : .06);
        m_detailExtent = m_extent;
        detail.apply(m_detailExtent, false, .12);
        m_view.setRect(m_view.x(), m_extent.y(), m_view.width(), m_extent.height());
        m_detailView = m_detailExtent;
    } else {
        main.apply(m_view, true, .085);
        detail.apply(m_detailView, true, .12);
    }
    m_snapCurve = -1;
    invalidateLayer();
}

void SpectrumPlot::updatePanels() {
    const bool split = canSplit() && m_preferSplit;
    if (m_split != split) {
        cancelInteraction();
        m_split = split;
        m_solo = m_highlight = -1;
        m_page = 0;
        fitVerticalRanges(false);
    }
    layoutPlotControls();
    invalidateLayer();
}

void SpectrumPlot::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    if (m_style == Style::Spectroscopy) {
        m_snapCurve = -1;
        updatePanels();
    }
}

void SpectrumPlot::createPlotControls() {
    const auto control = [this](const QString &id, const QString &text) {
        auto *button = new QToolButton(this);
        button->setObjectName(id);
        button->setText(text);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::StrongFocus);
        button->hide();
        return button;
    };
    m_toggleSplit = control("SpectrumSplit", {});
    m_toggleSplit->setAutoRaise(false);
    m_toggleSplit->setIcon(WorkflowUi::icon("layers"));
    m_toggleSplit->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_toggleSplit->setIconSize({14, 14});
    m_toggleSplit->setToolTip(tr("上下两图共用横轴，各自适配纵轴。也可切换到同一坐标系叠加。"));
    connect(m_toggleSplit, &QToolButton::clicked, this, [this] {
        m_preferSplit = !m_preferSplit;
        updatePanels();
    });
    m_all = control("SpectrumShowAll", tr("显示全部"));
    m_all->setAutoRaise(false);
    m_all->setToolTip(tr("恢复全部曲线 (Esc)"));
    connect(m_all, &QToolButton::clicked, this, [this] { selectCurve(-1); });
    m_prev = control("SpectrumLegendPrevious", tr("上一组图例"));
    m_next = control("SpectrumLegendNext", tr("下一组图例"));
    for (auto *button : {m_prev, m_next}) {
        button->setIcon(WorkflowUi::icon(button == m_prev ? "chevron-left" : "chevron-right"));
        button->setIconSize({14, 14});
        button->setToolTip(button->text());
        button->setAccessibleName(button->text());
        button->setAutoRepeat(true);
    }
    m_pages = new QLabel(this);
    m_pages->setObjectName("SpectrumLegendPages");
    m_pages->setAlignment(Qt::AlignCenter);
    m_pages->setProperty("muted", true);
    m_pages->hide();
    connect(m_prev, &QToolButton::clicked, this, [this] { changeLegendPage(-1); });
    connect(m_next, &QToolButton::clicked, this, [this] { changeLegendPage(1); });
}

void SpectrumPlot::changeLegendPage(int delta) {
    m_page += delta;
    m_highlight = -1;
    layoutPlotControls();
    invalidateLayer();
}

void SpectrumPlot::selectCurve(int index) {
    if (index >= 0 && !m_valid.value(index))
        return;
    const auto upper = m_view, lower = m_detailView;
    const auto previous = m_solo;
    m_solo = index == m_solo ? -1 : index;
    m_highlight = -1;
    fitVerticalRanges(false);
    if (m_view.width() < m_extent.width())
        fitVerticalRanges(true);
    // Isolating a trace in one panel must not disturb a zoom in the other.
    if (m_split) {
        if ((previous < 0 || inDetail(previous)) && (m_solo < 0 || inDetail(m_solo)))
            m_view = upper;
        if ((previous < 0 || !inDetail(previous)) && (m_solo < 0 || !inDetail(m_solo)))
            m_detailView = lower;
    }
    layoutPlotControls();
    setFocus(Qt::OtherFocusReason);
    emit isolatedCurveChanged(m_solo);
}

// Legend entries are native buttons, outside the axes, with a stable tab order.
// Only the legend is paged. Changing pages never filters the plotted curves.
void SpectrumPlot::layoutPlotControls() {
    if (m_style != Style::Spectroscopy)
        return;
    int right = width() - 8;
    const auto header = [&](QToolButton *button, bool show) {
        button->setVisible(show);
        if (!show)
            return;
        const auto w = button->sizeHint().width() + 4;
        button->setGeometry(right - w, 3, w, 25);
        right -= w + 4;
    };
    m_toggleSplit->setText(m_split ? tr("叠加显示") : tr("分开显示"));
    header(m_toggleSplit, canSplit());
    header(m_all, m_solo >= 0);

    for (auto *button : {m_prev, m_next})
        button->hide();
    m_pages->hide();
    for (auto *entry : m_entries)
        if (entry)
            entry->hide();
    m_legendBreak = 0;
    if (!m_showLegend || !m_hasData)
        return;

    QVector<int> main, detail;
    for (int k = 0; k < m_curves.size(); ++k)
        (inDetail(k) ? detail : main).append(k);
    const QFontMetrics fm(UiTheme::font(9));
    constexpr int keySpace = 49;
    // On a narrow canvas, the six total/module keys fit in two short rows.
    // For a long crystal list, keep a single row and reserve room for the data.
    if (!m_split && main.size() >= 3 && main.size() <= 8 && height() >= 285) {
        QVector<int> offsets{0};
        for (int k : main)
            offsets.append(offsets.last() + fm.horizontalAdvance(m_curves[k].name) + keySpace);
        const int total = offsets.last();
        if (total > width() - 18) {
            int best = width() - 78;
            for (int i = 1; i < main.size(); ++i) {
                const int longest = std::max(offsets[i], total - offsets[i]);
                if (longest <= best) {
                    m_legendBreak = i;
                    best = longest;
                }
            }
        }
    }
    const auto row = [&](const QVector<int> &indices, bool lower, int offset = 0) {
        if (indices.isEmpty())
            return;
        const auto a = panelArea(lower);
        const int y = qRound(a.top()) - 34 - offset;
        int x = 68;
        int end = width() - 10;
        const int hint = fm.horizontalAdvance(tr("独立纵轴")) + 18;
        if (lower && width() >= 480)
            end -= hint;
        const int maxKey = std::max(105, (end - x) / (indices.size() > 1 ? 2 : 1));
        QVector<int> widths;
        int total = 0;
        for (int k : indices) {
            const int w = std::min(maxKey, fm.horizontalAdvance(m_curves[k].name) + keySpace);
            widths.append(w);
            total += w;
        }
        const auto view = panelView(lower);
        if (total > end - x && !SpectrumStyle::Scale(view.top(), view.bottom(), 1).power)
            x = 8;
        // Prefer one compact line to paging if a modest amount of elision suffices.
        const bool paged = !lower && total > end - x && indices.size() > 1 &&
                           (indices.size() * 102 > end - x || total > (end - x) * 1.20);
        int first = 0, last = int(indices.size());
        if (paged) {
            const int pageWidth = fm.horizontalAdvance(QString::number(indices.size()) + "/" +
                                                       QString::number(indices.size())) +
                                  12;
            const int controls = 52 + pageWidth;
            const int space = std::max(1, end - x - controls);
            const int keyWidth = *std::max_element(widths.cbegin(), widths.cend());
            const int perPage = std::max(1, space / std::min(keyWidth, std::max(118, space / 2)));
            const int count = (int(indices.size()) + perPage - 1) / perPage;
            m_page = std::clamp(m_page, 0, count - 1);
            first = m_page * perPage;
            last = std::min(last, first + perPage);
            m_next->setGeometry(end - 26, y, 26, 25);
            m_pages->setGeometry(end - 26 - pageWidth, y, pageWidth, 25);
            m_prev->setGeometry(end - controls, y, 26, 25);
            m_pages->setText(QString::number(m_page + 1) + "/" + QString::number(count));
            m_prev->setEnabled(m_page > 0);
            m_next->setEnabled(m_page + 1 < count);
            m_prev->show();
            m_next->show();
            m_pages->show();
            end -= controls;
        }
        // Distribute any shortage among the longest keys first.
        int cap = end - x;
        for (int remaining = last - first; remaining > 0;) {
            const int share = cap / remaining;
            int used = 0, count = 0;
            for (int j = first; j < last; ++j) {
                if (widths[j] <= share)
                    used += widths[j];
                else
                    ++count;
            }
            if (!count || count == remaining) {
                if (count)
                    for (int j = first; j < last; ++j)
                        widths[j] = std::min(widths[j], share);
                break;
            }
            cap = end - x - used;
            remaining = count;
        }
        for (int i = first; i < last; ++i) {
            const int k = indices[i];
            if (k >= m_entries.size())
                m_entries.resize(k + 1);
            if (!m_entries[k]) {
                auto *entry = new QToolButton(this);
                entry->setObjectName("SpectrumLegend_" + QString::number(k));
                entry->setAutoRaise(true);
                entry->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
                entry->setIconSize({27, 16});
                entry->setFont(UiTheme::font(9));
                entry->setFocusPolicy(Qt::StrongFocus);
                entry->installEventFilter(this);
                connect(entry, &QToolButton::clicked, this, [this, entry, k] {
                    if (entry->isCheckable())
                        selectCurve(k);
                });
                m_entries[k] = entry;
            }
            auto *entry = m_entries[k];
            const auto &c = m_curves[k];
            const bool interactive = (lower ? detail : main).size() > 1 && m_valid[k];
            const int w = widths[i];
            entry->setEnabled(m_valid[k]);
            entry->setFocusPolicy(interactive ? Qt::StrongFocus : Qt::NoFocus);
            entry->setCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor);
            entry->setCheckable(interactive);
            entry->setChecked(k == m_solo);
            entry->setAccessibleName(c.name);
            entry->setToolTip(!m_valid[k]   ? tr("%1 · 没有有效数据").arg(c.name)
                              : interactive ? tr("%1\n悬停高亮，单击单独查看，再次单击恢复。").arg(c.name)
                                            : c.name);
            entry->setIcon(keyIcon(k));
            entry->setText(
                fm.elidedText(c.name, Qt::ElideMiddle, std::max(1, w - keySpace + 2)).replace("&", "&&"));
            entry->setGeometry(x, y, w, 25);
            entry->show();
            x += w;
        }
    };
    if (m_legendBreak) {
        row(main.mid(0, m_legendBreak), false, 25);
        row(main.mid(m_legendBreak), false);
    } else {
        row(main, false);
    }
    row(detail, true);
}

namespace {
// Tick text is sized from the actual glyphs, including signs and decimal
// places. Labels stay inside the widget even when a tick is on the boundary.
void axes(QPainter &p, const QRectF &a, const QRectF &view, bool bottom, bool grid, bool fine, bool minor,
          const QString &xTitle, int width) {
    p.save();
    const auto tickFont = UiTheme::font(width < 400 ? 8 : 9);
    p.setFont(tickFont);
    const QFontMetricsF fm(tickFont);
    const auto xt = PlotStyle::ticks(view.left(), view.right(), int(a.width() / (fine ? 56 : 78)));
    const auto yt = PlotStyle::ticks(view.top(), view.bottom(),
                                     qRound(a.height() / (fine               ? 34
                                                          : a.height() < 200 ? 39
                                                                             : 50)));
    const SpectrumStyle::Scale xs(view.left(), view.right(), xt.step);
    const SpectrumStyle::Scale ys(view.top(), view.bottom(), yt.step);
    const auto atX = [&](double value) { return a.left() + (value - view.x()) / view.width() * a.width(); };
    const auto atY = [&](double value) {
        return a.bottom() - (value - view.y()) / view.height() * a.height();
    };
    p.setRenderHint(QPainter::Antialiasing, false);
    if (grid) {
        const auto lines = [&](const QVector<double> &x, const QVector<double> &y, QColor color) {
            p.setPen(QPen(color, 1));
            for (double value : x)
                p.drawLine(QPointF(atX(value), a.top()), QPointF(atX(value), a.bottom()));
            for (double value : y)
                p.drawLine(QPointF(a.left(), atY(value)), QPointF(a.right(), atY(value)));
        };
        if (fine)
            lines(xt.minor, yt.minor, QColor("#f2f5f8"));
        lines(xt.major, yt.major, QColor("#e2e9f0"));
    }
    if (view.top() < 0 && view.bottom() > 0) {
        p.setPen(QPen(QColor("#97acbc"), 1, Qt::DashLine));
        p.drawLine(QPointF(a.left(), atY(0)), QPointF(a.right(), atY(0)));
    }
    p.setPen(QPen(QColor("#c9d6e2"), 1));
    p.drawLine(a.topLeft(), a.topRight());
    p.drawLine(a.topRight(), a.bottomRight());
    p.setPen(QPen(axisInk, 1));
    p.drawLine(a.topLeft(), a.bottomLeft());
    p.drawLine(a.bottomLeft(), a.bottomRight());
    const auto ticks = [&](const QVector<double> &x, const QVector<double> &y, int length) {
        for (double v : x)
            p.drawLine(QPointF(atX(v), a.bottom()), QPointF(atX(v), a.bottom() + length));
        for (double v : y)
            p.drawLine(QPointF(a.left() - length, atY(v)), QPointF(a.left(), atY(v)));
    };
    if (minor)
        ticks(xt.minor, yt.minor, 2);
    ticks(xt.major, yt.major, 4);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(tickInk);
    if (ys.power)
        p.drawText(QRectF(1, a.top() - 32, a.left() - 12, 20), Qt::AlignRight | Qt::AlignVCenter,
                   ys.multiplier());
    double lastY = INFINITY;
    for (double value : yt.major) {
        const auto pos = atY(value);
        if (lastY - pos < fm.height() + 3)
            continue;
        const auto text = ys.label(value);
        const double labelWidth = fm.horizontalAdvance(text) + 1;
        p.save();
        p.translate(a.left() - 9, pos);
        p.scale(std::min(1., (a.left() - 31) / labelWidth), 1.);
        p.drawText(QRectF(-labelWidth - 1, -12, labelWidth + 1, 24), Qt::AlignVCenter | Qt::AlignRight, text);
        p.restore();
        lastY = pos;
    }
    if (bottom) {
        double lastX = -INFINITY;
        for (double value : xt.major) {
            const auto text = xs.label(value);
            const double size = fm.horizontalAdvance(text) + 4;
            const double left = std::clamp(atX(value) - size * .5, 2., std::max(2., width - size - 2));
            if (left < lastX + 8)
                continue;
            p.drawText(QRectF(left, a.bottom() + 6, size, 20), Qt::AlignCenter, text);
            lastX = left + size;
        }
        const auto title = xs.power ? xTitle + "   " + xs.multiplier() : xTitle;
        p.setFont(UiTheme::font(width < 400 ? 9 : 10));
        p.setPen(ink);
        p.drawText(QRectF(a.left() - 14, a.bottom() + 27, a.width() + 28, 22), Qt::AlignCenter,
                   p.fontMetrics().elidedText(title, Qt::ElideMiddle, int(a.width() + 26)));
    }
    p.restore();
}

QPointF mapPoint(const QRectF &area, const QRectF &view, double x, double y) {
    return {area.left() + (x - view.left()) * area.width() / view.width(),
            area.bottom() - (y - view.top()) * area.height() / view.height()};
}
} // namespace

void SpectrumPlot::drawSpectrumPanel(QPainter &p, bool detail, const QRectF &a, int canvasWidth,
                                     bool interactive) const {
    const auto view = panelView(detail);
    axes(p, a, view, !m_split || detail, m_grid, m_fineGrid, m_minorTicks, m_xLabel, canvasWidth);
    QVector<int> order;
    for (int k = 0; k < m_curves.size(); ++k)
        if (inDetail(k) == detail && m_valid[k] && curveVisible(k))
            order.append(k);
    const bool highlight = interactive && order.size() > 1 && order.contains(m_highlight);
    if (highlight)
        order.move(order.indexOf(m_highlight), order.size() - 1);

    p.save();
    p.setClipRect(a.adjusted(-1, -1, 1, 1));
    for (int k : order) {
        const auto &curve = m_curves[k];
        auto trace = SpectrumStyle::trace(curve, k);
        const bool active = highlight && k == m_highlight;
        if (highlight && !active)
            trace.color.setAlpha(52);
        else if (order.size() > 10 && !active) {
            trace.width = 1.2;
            trace.color.setAlpha(185);
        }
        const bool points = curve.draw == Draw::Circles;
        QPainterPath path, symbols;
        symbols.setFillRule(Qt::WindingFill);
        const qsizetype n = std::min(curve.x.size(), curve.y.size());
        const auto finite = [&](qsizetype i) {
            return i >= 0 && i < n && std::isfinite(curve.x[i]) && std::isfinite(curve.y[i]);
        };
        const auto spacing = [&](qsizetype i, qsizetype j) {
            return finite(j) ? std::abs(curve.x[i] - curve.x[j]) * a.width() / view.width() : INFINITY;
        };
        const auto bounds = a.adjusted(-.001, -.001, .001, .001);
        // Stagger the keys of coincident series without shifting their data.
        // In dense overlays each marker still sits on an actual plotted sample.
        const bool keyed = order.size() > 1 && order.size() <= 8 &&
                           (curve.role == Role::Series || curve.role == Role::Total);
        const double interval = 64. + 10. * order.size();
        const double phase = (k % order.size() + .5) * interval / order.size();
        double previousKey = -INFINITY;
        for (qsizetype i = 0; i < n; ++i) {
            if (!finite(i))
                continue;
            const auto pos = mapPoint(a, view, curve.x[i], curve.y[i]);
            const bool start = !finite(i - 1);
            if (!points) {
                if (start)
                    path.moveTo(pos);
                else
                    path.lineTo(pos);
            }
            if (!bounds.contains(pos))
                continue;
            const bool isolated = start && !finite(i + 1);
            if (!points && !isolated && (curve.draw == Draw::Line || m_markers == Markers::None))
                continue;
            const double gap = std::min(spacing(i, i - 1), spacing(i, i + 1));
            // Marker density is purely visual. Never thin the polyline, bridge
            // a missing value, or join separately acquired point sets.
            if (!points && !isolated && m_markers == Markers::Auto && (gap < 8. || order.size() > 8)) {
                const double at = pos.x() - a.left() - phase;
                if (!keyed || std::abs(std::remainder(at, interval)) > 4. ||
                    std::abs(previousKey - pos.x()) < interval * .5)
                    continue;
                previousKey = pos.x();
            }
            double radius = points ? std::clamp(gap * .24, 1.28, 3.4) : 2.25;
            if (points && curve.role == Role::Input)
                radius *= 1.16;
            if (curve.role == Role::Flag)
                radius = 4.2;
            mark(symbols, pos, trace.symbol, radius);
        }
        if (!path.isEmpty()) {
            p.setPen(stroke(trace, active));
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
        }
        if (!symbols.isEmpty()) {
            p.save();
            p.setClipRect(a.adjusted(-7, -7, 7, 7));
            p.setPen(QPen(trace.color, active || curve.role == Role::Flag ? 2. : 1.4, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            // Hollow symbols expose coincident observations from other scans.
            p.setBrush(points && curve.role != Role::Flag ? QBrush(Qt::NoBrush) : QBrush(Qt::white));
            p.drawPath(symbols);
            p.restore();
        }
    }
    p.restore();
}

void SpectrumPlot::paintSpectrum(QPainter &p) {
    const auto a = area();
    int right = width() - 10;
    for (const auto *control : {m_toggleSplit, m_all})
        if (!control->isHidden())
            right = std::min(right, control->x() - 5);
    auto titleFont = UiTheme::font(10);
    titleFont.setWeight(QFont::DemiBold);
    p.setFont(titleFont);
    p.setPen(m_windowField ? QColor("#006e64") : ink);
    auto title = plotTitle();
    if (m_solo >= 0 && !m_windowField)
        title = m_curves[m_solo].name + "   ·   " + title;
    p.drawText(QRectF(12, 3, std::max(1, right - 12), 26), Qt::AlignLeft | Qt::AlignVCenter,
               p.fontMetrics().elidedText(title, Qt::ElideMiddle, std::max(1, right - 12)));
    if (!m_hasData) {
        if (!m_curves.isEmpty())
            p.drawText(a, Qt::AlignCenter, tr("所选晶体没有有效曲线"));
        return;
    }

    // Cache the static layer so reading a dense scan only repaints the guide.
    const auto dpr = devicePixelRatioF();
    if (m_layer.isNull() || m_layer.devicePixelRatio() != dpr || m_layer.size() != size() * dpr) {
        m_layer = QPixmap(size() * dpr);
        m_layer.setDevicePixelRatio(dpr);
        m_layer.fill(Qt::transparent);
        QPainter layer(&m_layer);
        layer.setRenderHint(QPainter::Antialiasing);
        drawSpectrumPanel(layer, false, panelArea(false), width(), true);
        if (m_split) {
            drawSpectrumPanel(layer, true, panelArea(true), width(), true);
            layer.setPen(tickInk);
            layer.setFont(UiTheme::font(9));
            const auto top = panelArea(true).top();
            if (!m_showLegend || width() >= 480)
                layer.drawText(QRectF(70, top - (m_showLegend ? 34 : 27), width() - 84, 25),
                               Qt::AlignVCenter | Qt::AlignRight, tr("独立纵轴"));
        }
        layer.setPen(ink);
        layer.setFont(UiTheme::font(width() < 400 ? 9 : 10));
        layer.translate(14, a.center().y());
        layer.rotate(-90);
        layer.drawText(QRectF(-a.height() / 2 - 9, -12, a.height() + 18, 24), Qt::AlignCenter,
                       layer.fontMetrics().elidedText(m_yLabel, Qt::ElideMiddle, int(a.height() + 16)));
    }
    p.drawPixmap(0, 0, m_layer);
    drawGuide(p, panelArea(false));
    if (m_split)
        drawGuide(p, panelArea(true), true);
    if (m_snapCurve >= 0) {
        p.setPen(QPen(SpectrumStyle::trace(m_curves[m_snapCurve], m_snapCurve).color, 2));
        p.setBrush(Qt::white);
        p.drawEllipse(m_snap, 4., 4.);
    }
}

QString SpectrumPlot::cursorText(bool detail) {
    const auto coords = dataAt(m_cursor, detail);
    if (m_style == Style::Spectroscopy && m_drag == Drag::None && !m_windowField) {
        const auto a = panelArea(detail);
        const auto view = panelView(detail);
        const auto toleranceX = 10. * view.width() / a.width();
        double best = 100.;
        qsizetype nearest = -1;
        for (int k = 0; k < m_curves.size(); ++k) {
            if (inDetail(k) != detail || !curveVisible(k))
                continue;
            const auto &curve = m_curves[k];
            for (qsizetype i = 0; i < std::min(curve.x.size(), curve.y.size()); ++i) {
                if (std::abs(curve.x[i] - coords.x()) > toleranceX || !std::isfinite(curve.x[i]) ||
                    !std::isfinite(curve.y[i]))
                    continue;
                const auto pos = mapPoint(a, view, curve.x[i], curve.y[i]);
                const auto offset = pos - m_cursor;
                const double d2 = QPointF::dotProduct(offset, offset);
                if (d2 < best && a.contains(pos)) {
                    best = d2;
                    m_snapCurve = k;
                    nearest = i;
                    m_snap = pos;
                }
            }
        }
        if (m_snapCurve >= 0) {
            const auto &curve = m_curves[m_snapCurve];
            return QStringLiteral("%1   ·   x = %2    y = %3")
                .arg(curve.name, QString::number(curve.x[nearest], 'g', 10),
                     QString::number(curve.y[nearest], 'g', 10));
        }
    }
    return QStringLiteral("x = %1    y = %2").arg(coords.x(), 0, 'g', 9).arg(coords.y(), 0, 'g', 9);
}
