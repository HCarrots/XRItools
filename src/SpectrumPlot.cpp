#include "SpectrumPlot.h"
#include "PlotStyle.h"
#include "WorkflowUi.h"
#include <QActionGroup>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QToolTip>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

SpectrumPlot::SpectrumPlot(QWidget *parent, Style style) : QWidget(parent), m_style(style) {
    setMinimumSize(300, 220);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    if (style == Style::Spectroscopy)
        createPlotControls();
}

QRectF SpectrumPlot::area() const {
    if (m_style == Style::Spectroscopy) {
        int top = (m_showLegend && !m_curves.isEmpty() && (!m_title.isEmpty() || m_windowField)) ? 65 : 40;
        if (m_legendBreak)
            top += 25;
        return QRectF(78, top, std::max(1, width() - 106), std::max(1, height() - top - 54));
    }
    int legendRows = std::min(3, (int(m_curves.size()) + 1) / 2);
    int top = 40 + (m_showLegend ? legendRows * 19 : 0);
    return QRectF(82, top, std::max(1, width() - 108), std::max(1, height() - top - 65));
}
void SpectrumPlot::setCurves(const QVector<SpectrumCurve> &curves, const QString &title,
                             const QString &xLabel, const QString &yLabel) {
    cancelInteraction();
    const bool hadData = m_hasData;
    const bool keepX = m_lockX && hadData && m_xLabel == xLabel;
    const auto previous = m_view;
    m_curves = curves;
    m_title = title;
    m_xLabel = xLabel;
    m_yLabel = yLabel;
    m_solo = m_highlight = -1;
    m_page = 0;
    m_valid.fill(false, curves.size());
    double x0 = INFINITY, x1 = -INFINITY;
    bool input = false, corrected = false;
    for (int k = 0; k < curves.size(); ++k) {
        const auto &c = curves[k];
        for (qsizetype i = 0; i < std::min(c.x.size(), c.y.size()); ++i) {
            if (!std::isfinite(c.x[i]) || !std::isfinite(c.y[i]))
                continue;
            m_valid[k] = true;
            x0 = std::min(x0, c.x[i]);
            x1 = std::max(x1, c.x[i]);
        }
        input |= m_valid[k] && c.role == SpectrumCurve::Role::Input;
        corrected |= m_valid[k] && c.role == SpectrumCurve::Role::Corrected;
    }
    m_hasData = std::isfinite(x0);
    if (!m_hasData) {
        x0 = 0;
        x1 = 1;
    }
    if (x1 <= x0) {
        x0 -= .5;
        x1 += .5;
    }
    m_extent = {x0, 0, x1 - x0, 1};
    m_detailAvailable = m_style == Style::Spectroscopy && input && corrected;
    m_split = canSplit() && m_preferSplit;
    m_view = m_extent;
    if (keepX && m_hasData && previous.right() > x0 && previous.left() < x1) {
        m_view.setLeft(previous.left());
        m_view.setRight(previous.right());
    }
    fitVerticalRanges(false);
    layoutPlotControls();
    if (hadData != m_hasData)
        emit dataAvailabilityChanged(m_hasData);
    update();
}

void SpectrumPlot::bindEnergyWindow(QLineEdit *field, const QString &caption) {
    auto *pick = field->addAction(WorkflowUi::icon("crosshair"), QLineEdit::TrailingPosition);
    pick->setObjectName("Pick_" + field->objectName());
    pick->setText(tr("从图中选择%1").arg(caption));
    pick->setToolTip(tr("在能谱上横向拖动选区，Ctrl 拖动追加一段，Esc 取消"));
    pick->setCheckable(true);
    pick->setEnabled(m_hasData);
    field->installEventFilter(this);
    connect(this, &SpectrumPlot::dataAvailabilityChanged, pick, &QAction::setEnabled);
    connect(pick, &QAction::triggered, this, [this, field, pick, caption](bool checked) {
        cancelInteraction();
        if (!checked || !m_hasData || !isVisible() || !field->isVisible() || !field->isEnabled() ||
            field->isReadOnly()) {
            pick->setChecked(false);
            return;
        }
        m_windowField = field;
        m_pickAction = pick;
        m_windowCaption = caption;
        setCursor(Qt::CrossCursor);
        setFocus(Qt::ShortcutFocusReason);
        update();
    });
}

