#include "QMergeView.h"
#include "PlotStyle.h"
#include "PlotUi.h"
#include "SpectrumStyle.h"
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <algorithm>
#include <array>

namespace {
const QColor ink("#26445f"), line("#cddbe7"), empty("#e4eaf0"), single("#21877c"), overlap("#3777ba"),
    cross("#7159aa"), estimate("#d48620");
QColor statusColor(const QMerge::Cell &c) {
    return c.settings > 1              ? cross
           : c.crystals > 1            ? overlap
           : c.crystals                ? single
           : std::isfinite(c.estimate) ? estimate
                                       : empty;
}
const std::array<QRgb, 256> &ramp() {
    static const auto pixels = [] {
        QImage bar(256, 1, QImage::Format_RGB32);
        QLinearGradient gradient(0., 0., 255., 0.);
        gradient.setColorAt(0, QColor("#440154"));
        gradient.setColorAt(.25, QColor("#3b528b"));
        gradient.setColorAt(.5, QColor("#21918c"));
        gradient.setColorAt(.75, QColor("#5ec962"));
        gradient.setColorAt(1, QColor("#fde725"));
        QPainter p(&bar);
        p.fillRect(bar.rect(), gradient);
        p.end();
        std::array<QRgb, 256> result{};
        for (int i = 0; i < 256; ++i)
            result[i] = bar.pixel(i, 0);
        return result;
    }();
    return pixels;
}
} // namespace

