#pragma once
#include "AirImageData.h"
#include <QWidget>
#include <array>

class AirImageView final : public QWidget {
    Q_OBJECT
  public:
    explicit AirImageView(QWidget *parent = nullptr);
    enum Mode { Compare, Raw, Background, Signed, Enhanced, Mask };
    void setFrame(AirImagePtr frame);
    void setMode(int mode);
    void setEnhanced(bool enabled);
    void setMarkers(bool enabled);
    void resetView();
    static QString methodName(AirImage::Method method);
    static QImage report(const QList<AirImagePtr> &scans);

  signals:
    void inspected(const QString &values);

  protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

  private:
    QRectF sourceRect() const;
    QPointF imagePoint(QPointF point) const;
    void constrain();
    AirImagePtr m_frame;
    QSize m_grid;
    QString m_detector;
    int m_mode = Compare;
    bool m_enhanced = true, m_markers = false, m_moving = false;
    double m_zoom = 1.;
    QPointF m_center, m_anchor, m_press;
    QPoint m_pixel{-1, -1};
    std::array<QImage, 6> m_images;
    std::array<QRectF, 3> m_boxes;
    std::array<std::array<double, 3>, 6> m_scales{};
};