bool SpectrumPlot::eventFilter(QObject *obj, QEvent *event) {
    if (obj == m_windowField && (event->type() == QEvent::Hide || event->type() == QEvent::EnabledChange))
        cancelInteraction();
    if (m_style == Style::Spectroscopy &&
        (event->type() == QEvent::Enter || event->type() == QEvent::Leave)) {
        const auto button = qobject_cast<QToolButton *>(obj);
        const int index = button ? int(m_entries.indexOf(button)) : -1;
        if (index >= 0 && m_solo < 0 && m_valid.value(index)) {
            m_highlight = event->type() == QEvent::Enter ? index : -1;
            m_cursor = {-1, -1};
            m_snapCurve = -1;
            emit cursorChanged({});
            if (m_xPeer)
                m_xPeer->update();
            invalidateLayer();
        }
    }
    return QWidget::eventFilter(obj, event);
}

void SpectrumPlot::cancelInteraction() {
    if (m_pickAction)
        m_pickAction->setChecked(false);
    m_pickAction.clear();
    m_windowField.clear();
    m_drag = Drag::None;
    m_snapCurve = -1;
    m_cursor = {-1, -1};
    if (m_xPeer)
        m_xPeer->update();
    unsetCursor();
    update();
}

void SpectrumPlot::resetView() {
    cancelInteraction();
    m_view = m_extent;
    m_detailView = m_detailExtent;
    syncXAxis();
    invalidateLayer();
}

void SpectrumPlot::linkXAxis(SpectrumPlot *peer) {
    if (peer == this)
        return;
    if (m_xPeer && m_xPeer != peer) {
        m_xPeer->m_xPeer.clear();
        m_xPeer->update();
    }
    m_xPeer = peer;
    if (peer) {
        if (peer->m_xPeer && peer->m_xPeer != this)
            peer->linkXAxis(nullptr);
        peer->m_xPeer = this;
        syncXAxis();
    }
    update();
}

void SpectrumPlot::syncXAxis() {
    if (!m_xPeer || !m_hasData || !m_xPeer->m_hasData || m_xLabel != m_xPeer->m_xLabel)
        return;
    m_xPeer->m_view.setLeft(m_view.left());
    m_xPeer->m_view.setRight(m_view.right());
    m_xPeer->m_snapCurve = -1;
    m_xPeer->invalidateLayer();
}

QRectF SpectrumPlot::panelArea(bool detail) const {
    auto a = area();
    if (m_split) {
        const double gap = m_showLegend ? 45 : 30;
        const double boundary = a.top() + .60 * (a.height() - gap);
        if (detail)
            a.setTop(boundary + gap);
        else
            a.setBottom(boundary);
    }
    return a;
}

QRectF SpectrumPlot::panelView(bool detail) const {
    return detail ? QRectF(m_view.x(), m_detailView.y(), m_view.width(), m_detailView.height()) : m_view;
}

void SpectrumPlot::setPanelView(const QRectF &view, bool detail) {
    if (detail) {
        m_detailView = view;
        m_view.setRect(view.x(), m_view.y(), view.width(), m_view.height());
    } else {
        m_view = view;
    }
    m_snapCurve = -1;
    syncXAxis();
    invalidateLayer();
}

QPointF SpectrumPlot::dataAt(const QPointF &point, bool detail) const {
    const auto a = panelArea(detail);
    const auto view = panelView(detail);
    return {view.left() + (point.x() - a.left()) * view.width() / a.width(),
            view.top() + (a.bottom() - point.y()) * view.height() / a.height()};
}

double SpectrumPlot::nearestEnergy(double x) const {
    // The abscissa may be descending, irregular, or shared by several fit components.
    double distance = INFINITY, value = x;
    for (const auto &curve : m_curves)
        for (double energy : curve.x)
            if (std::isfinite(energy) && std::abs(energy - x) < distance) {
                value = energy;
                distance = std::abs(energy - x);
            }
    return value;
}

