#pragma once
#include "PlotUi.h"
#include <QColor>
#include <QRectF>
#include <QVector>
#include <QWidget>

struct SpectrumCurve {
    enum class Draw { Samples, Line, Circles, LegendOnly };
    QString name;
    QVector<double> x, y;
    QColor color;
    bool dashed = false;
    Draw draw = Draw::Samples;
};
// Energy coordinates are explicit: irregular and descending scans retain their physical axes.
class SpectrumPlot : public QWidget {
    Q_OBJECT
  public:
    enum class Style { Standard, Spectroscopy };
    explicit SpectrumPlot(QWidget *parent = nullptr, Style style = Style::Standard);
    void setFineGrid(bool enabled) {
        m_fineGrid = enabled;
        update();
    }
    void setCurves(const QVector<SpectrumCurve> &, const QString &title,
                   const QString &xLabel = "Energy (keV)", const QString &yLabel = "Intensity (a.u.)",
                   double signedLogYScale = 0.);
    bool usesSignedLogY() const { return m_signedLogYScale > 0.; }
    const QVector<SpectrumCurve> &curves() const {
        return m_curves;
    }

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  private:
    QRectF area() const;
    QVector<SpectrumCurve> m_curves;
    QString m_title, m_xLabel, m_yLabel;
    QRectF m_extent, m_view;
    PlotUi::ZoomBox m_zoomBox;
    bool m_grid = true, m_minorTicks = true, m_hasData = false;
    bool m_fineGrid = false;
    double m_signedLogYScale = 0.;
    Style m_style;
};
