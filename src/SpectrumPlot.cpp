#include "SpectrumPlot.h"
#include "PlotStyle.h"
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
double inverseSignedLog(double value, double scale) {
    const double magnitude = std::abs(value);
    const double y = magnitude < 1. ? scale * std::expm1(magnitude)
        : std::exp(std::min(std::log(std::numeric_limits<double>::max()) - 1,
                            std::log(scale) + magnitude + std::log1p(-std::exp(-magnitude))));
    return std::copysign(y, value);
}

void appendPlus(QPainterPath &path, QPointF center) {
    constexpr qreal radius = 2.7;
    path.moveTo(center - QPointF(radius, 0));
    path.lineTo(center + QPointF(radius, 0));
    path.moveTo(center - QPointF(0, radius));
    path.lineTo(center + QPointF(0, radius));
}
} // namespace

SpectrumPlot::SpectrumPlot(QWidget *parent, Style style) : QWidget(parent), m_style(style) {
    setMinimumSize(300, 220);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    if (style == Style::Spectroscopy) {
        m_grid = false;
        m_minorTicks = false;
    }
}
QRectF SpectrumPlot::area() const {
    int legendRows = std::min(3, (int(m_curves.size()) + 1) / 2);
    int top = m_style == Style::Spectroscopy ? 35 : 40 + legendRows * 19;
    return QRectF(82, top, std::max(1, width() - 108), std::max(1, height() - top - 65));
}
void SpectrumPlot::setCurves(const QVector<SpectrumCurve> &curves, const QString &title,
                             const QString &xLabel, const QString &yLabel, double signedLogYScale) {
    m_zoomBox.cancel();
    m_curves = curves;
    m_title = title;
    m_xLabel = xLabel;
    m_yLabel = yLabel;
    m_signedLogYScale = signedLogYScale;
    double x0 = INFINITY, x1 = -INFINITY, y0 = INFINITY, y1 = -INFINITY;
    for (const auto &c : curves) {
        if (c.draw == SpectrumCurve::Draw::LegendOnly)
            continue;
        for (qsizetype i = 0; i < std::min(c.x.size(), c.y.size()); ++i)
            if (std::isfinite(c.x[i]) && std::isfinite(c.y[i])) {
                x0 = std::min(x0, c.x[i]);
                x1 = std::max(x1, c.x[i]);
                const double y = PlotStyle::transform(c.y[i], usesSignedLogY(), m_signedLogYScale);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
    }
    // Keep the energy axis when every series is a legend entry.
    if (!std::isfinite(x0)) {
        for (const auto &c : curves) {
            if (c.draw != SpectrumCurve::Draw::LegendOnly)
                continue;
            for (double x : c.x) {
                if (std::isfinite(x)) {
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                }
            }
        }
        y0 = y1 = 0;
    }
    m_hasData = std::isfinite(x0);
    if (!m_hasData) {
        x0 = 0;
        x1 = 1;
        y0 = 0;
        y1 = 1;
    }
    if (x1 <= x0) {
        x0 -= .5;
        x1 += .5;
    }
    if (y1 <= y0) {
        y0 -= .5;
        y1 += .5;
    }
    double margin = (y1 - y0) * .06;
    m_extent = {x0, y0 - margin, x1 - x0, y1 - y0 + 2 * margin};
    m_view = m_extent;
    update();
}
void SpectrumPlot::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    p.setRenderHint(QPainter::Antialiasing);
    auto a = area();
    const bool spectroscopy = m_style == Style::Spectroscopy;
    auto f = UiTheme::font(spectroscopy ? 10 : 9);
    p.setFont(f);
    p.setPen(Qt::black);
    p.drawText(QRectF(5, 8, width() - 10, 24), Qt::AlignCenter, m_title);
    if (!m_hasData) {
        if (!m_curves.isEmpty())
            p.drawText(a, Qt::AlignCenter, tr("所选晶体没有有效曲线"));
        return;
    }
    auto point = [&](double x, double y) {
        return QPointF(a.left() + (x - m_view.left()) / m_view.width() * a.width(),
                       a.bottom() - (PlotStyle::transform(y, usesSignedLogY(), m_signedLogYScale) - m_view.top()) /
                                        m_view.height() * a.height());
    };
    auto curveColor = [&](int k) {
        if (m_curves[k].color.isValid())
            return m_curves[k].color;
        static const QColor colors[]{"#19539b", "#df482f", "#65aa4d", "#8658a3", "#c58b22", "#198586"};
        return spectroscopy ? colors[k % 6] : PlotStyle::curveColor(k);
    };
    int xTicks = std::clamp(int(a.width() / (m_fineGrid ? 55 : 100)), 2, m_fineGrid ? 20 : 10);
    int yTicks = std::clamp(int(a.height() / (m_fineGrid ? 34 : 60)), 2, m_fineGrid ? 20 : 10);
    PlotStyle::axis(p, a, PlotStyle::ticks(m_view.left(), m_view.right(), xTicks), m_view.left(),
                    m_view.right(), true, false, m_grid, m_minorTicks, f.pointSize(), m_fineGrid);
    const double yLo = usesSignedLogY() ? inverseSignedLog(m_view.top(), m_signedLogYScale) : m_view.top();
    const double yHi = usesSignedLogY() ? inverseSignedLog(m_view.bottom(), m_signedLogYScale) : m_view.bottom();
    PlotStyle::axis(p, a, PlotStyle::ticks(yLo, yHi, yTicks, usesSignedLogY(), m_signedLogYScale), yLo, yHi,
                    false, false, m_grid, m_minorTicks, f.pointSize(), m_fineGrid);
    p.save();
    p.setClipRect(a);
    for (int k = 0; k < m_curves.size(); ++k) {
        const auto &c = m_curves[k];
        if (c.draw == SpectrumCurve::Draw::LegendOnly)
            continue;
        QColor color = curveColor(k);
        QPen pen(color, 1.4, c.dashed ? Qt::DashLine : Qt::SolidLine);
        p.setPen(pen);
        QPainterPath path;
        QPainterPath marks;
        bool begin = true;
        for (qsizetype i = 0; i < std::min(c.x.size(), c.y.size()); ++i) {
            if (!std::isfinite(c.x[i]) || !std::isfinite(c.y[i])) {
                begin = true;
                continue;
            }
            auto pos = point(c.x[i], c.y[i]);
            if (c.draw == SpectrumCurve::Draw::Circles) {
                p.drawEllipse(pos, 3.5, 3.5);
                continue;
            }
            if (spectroscopy && c.draw == SpectrumCurve::Draw::Samples && a.contains(pos))
                appendPlus(marks, pos);
            if (begin) {
                path.moveTo(pos);
                begin = false;
            } else
                path.lineTo(pos);
        }
        p.drawPath(path);
        if (!marks.isEmpty()) {
            p.setPen(QPen(color, 1.15));
            p.drawPath(marks);
        }
    }
    p.restore();
    p.setPen(QPen(Qt::black, spectroscopy ? 1.5 : 1.0));
    p.drawRect(a);
    p.drawText(QRectF(a.left(), height() - 28, a.width(), 22), Qt::AlignCenter, m_xLabel);
    p.save();
    p.translate(16, a.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-a.height() / 2, -12, a.height(), 24), Qt::AlignCenter, m_yLabel);
    p.restore();
    int visible = std::min(6, int(m_curves.size()));
    if (spectroscopy) {
        QStringList names;
        int widest = 0;
        for (int k = 0; k < visible; ++k) {
            const auto text = k == visible - 1 && visible < m_curves.size()
                ? tr("另有 %1 条曲线").arg(m_curves.size() - k) : m_curves[k].name;
            names << p.fontMetrics().elidedText(text, Qt::ElideMiddle, int(a.width() * .45));
            widest = std::max(widest, p.fontMetrics().horizontalAdvance(names.last()));
        }
        const int lineHeight = p.fontMetrics().height() + 2;
        QRectF box(a.right() - widest - 47, a.top() + 5, widest + 42, lineHeight * visible + 4);
        QRectF leftBox = box;
        leftBox.moveLeft(a.left() + 5);
        qsizetype underRight = 0, underLeft = 0;
        for (const auto &curve : m_curves) {
            if (curve.draw == SpectrumCurve::Draw::LegendOnly)
                continue;
            for (qsizetype i = 0; i < std::min(curve.x.size(), curve.y.size()); ++i) {
                const auto pos = point(curve.x[i], curve.y[i]);
                underRight += box.contains(pos);
                underLeft += leftBox.contains(pos);
            }
        }
        if (underLeft < underRight)
            box = leftBox;
        p.fillRect(box, QColor(255, 255, 255, 218));
        for (int k = 0; k < visible; ++k) {
            QRectF label(box.left() + 4, box.top() + 2 + k * lineHeight, widest, lineHeight);
            const auto &c = m_curves[k];
            p.setPen(c.draw == SpectrumCurve::Draw::LegendOnly ? QColor(Qt::darkGray) : QColor(Qt::black));
            p.drawText(label, Qt::AlignRight | Qt::AlignVCenter, names[k]);
            if ((visible < m_curves.size() && k == visible - 1) ||
                c.draw == SpectrumCurve::Draw::LegendOnly)
                continue;
            const QPointF center(box.right() - 16, label.center().y());
            p.setPen(QPen(curveColor(k), 1.5, c.dashed ? Qt::DashLine : Qt::SolidLine));
            if (c.draw == SpectrumCurve::Draw::Circles)
                p.drawEllipse(center, 3.5, 3.5);
            else {
                p.drawLine(center - QPointF(12, 0), center + QPointF(12, 0));
                if (c.draw == SpectrumCurve::Draw::Samples) {
                    p.setPen(QPen(curveColor(k), 1.15));
                    QPainterPath mark;
                    appendPlus(mark, center);
                    p.drawPath(mark);
                }
            }
        }
        return;
    }
    for (int k = 0; k < visible; ++k) {
        const auto &c = m_curves[k];
        QColor color = c.color.isValid() ? c.color : PlotStyle::curveColor(k);
        double x = a.left() + (k % 2) * a.width() / 2;
        double y = 39 + (k / 2) * 19;
        p.setPen(QPen(color, 1.5, c.dashed ? Qt::DashLine : Qt::SolidLine));
        if (c.draw != SpectrumCurve::Draw::LegendOnly) {
            if (c.draw == SpectrumCurve::Draw::Circles)
                p.drawEllipse(QPointF(x + 12, y), 3.5, 3.5);
            else
                p.drawLine(QPointF(x, y), QPointF(x + 23, y));
        }
        p.setPen(Qt::black);
        if (m_curves.size() > visible && k == visible - 1) {
            p.drawText(QRectF(x, y - 9, a.width() / 2 - 5, 18), Qt::AlignVCenter,
                       tr("另有 %1 条曲线").arg(m_curves.size() - visible + 1));
            continue;
        }
        p.drawText(QRectF(x + 30, y - 9, a.width() / 2 - 35, 18), Qt::AlignVCenter,
                   fontMetrics().elidedText(c.name, Qt::ElideRight, int(a.width() / 2 - 35)));
    }
}
void SpectrumPlot::wheelEvent(QWheelEvent *e) {
    m_zoomBox.cancel();
    if (!m_hasData || !area().contains(e->position()))
        return;
    auto a = area();
    double fx = (e->position().x() - a.left()) / a.width(),
           fy = (a.bottom() - e->position().y()) / a.height(), factor = e->angleDelta().y() > 0 ? .8 : 1.25;
    double x = m_view.left() + fx * m_view.width(), y = m_view.top() + fy * m_view.height();
    QRectF next(x - fx * m_view.width() * factor, y - fy * m_view.height() * factor, m_view.width() * factor,
                m_view.height() * factor);
    if (next.width() > m_extent.width() * 1e-8 && next.height() > m_extent.height() * 1e-8 &&
        next.width() < m_extent.width() * 1e4 && next.height() < m_extent.height() * 1e4)
        m_view = next;
    update();
    e->accept();
}
void SpectrumPlot::mouseDoubleClickEvent(QMouseEvent *) {
    m_zoomBox.cancel();
    m_view = m_extent;
    update();
}
void SpectrumPlot::mouseMoveEvent(QMouseEvent *e) {
    auto a = area();
    if (m_zoomBox.active()) {
        m_zoomBox.move(e->position(), a);
        return;
    }
    if (a.contains(e->position()) && m_hasData) {
        double x = m_view.left() + (e->position().x() - a.left()) / a.width() * m_view.width(),
               y = m_view.top() + (a.bottom() - e->position().y()) / a.height() * m_view.height();
        if (usesSignedLogY())
            y = inverseSignedLog(y, m_signedLogYScale);
        QToolTip::showText(e->globalPosition().toPoint(),
                           QString("x = %1\ny = %2").arg(x, 0, 'g', 9).arg(y, 0, 'g', 9), this);
    } else
        QToolTip::hideText();
}