void SpectrumPlot::drawGuide(QPainter &p, const QRectF &a, bool detail) {
    if (m_drag == Drag::Pan)
        return;
    p.save();
    p.setClipRect(a);
    if (m_drag == Drag::Zoom || m_drag == Drag::Window) {
        QRectF selection = QRectF(m_origin, m_cursor).normalized();
        if (detail != m_dragDetail || m_drag == Drag::Window || selection.height() < 6) {
            selection.setTop(a.top());
            selection.setBottom(a.bottom());
        }
        const QColor ink(m_drag == Drag::Window ? "#007e70" : "#166ab7");
        p.setPen(QPen(ink, 1.3, Qt::DashLine));
        p.setBrush(QColor(ink.red(), ink.green(), ink.blue(), 38));
        p.drawRect(selection);
    } else if (panelArea(false).contains(m_cursor) || (m_split && panelArea(true).contains(m_cursor))) {
        const auto point = m_snapCurve >= 0 ? m_snap : m_cursor;
        p.setPen(QPen(QColor(55, 103, 150, 165), 1, Qt::DashLine));
        p.drawLine(QPointF(point.x(), a.top()), QPointF(point.x(), a.bottom()));
        if (!m_windowField && a.contains(point))
            p.drawLine(QPointF(a.left(), point.y()), QPointF(a.right(), point.y()));
    } else if (m_xPeer && m_xPeer->m_hasData && m_xPeer->m_xLabel == m_xLabel &&
               m_xPeer->m_drag != Drag::Pan &&
               (m_xPeer->panelArea(false).contains(m_xPeer->m_cursor) ||
                (m_xPeer->m_split && m_xPeer->panelArea(true).contains(m_xPeer->m_cursor)))) {
        const auto energy =
            m_xPeer->dataAt(m_xPeer->m_snapCurve >= 0 ? m_xPeer->m_snap : m_xPeer->m_cursor).x();
        const auto x = a.left() + (energy - m_view.left()) * a.width() / m_view.width();
        p.setPen(QPen(QColor("#166ab7"), 1.2, Qt::DashLine));
        p.drawLine(QPointF(x, a.top()), QPointF(x, a.bottom()));
    }
    p.restore();
}
QString SpectrumPlot::plotTitle() const {
    if (!m_windowField)
        return m_title;
    if (m_drag != Drag::Window)
        return tr("%1 · 拖动框选，Ctrl 追加，Esc 取消").arg(m_windowCaption);
    double lo = nearestEnergy(dataAt(m_origin).x()), hi = nearestEnergy(dataAt(m_cursor).x());
    if (hi < lo)
        std::swap(lo, hi);
    return tr("%1    %2 至 %3 eV")
        .arg(m_windowCaption, QString::number(lo, 'g', 10), QString::number(hi, 'g', 10));
}

