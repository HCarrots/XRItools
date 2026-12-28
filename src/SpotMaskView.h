#pragma once
#include <QApplication>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QRubberBand>
#include <QWheelEvent>
#include <cmath>
#include <functional>

class SpotMaskView final : public QGraphicsView {
  public:
    explicit SpotMaskView(QGraphicsScene *scene) : QGraphicsView(scene) {
        setDragMode(ScrollHandDrag);
        setTransformationAnchor(AnchorUnderMouse);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
    std::function<void(const QPoint &, QGraphicsItem *)> pick;
    std::function<void(const QRect &)> boxDrawn;
    std::function<void()> zoomChanged;

    void setBoxMode(bool enabled) {
        boxMode = enabled;
        if (band)
            band->hide();
        setDragMode(enabled ? NoDrag : ScrollHandDrag);
        if (enabled)
            viewport()->setCursor(Qt::CrossCursor);
        else
            viewport()->setCursor(Qt::OpenHandCursor);
    }

    void resetZoom(QRectF area = {}) {
        fit = true;
        focusArea = area.isEmpty() ? sceneRect() : area;
        fitInView(focusArea, Qt::KeepAspectRatio);
        if (zoomChanged)
            zoomChanged();
    }

  protected:
    void resizeEvent(QResizeEvent *event) override {
        QGraphicsView::resizeEvent(event);
        if (fit)
            resetZoom(focusArea);
    }
    void wheelEvent(QWheelEvent *event) override {
        if (!event->angleDelta().y())
            return;
        fit = false;
        const double factor = event->angleDelta().y() > 0 ? 1.25 : .8;
        const double zoom = transform().m11() * factor;
        if (zoom >= .05 && zoom <= 64.) {
            scale(factor, factor);
            if (zoomChanged)
                zoomChanged();
        }
        event->accept();
    }
    void mousePressEvent(QMouseEvent *event) override {
        press = event->position();
        if (boxMode && event->button() == Qt::LeftButton) {
            if (sceneRect().contains(mapToScene(press.toPoint()))) {
                if (!band)
                    band = new QRubberBand(QRubberBand::Rectangle, viewport());
                band->setGeometry(QRect(press.toPoint(), QSize(1, 1)));
                band->show();
            }
            event->accept();
            return;
        }
        QGraphicsView::mousePressEvent(event);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        if (boxMode && band && band->isVisible()) {
            band->setGeometry(QRect(press.toPoint(), event->position().toPoint()).normalized());
            event->accept();
            return;
        }
        QGraphicsView::mouseMoveEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (boxMode && event->button() == Qt::LeftButton) {
            if (band && band->isVisible()) {
                band->hide();
                const auto pixelAt = [this](QPointF point) {
                    const auto scenePoint = mapToScene(point.toPoint());
                    return QPoint(int(std::floor(scenePoint.x())), int(std::floor(scenePoint.y())));
                };
                const auto a = pixelAt(press), b = pixelAt(event->position());
                const auto box = QRect(QPoint(qMin(a.x(), b.x()), qMin(a.y(), b.y())),
                                       QPoint(qMax(a.x(), b.x()), qMax(a.y(), b.y()))) &
                                 sceneRect().toRect();
                if (boxDrawn && !box.isEmpty() && (event->position() - press).manhattanLength() >= 3.)
                    boxDrawn(box);
            }
            event->accept();
            return;
        }
        const auto position = mapToScene(event->position().toPoint());
        QGraphicsView::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton &&
            (event->position() - press).manhattanLength() < QApplication::startDragDistance() &&
            sceneRect().contains(position) && pick)
            pick({int(std::floor(position.x())), int(std::floor(position.y()))},
                 itemAt(event->position().toPoint()));
    }

  private:
    QPointF press;
    QRectF focusArea;
    bool fit = true;
    bool boxMode = false;
    QRubberBand *band = nullptr;
};