QMergeView::QMergeView(Mode mode, QWidget *parent) : QWidget(parent), m_mode(mode) {
    setMinimumSize(300, mode == Coverage ? 136 : 206);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName(mode == Coverage ? tr("各谱仪状态的 q 覆盖") : tr("q 与能量转移矩阵"));
}
QColor QMergeView::settingColor(int id) {
    return SpectrumStyle::palette(id);
}
QColor QMergeView::binColor(const QMerge::Bin &b) {
    return b.crossSetting ? cross
           : b.overlaps   ? overlap
           : b.measured   ? single
           : b.estimated  ? estimate
                          : empty;
}
void QMergeView::setResult(std::shared_ptr<const QMerge::Result> result) {
    m_result = std::move(result);
    m_selected = -1;
    m_image = {};
    m_peak = 1;
    m_min = INFINITY;
    m_max = -INFINITY;
    QSet<int> settings;
    if (m_result)
        for (const auto &b : m_result->bins) {
            m_peak = std::max(m_peak, b.crystals);
            if (m_mode == Coverage) {
                for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it)
                    settings.insert(it.key());
            } else
                for (const auto &v : b.cells)
                    if (v.crystals) {
                        m_min = std::min(m_min, v.measured);
                        m_max = std::max(m_max, v.measured);
                    }
        }
    m_settingIds = settings.values();
    std::sort(m_settingIds.begin(), m_settingIds.end());
    update();
}
void QMergeView::setMode(Mode mode) {
    m_mode = mode;
    m_image = {};
    update();
}
void QMergeView::selectBin(int bin) {
    m_selected = bin;
    update();
}
QRectF QMergeView::plotArea() const {
    // The map sits inside the tab frame. Allow for its 7 px margins so the
    // same q positions line up vertically in the histogram and energy map.
    return QRectF(rect()).adjusted(m_mode == Coverage ? 86 : 79, 32, m_mode == Coverage ? -75 : -68, -30);
}
int QMergeView::binAt(double x) const {
    if (!m_result)
        return -1;
    const auto area = plotArea();
    const auto &s = m_result->options;
    return m_result->indexOf(s.lower + (x - area.left()) * (s.upper - s.lower) / area.width());
}
int QMergeView::energyAt(double y) const {
    const auto area = plotArea();
    const auto &axis = m_result->energy;
    const double e = axis.first() + (area.bottom() - y) / area.height() * (axis.last() - axis.first());
    const int j = int(std::lower_bound(axis.cbegin(), axis.cend(), e) - axis.cbegin());
    return j && (j == axis.size() || e - axis[j - 1] < axis[j] - e) ? j - 1 : j;
}
void QMergeView::rebuildMap(const QRectF &area) {
    if (m_image.size() == area.size().toSize())
        return;
    m_image = QImage(area.size().toSize(), QImage::Format_RGB32);
    const auto &colors = ramp();
    QVector<int> bins;
    for (int x = 0; x < m_image.width(); ++x)
        bins.append(binAt(area.left() + x + .5));
    for (int y = 0; y < m_image.height(); ++y) {
        const int e = energyAt(area.top() + y + .5);
        auto *row = reinterpret_cast<QRgb *>(m_image.scanLine(y));
        for (int x = 0; x < m_image.width(); ++x) {
            const auto &v = m_result->bins[bins[x]].cells[e];
            if (m_mode == Status)
                row[x] = statusColor(v).rgb();
            else if (v.crystals) {
                const double t = m_max > m_min ? (v.measured - m_min) / (m_max - m_min) : .5;
                row[x] = colors[std::clamp(int(t * 255.), 0, 255)];
            } else
                row[x] = empty.rgb(); // Estimate-only cells are never coloured as measurements.
        }
    }
}
void QMergeView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    if (!m_result)
        return;
    const auto a = plotArea();
    const auto &s = m_result->options;
    const auto xFor = [&](double q) { return a.left() + (q - s.lower) * a.width() / (s.upper - s.lower); };
    p.setPen(ink);
    p.setFont(UiTheme::font(9));
    const auto ticks = PlotStyle::ticks(s.lower, s.upper, int(a.width() / 80));
    for (double v : ticks.major)
        p.drawText(QRectF(xFor(v) - 33, a.bottom() + 2, 66, 23), Qt::AlignCenter, PlotStyle::label(v, ticks));
    p.drawText(QRectF(a.right(), a.bottom() + 2, 65, 23), Qt::AlignRight | Qt::AlignVCenter, "q (Å⁻¹)");
    if (m_mode != Intensity) {
        const QList<QPair<QString, QColor>> labels{{tr("单晶体"), single},
                                                   {tr("同状态重叠"), overlap},
                                                   {tr("跨状态重叠"), cross},
                                                   {tr("仅估算"), estimate},
                                                   {tr("缺测"), empty}};
        int x = 12;
        if (m_mode == Coverage && width() > 560) {
            const auto strip = tr("色带");
            p.drawText(QRect(x, 3, width() - x, 24), Qt::AlignLeft | Qt::AlignVCenter, strip);
            x += p.fontMetrics().horizontalAdvance(strip) + 10;
        }
        for (const auto &[name, color] : labels) {
            if (x + p.fontMetrics().horizontalAdvance(name) + 18 > width())
                break;
            p.fillRect(x, 10, 11, 11, color);
            p.drawText(QRect(x + 16, 3, width() - x - 18, 24), Qt::AlignLeft | Qt::AlignVCenter, name);
            x += p.fontMetrics().horizontalAdvance(name) + 34;
        }
        if (m_mode == Coverage) {
            const auto bars = tr("柱形");
            const int labelWidth = p.fontMetrics().horizontalAdvance(bars) + 10;
            const int room = width() - x - labelWidth - 14;
            const int count = std::min(int(m_settingIds.size()), room / 55);
            if (count > 0) {
                const int extra = count < m_settingIds.size() ? 14 : 0;
                int pos = width() - count * 55 - labelWidth - extra;
                p.drawText(QRect(pos, 3, labelWidth, 24), Qt::AlignLeft | Qt::AlignVCenter, bars);
                pos += labelWidth;
                for (int i = 0; i < count; ++i) {
                    p.fillRect(pos, 10, 11, 11, settingColor(m_settingIds[i]));
                    p.drawText(QRect(pos + 16, 3, 38, 24), Qt::AlignLeft | Qt::AlignVCenter,
                               QString("S%1").arg(m_settingIds[i] + 1));
                    pos += 55;
                }
                if (extra)
                    p.drawText(QRect(pos, 3, extra, 24), Qt::AlignCenter, "…");
            }
        }
    }
    if (m_mode == Coverage) {
        const auto bars = a.adjusted(0, 0, 0, -16);
        p.save();
        p.translate(22, bars.center().y());
        p.rotate(-90);
        const auto yTitle = tr("晶体谱数");
        if (p.fontMetrics().horizontalAdvance(yTitle) <= bars.height() + 6)
            p.drawText(QRectF(-bars.height() / 2 - 3, -12, bars.height() + 6, 24), Qt::AlignCenter, yTitle);
        p.restore();
        const auto yFor = [&](int n) { return bars.bottom() - n * bars.height() / m_peak; };
        const auto counts = PlotStyle::ticks(0, m_peak, 3);
        for (const double v : counts.major) {
            if (std::abs(v - std::round(v)) > .0001)
                continue;
            const auto y = yFor(int(std::round(v)));
            p.setPen(line);
            p.drawLine(QPointF(a.left(), y), QPointF(a.right(), y));
            p.setPen(ink);
            p.drawText(QRectF(0, y - 10, a.left() - 6, 20), Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(v));
        }
        for (const auto &b : m_result->bins) {
            const double left = xFor(b.low), w = xFor(b.high) - left, pad = std::min(1.5, w * .075);
            const double inner = std::max(.5, w - 2. * pad);
            p.fillRect(QRectF(left + pad, a.bottom() - 12, inner, 12), binColor(b));
            int y = 0;
            for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it) {
                const int next = y + int(it->members.size());
                p.fillRect(QRectF(left + pad, yFor(next), inner, yFor(y) - yFor(next)),
                           settingColor(it.key()));
                y = next;
            }
        }
    } else {
        rebuildMap(a);
        p.drawImage(a.topLeft(), m_image);
        const auto &e = m_result->energy;
        const auto scale = PlotStyle::ticks(e.first(), e.last(), int(a.height() / 44));
        for (double v : scale.major) {
            const double y = a.bottom() - a.height() * (v - e.first()) / (e.last() - e.first());
            p.drawText(QRectF(12, y - 10, a.left() - 19, 20), Qt::AlignRight | Qt::AlignVCenter,
                       PlotStyle::label(v, scale));
        }
        p.save();
        p.translate(12, a.center().y());
        p.rotate(-90);
        p.drawText(QRectF(-a.height() / 2, -11, a.height(), 21), Qt::AlignCenter, tr("能损 (eV)"));
        p.restore();
        if (m_mode == Intensity) {
            const int x = int(a.left()), w = std::min(int(a.width() / 3.), 256);
            p.drawText(QRect(x, 2, 90, 25), Qt::AlignVCenter, QString::number(m_min, 'g', 4));
            for (int j = 0; j < w; ++j)
                p.fillRect(QRect(x + 78 + j, 9, 1, 11), QColor::fromRgb(ramp()[j * 255 / (w - 1)]));
            p.drawText(QRect(x + w + 87, 2, width() - x - w - 90, 25), Qt::AlignVCenter,
                       QString::number(m_max, 'g', 4) + "  " + m_result->unit);
        }
    }
    if (m_selected >= 0 && m_selected < m_result->bins.size()) {
        const auto &bin = m_result->bins[m_selected];
        const auto selection =
            QRectF(xFor(bin.low), a.top() - 2, xFor(bin.high) - xFor(bin.low), a.height() + 4);
        p.setPen(QPen(Qt::white, 3.));
        p.drawRect(selection);
        p.setPen(QPen(QColor("#14345a"), 1.5));
        p.drawRect(selection);
    }
}
void QMergeView::mousePressEvent(QMouseEvent *e) {
    if (m_result && e->button() == Qt::LeftButton && plotArea().contains(e->position()))
        emit picked(binAt(e->position().x()));
}
void QMergeView::keyPressEvent(QKeyEvent *e) {
    if (m_result && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right))
        emit picked(
            std::clamp(m_selected + (e->key() == Qt::Key_Left ? -1 : 1), 0, int(m_result->bins.size()) - 1));
    else
        QWidget::keyPressEvent(e);
}
void QMergeView::mouseMoveEvent(QMouseEvent *e) {
    const int index = binAt(e->position().x());
    if (index < 0 || !plotArea().contains(e->position())) {
        QToolTip::hideText();
        return;
    }
    const auto &b = m_result->bins[index];
    QString text = tr("q %1–%2 Å⁻¹ · %3 条晶体谱 · %4 个状态")
                       .arg(b.low)
                       .arg(b.high)
                       .arg(b.crystals)
                       .arg(b.parts.size());
    if (m_mode != Coverage) {
        const auto j = energyAt(e->position().y());
        const auto &v = b.cells[j];
        text += "\n" + QString::number(m_result->energy[j], 'g', 8) + " eV  ·  ";
        text += v.crystals
                    ? tr("实测 %1 · 有效 q %2 · %3 条谱").arg(v.measured).arg(v.effectiveQ).arg(v.crystals)
                : std::isfinite(v.estimate) ? tr("估算 %1").arg(v.estimate)
                                            : tr("缺测");
    } else {
        for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it)
            text += tr("\nS%1 · %2 条谱").arg(it.key() + 1).arg(it->members.size());
    }
    QToolTip::showText(e->globalPosition().toPoint(), text, this);
}
void QMergeView::contextMenuEvent(QContextMenuEvent *e) {
    if (!m_result)
        return;
    QMenu menu(this);
    PlotUi::addSaveImageAction(menu, this, m_mode == Coverage ? "q_coverage.png" : "q_map.png",
                               [this] { return grab().toImage(); });
    menu.exec(e->globalPos());
}