void SpectrumPlot::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_style == Style::Spectroscopy) {
        paintSpectrum(p);
        return;
    }
    auto a = area();
    auto f = UiTheme::font(9);
    p.setFont(f);
    p.setPen(m_windowField ? QColor("#006e64") : QColor(Qt::black));
    const auto title = plotTitle();
    p.drawText(QRectF(5, 6, width() - 10, 24), Qt::AlignCenter,
               p.fontMetrics().elidedText(title, Qt::ElideMiddle, width() - 12));
    p.setPen(Qt::black);
    if (!m_hasData) {
        if (!m_curves.isEmpty())
            p.drawText(a, Qt::AlignCenter, tr("所选晶体没有有效曲线"));
        return;
    }
    auto point = [&](double x, double y) {
        return QPointF(a.left() + (x - m_view.left()) / m_view.width() * a.width(),
                       a.bottom() - (y - m_view.top()) / m_view.height() * a.height());
    };
    int xTicks = std::clamp(int(a.width() / (m_fineGrid ? 55 : 100)), 2, m_fineGrid ? 20 : 10);
    int yTicks = std::clamp(int(a.height() / (m_fineGrid ? 34 : 60)), 2, m_fineGrid ? 20 : 10);
    PlotStyle::axis(p, a, PlotStyle::ticks(m_view.left(), m_view.right(), xTicks), m_view.left(),
                    m_view.right(), true, false, m_grid, m_minorTicks, f.pointSize(), m_fineGrid);
    PlotStyle::axis(p, a, PlotStyle::ticks(m_view.top(), m_view.bottom(), yTicks), m_view.top(),
                    m_view.bottom(), false, false, m_grid, m_minorTicks, f.pointSize(), m_fineGrid);
    p.save();
    p.setClipRect(a);
    for (int k = 0; k < m_curves.size(); ++k) {
        const auto &c = m_curves[k];
        QColor color = c.color.isValid() ? c.color : PlotStyle::curveColor(k);
        QPen pen(color, 1.4, c.dashed ? Qt::DashLine : Qt::SolidLine);
        p.setPen(pen);
        QPainterPath path;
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
            if (begin) {
                path.moveTo(pos);
                begin = false;
            } else
                path.lineTo(pos);
        }
        p.drawPath(path);
    }
    p.restore();
    drawGuide(p, a);
    p.setPen(QPen(Qt::black, 1.0));
    p.drawRect(a);
    p.drawText(QRectF(a.left(), height() - 28, a.width(), 22), Qt::AlignCenter, m_xLabel);
    p.save();
    p.translate(16, a.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-a.height() / 2, -12, a.height(), 24), Qt::AlignCenter, m_yLabel);
    p.restore();
    if (!m_showLegend)
        return;
    int visible = std::min(6, int(m_curves.size()));
    for (int k = 0; k < visible; ++k) {
        const auto &c = m_curves[k];
        QColor color = c.color.isValid() ? c.color : PlotStyle::curveColor(k);
        double x = a.left() + (k % 2) * a.width() / 2;
        double y = 39 + (k / 2) * 19;
        p.setPen(QPen(color, 1.5, c.dashed ? Qt::DashLine : Qt::SolidLine));
        if (c.draw == SpectrumCurve::Draw::Circles)
            p.drawEllipse(QPointF(x + 12, y), 3.5, 3.5);
        else
            p.drawLine(QPointF(x, y), QPointF(x + 23, y));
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
    const bool detail = m_split && panelArea(true).contains(e->position());
    const auto a = panelArea(detail);
    if (!m_hasData || m_drag != Drag::None || !a.contains(e->position()) || !e->angleDelta().y()) {
        e->ignore();
        return;
    }
    const auto view = panelView(detail);
    const auto extent = detail ? m_detailExtent : m_extent;
    const auto anchor = dataAt(e->position(), detail);
    const double factor = e->angleDelta().y() > 0 ? .8 : 1.25;
    const QRectF next(anchor + (view.topLeft() - anchor) * factor, view.size() * factor);
    if (next.width() > extent.width() * 1e-8 && next.height() > extent.height() * 1e-8 &&
        next.width() < extent.width() * 1e4 && next.height() < extent.height() * 1e4)
        setPanelView(next, detail);
    e->accept();
}
void SpectrumPlot::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton)
        resetView();
}
void SpectrumPlot::mousePressEvent(QMouseEvent *e) {
    const bool detail = m_split && panelArea(true).contains(e->position());
    if (!m_hasData || !panelArea(detail).contains(e->position()) ||
        (e->button() != Qt::LeftButton && e->button() != Qt::MiddleButton)) {
        QWidget::mousePressEvent(e);
        return;
    }
    m_origin = m_cursor = e->position();
    m_snapCurve = -1;
    m_dragDetail = detail;
    m_beforeDrag = panelView(detail);
    m_drag = e->button() == Qt::MiddleButton || e->modifiers().testFlag(Qt::ShiftModifier) ? Drag::Pan
             : m_windowField                                                               ? Drag::Window
                                                                                           : Drag::Zoom;
    setCursor(m_drag == Drag::Pan ? Qt::ClosedHandCursor : Qt::CrossCursor);
    QToolTip::hideText();
    e->accept();
    update();
}