void SpectrumPlot::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton && m_hasData && area().contains(e->position())) {
        setFocus();
        QToolTip::hideText();
        m_zoomBox.begin(this, e->position());
        e->accept();
    } else
        QWidget::mousePressEvent(e);
}

void SpectrumPlot::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || !m_zoomBox.active()) {
        QWidget::mouseReleaseEvent(e);
        return;
    }
    const auto bounds = area();
    const auto selected = m_zoomBox.finish(e->position(), bounds);
    if (!selected.isEmpty()) {
        const auto view = PlotUi::zoomView(m_view, selected, bounds, true);
        if (view.width() > m_extent.width() * 1e-8 && view.height() > m_extent.height() * 1e-8) {
            m_view = view;
            update();
        }
    }
    e->accept();
}

void SpectrumPlot::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape && m_zoomBox.active()) {
        m_zoomBox.cancel();
        e->accept();
    } else
        QWidget::keyPressEvent(e);
}

void SpectrumPlot::contextMenuEvent(QContextMenuEvent *e) {
    m_zoomBox.cancel();
    QMenu menu(this);
    menu.addAction(tr("复位坐标范围"), this, [this] {
        m_view = m_extent;
        update();
    });
    auto grid = menu.addAction(tr("主刻度网格"));
    grid->setCheckable(true);
    grid->setChecked(m_grid);
    connect(grid, &QAction::toggled, this, [this](bool v) {
        m_grid = v;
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
    PlotUi::addSaveImageAction(menu, this, QStringLiteral("spectrum.png"), [this] { return grab().toImage(); })
        ->setEnabled(m_hasData);
    menu.exec(e->globalPos());
}
