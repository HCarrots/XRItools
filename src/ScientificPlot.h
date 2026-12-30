#pragma once
#include "CrystalRoi.h"
#include "HdfFile.h"
#include "ScanEnergy.h"
#include <QImage>
#include <QRectF>
#include <QSet>
#include <QWidget>
#include <optional>

class ScientificPlot : public QWidget {
    Q_OBJECT
  public:
    explicit ScientificPlot(QWidget *parent = nullptr);
    void setData(const DataSlice &data, const QString &title = {});
    void setLogarithmic(bool enabled);
    void setPalette(int palette);
    enum class CurveStyle { Auto, Line, Points };
    void setCurveStyle(CurveStyle style);
    void setEnergyReport(const ScanEnergy::Report &report);
    bool drawsPoints() const;
    void setColorScaleLocked(bool locked);
    QPair<double, double> colorRange() const;
    void setAspectLocked(bool locked);
    void setImageGrid(bool enabled) {
        m_imageGrid = enabled;
        update();
    }
    void resetView();
    void setNavigationEnabled(bool enabled);
    QRectF viewBounds() const { return m_view; }
    QPoint highlightedSample() const { return m_highlight; }
    void highlightSample(const QPoint &sample);
    void setRoiSelectionEnabled(bool enabled);
    void setRoiOverlays(const QVector<CrystalRoi> &rois, const QString &selected);
    void setRoiEditorOverlays(const QVector<CrystalRoi> &rois, const QSet<QString> &selected,
                              const QSet<QString> &guides);
    const QImage &displayImage() const { return m_image; }
    void setProfilePosition(const QPoint &position);
    void setProfilePickingEnabled(bool enabled) {
        m_profilePicking = enabled;
        if (!enabled) {
            m_profileDrag = ProfileDrag::None;
            unsetCursor();
        }
    }
    void setPickAnywhere(bool enabled) {
        m_pickAnywhere = enabled;
    }
    QPoint profilePosition() const {
        return m_profilePosition;
    }
    void setAxisLabels(const QString &x, const QString &y);
    void setImageCoordinates(double xFirst, double xStep, double yFirst, double yStep);
    const DataSlice &data() const {
        return m_data;
    }
  signals:
    void cursorChanged(const QString &text);
    void rectangleSelected(const QRect &rect);
    void profilePointPicked(const QPoint &position);
    void samplePicked(const QPoint &sample);
    void roiClicked(const QString &label, bool toggle = false);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  private:
    void draw(QPainter &painter, const QRectF &bounds, bool interaction);
    void rebuildImage();
    QRectF plotRect(const QRectF &bounds) const;
    QPointF toData(const QPointF &point) const;
    QPoint sampleAt(const QPointF &point) const;
    QString overlayAt(const QPoint &pixel) const;
    void pickOverlay(const QPointF &position, bool toggle = false);
    QColor color(double fraction) const;
    enum class ProfileDrag { None, X, Y, Both };
    ProfileDrag profileHit(const QPointF &point) const;
    void moveProfile(const QPointF &point);
    ProfileDrag m_profileDrag = ProfileDrag::None;
    DataSlice m_data;
    QString m_title;
    QImage m_image;
    bool m_log = false, m_aspect = true;
    bool m_curveGrid = true, m_imageGrid = false, m_minorTicks = true;
    int m_palette = 0;
    CurveStyle m_curveStyle = CurveStyle::Line;
    ScanEnergy::Report m_energy;
    std::optional<QPair<double, double>> m_lockedScale;
    QRectF m_view;
    enum class Navigation { Idle, Zoom, Pan };
    Navigation m_navigation = Navigation::Idle;
    bool m_navigationEnabled = false;
    bool m_forceZoom = false;
    QPointF m_navigationStart;
    QRectF m_initialView;
    QPointF m_hover{-1, -1};
    QPoint m_highlight{-1, -1};
    QVector<CrystalRoi> m_rois;
    QSet<QString> m_selectedRois, m_guides;
    bool m_roiEnabled = false, m_dragging = false;
    QPointF m_dragStart, m_dragEnd, m_screenStart;
    QPoint m_profilePosition{-1, -1};
    bool m_profilePicking = false, m_pickAnywhere = false;
    QString m_xLabel, m_yLabel;
    bool m_physicalAxes = false;
    double m_xOrigin = 0, m_yOrigin = 0, m_xStep = 1, m_yStep = 1;
};