void SpectrumPlot::mouseReleaseEvent(QMouseEvent *e) {
    if (m_drag == Drag::None) {
        QWidget::mouseReleaseEvent(e);
        return;
    }
    const auto mode = m_drag;
    m_drag = Drag::None;
    const auto a = panelArea(m_dragDetail);
    const QPointF end(std::clamp(e->position().x(), a.left(), a.right()),
                      std::clamp(e->position().y(), a.top(), a.bottom()));
    m_cursor = end;
    setCursor(Qt::CrossCursor);
    e->accept();
    update();
    if (mode == Drag::Pan || std::abs(end.x() - m_origin.x()) < 5)
        return;
    auto box = QRectF(dataAt(m_origin, m_dragDetail), dataAt(end, m_dragDetail)).normalized();
    if (mode == Drag::Window) {
        if (!m_windowField || !m_windowField->isEnabled() || m_windowField->isReadOnly()) {
            cancelInteraction();
            return;
        }
        const double lo = nearestEnergy(box.left()), hi = nearestEnergy(box.right());
        if (!(hi > lo))
            return;
        auto field = m_windowField;
        const bool append =
            e->modifiers().testFlag(Qt::ControlModifier) && !field->text().trimmed().isEmpty();
        const QString text = QString::number(lo, 'g', 14) + ":" + QString::number(hi, 'g', 14);
        cancelInteraction();
        field->setFocus(Qt::OtherFocusReason);
        // Replace as one edit, including when appending. Adjacent inserts would
        // otherwise be coalesced by QLineEdit into a single multi-pick undo.
        const QString updated = append ? field->text() + "," + text : text;
        field->selectAll();
        field->insert(updated);
        return;
    }
    if (std::abs(end.y() - m_origin.y()) < 6) {
        box.setRect(box.x(), m_beforeDrag.y(), box.width(), m_beforeDrag.height());
    }
    const auto extent = m_dragDetail ? m_detailExtent : m_extent;
    if (box.width() > extent.width() * 1e-8 && box.height() > extent.height() * 1e-8)
        setPanelView(box, m_dragDetail);
}

void SpectrumPlot::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape && (m_windowField || m_drag != Drag::None)) {
        if (m_drag == Drag::Pan)
            setPanelView(m_beforeDrag, m_dragDetail);
        cancelInteraction();
        e->accept();
    } else if (e->key() == Qt::Key_Escape && m_solo >= 0) {
        selectCurve(-1);
        e->accept();
    } else if (e->key() == Qt::Key_Home)
        resetView();
    else
        QWidget::keyPressEvent(e);
}

void SpectrumPlot::hideEvent(QHideEvent *e) {
    cancelInteraction();
    m_layer = {};
    emit cursorChanged({});
    QWidget::hideEvent(e);
}

void SpectrumPlot::leaveEvent(QEvent *e) {
    if (m_drag == Drag::None) {
        m_cursor = {-1, -1};
        m_snapCurve = -1;
        if (m_xPeer)
            m_xPeer->update();
        emit cursorChanged({});
        update();
    }
    QWidget::leaveEvent(e);
}

void SpectrumPlot::mouseMoveEvent(QMouseEvent *e) {
    const bool detail =
        m_drag != Drag::None ? m_dragDetail : m_split && panelArea(true).contains(e->position());
    const auto a = panelArea(detail);
    m_cursor = e->position();
    m_snapCurve = -1;
    if (m_drag == Drag::Pan) {
        const auto delta = m_cursor - m_origin;
        setPanelView(m_beforeDrag.translated(-delta.x() * m_beforeDrag.width() / a.width(),
                                             delta.y() * m_beforeDrag.height() / a.height()),
                     detail);
        return;
    }
    if (m_drag != Drag::None)
        m_cursor = {std::clamp(m_cursor.x(), a.left(), a.right()),
                    std::clamp(m_cursor.y(), a.top(), a.bottom())};
    if (m_xPeer)
        m_xPeer->update();
    if (m_hasData && a.contains(m_cursor)) {
        setCursor(Qt::CrossCursor);
        const auto text = cursorText(detail);
        if (isSignalConnected(QMetaMethod::fromSignal(&SpectrumPlot::cursorChanged)))
            emit cursorChanged(text);
        else if (m_drag == Drag::None)
            QToolTip::showText(e->globalPosition().toPoint(), text, this);
    } else {
        emit cursorChanged({});
        QToolTip::hideText();
        unsetCursor();
    }
    update();
}

