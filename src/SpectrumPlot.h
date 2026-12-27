#pragma once
#include <QColor>
#include <QPixmap>
#include <QPointer>
#include <QRectF>
#include <QVector>
#include <QWidget>

class QLineEdit;
class QAction;
class QToolButton;
class QLabel;
class QIODevice;
class QPicture;

struct SpectrumCurve {
    enum class Draw { Samples, Line, Circles };
    // Presentation metadata only. Curves keep their native grid and measurement units.
    enum class Role { Series, Original, Input, Fit, Component, Background, Corrected, Smoothed, Total, Flag };
    QString name;
    QVector<double> x, y;
    QColor color;
    bool dashed = false;
    Draw draw = Draw::Samples;
    Role role = Role::Series;
    int series = -1;
};
// Energy coordinates are explicit: irregular and descending scans retain their physical axes.
class SpectrumPlot : public QWidget {
    Q_OBJECT
  public:
    enum class Style { Standard, Spectroscopy };
    explicit SpectrumPlot(QWidget *parent = nullptr, Style style = Style::Standard);
    void setFineGrid(bool enabled) {
        m_fineGrid = enabled;
        invalidateLayer();
    }
    void setCurves(const QVector<SpectrumCurve> &, const QString &title,
                   const QString &xLabel = "Energy (keV)", const QString &yLabel = "Intensity (a.u.)");
    const QVector<SpectrumCurve> &curves() const {
        return m_curves;
    }
    void bindEnergyWindow(QLineEdit *field, const QString &caption);
    void resetView();
    void setIsolatedCurve(int index) {
        if (m_solo != index)
            selectCurve(index);
    }
    void setXLocked(bool locked) {
        m_lockX = locked;
    }
    void linkXAxis(SpectrumPlot *peer);
    QRectF viewBounds() const {
        return m_view;
    }
    bool hasDetailPanel() const {
        return m_split;
    }
    QRectF detailBounds() const {
        return m_split ? panelView(true) : QRectF{};
    }
    bool hasData() const {
        return m_hasData;
    }
    QImage figureImage() const;
    bool writeFigurePdf(QIODevice &output) const;

  signals:
    void isolatedCurveChanged(int index);
    void cursorChanged(const QString &text);
    void dataAvailabilityChanged(bool available);

  protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void leaveEvent(QEvent *) override;
    void hideEvent(QHideEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  private:
    QRectF area() const;
    QRectF panelArea(bool detail) const;
    QRectF panelView(bool detail) const;
    void setPanelView(const QRectF &, bool detail);
    QPointF dataAt(const QPointF &point, bool detail = false) const;
    double nearestEnergy(double x) const;
    void cancelInteraction();
    void syncXAxis();
    QString plotTitle() const;
    void drawGuide(QPainter &p, const QRectF &plotArea, bool detail = false);
    void invalidateLayer();
    void createPlotControls();
    void layoutPlotControls();
    void changeLegendPage(int delta);
    void selectCurve(int index);
    bool inDetail(int index) const;
    bool curveVisible(int index) const;
    bool canSplit() const;
    void updatePanels();
    void fitVerticalRanges(bool visibleEnergy);
    void paintSpectrum(QPainter &);
    void drawSpectrumPanel(QPainter &, bool detail, const QRectF &, int canvasWidth, bool interactive) const;
    void drawKey(QPainter &, const SpectrumCurve &, int index) const;
    QIcon keyIcon(int index) const;
    QPicture figure() const;
    void saveFigure(bool pdf);
    void copyFigure();
    QString cursorText(bool detail);
    enum class Markers { Auto, All, None };
    Markers m_markers = Markers::Auto;
    QVector<QToolButton *> m_entries;
    QToolButton *m_toggleSplit = nullptr, *m_all = nullptr, *m_prev = nullptr, *m_next = nullptr;
    QLabel *m_pages = nullptr;
    int m_page = 0, m_legendBreak = 0, m_solo = -1, m_highlight = -1;
    bool m_preferSplit = true, m_split = false, m_detailAvailable = false, m_dragDetail = false;
    QRectF m_detailExtent, m_detailView;
    QPixmap m_layer;
    QPointF m_snap;
    int m_snapCurve = -1;
    enum class Drag { None, Pan, Zoom, Window };
    Drag m_drag = Drag::None;
    QPointF m_origin, m_cursor{-1, -1};
    QRectF m_beforeDrag;
    QPointer<QAction> m_pickAction;
    QPointer<QLineEdit> m_windowField;
    QPointer<SpectrumPlot> m_xPeer;
    QString m_windowCaption;
    bool m_lockX = false;
    QVector<SpectrumCurve> m_curves;
    QString m_title, m_xLabel, m_yLabel;
    QRectF m_extent, m_view;
    QVector<bool> m_valid;
    bool m_grid = true, m_minorTicks = true, m_hasData = false, m_showLegend = true;
    bool m_fineGrid = false;
    Style m_style;
};