void SpectrumPlot::contextMenuEvent(QContextMenuEvent *e) {
    QMenu menu(this);
    menu.addAction(tr("复位坐标范围"), this, &SpectrumPlot::resetView);
    if (m_style == Style::Spectroscopy && m_hasData) {
        menu.addAction(tr("按当前能区适配纵轴"), this, [this] { fitVerticalRanges(true); })
            ->setObjectName("SpectrumFitY");
        if (m_solo >= 0)
            menu.addAction(tr("显示全部曲线"), this, [this] { selectCurve(-1); });
        if (canSplit()) {
            auto *split = menu.addAction(tr("扣后谱单独显示"));
            split->setCheckable(true);
            split->setChecked(m_split);
            connect(split, &QAction::toggled, this, [this](bool checked) {
                m_preferSplit = checked;
                updatePanels();
            });
        }
        if (std::any_of(m_curves.cbegin(), m_curves.cend(),
                        [](const auto &curve) { return curve.draw == SpectrumCurve::Draw::Samples; })) {
            auto *marks = menu.addMenu(tr("折线采样标记"));
            auto *group = new QActionGroup(marks);
            const auto option = [&](const QString &name, const QString &text, Markers mode) {
                auto *action = marks->addAction(text);
                action->setObjectName(name);
                action->setCheckable(true);
                action->setChecked(m_markers == mode);
                group->addAction(action);
                connect(action, &QAction::triggered, this, [this, mode] {
                    m_markers = mode;
                    layoutPlotControls();
                    invalidateLayer();
                });
            };
            option("SpectrumMarkersAuto", tr("随点距自动显示"), Markers::Auto);
            option("SpectrumMarkersAll", tr("显示全部标记"), Markers::All);
            option("SpectrumMarkersNone", tr("仅显示折线"), Markers::None);
        }
        menu.addSeparator();
    }
    auto *legend = menu.addAction(tr("显示图例"));
    legend->setCheckable(true);
    legend->setChecked(m_showLegend);
    connect(legend, &QAction::toggled, this, [this](bool visible) {
        m_showLegend = visible;
        if (!visible && m_solo >= 0)
            selectCurve(-1);
        layoutPlotControls();
        invalidateLayer();
    });
    auto grid = menu.addAction(tr("主刻度网格"));
    grid->setCheckable(true);
    grid->setChecked(m_grid);
    connect(grid, &QAction::toggled, this, [this](bool v) {
        m_grid = v;
        invalidateLayer();
    });
    auto minor = menu.addAction(tr("次刻度"));
    minor->setCheckable(true);
    minor->setChecked(m_minorTicks);
    connect(minor, &QAction::toggled, this, [this](bool v) {
        m_minorTicks = v;
        invalidateLayer();
    });
    if (m_style == Style::Spectroscopy && m_hasData) {
        menu.addSeparator();
        menu.addAction(WorkflowUi::icon("image"), tr("复制高清谱图"), this, &SpectrumPlot::copyFigure)
            ->setObjectName("SpectrumCopyFigure");
        menu.addAction(tr("导出谱图为 PNG…"), this, [this] { saveFigure(false); })
            ->setObjectName("SpectrumSavePng");
        menu.addAction(tr("导出矢量谱图为 PDF…"), this, [this] { saveFigure(true); })
            ->setObjectName("SpectrumSavePdf");
    }
    menu.exec(e->globalPos());
}
