#pragma once

#include "CompareProject.h"
#include "SpectrumFile.h"

#include <QHash>
#include <QWidget>

namespace compare {
struct PreparedSeries {
    SpectrumSeries style;
    QString figureLabel;
    QVector<double> energy;
    QVector<double> raw;
    QVector<double> originalEnergy, smoothed;
    NormalizedSpectrum normalized;
    SeriesNormalization effective;
    QVector<double> compared; // Ratio or difference before display scaling, also for hidden series.
    QVector<double> plotted;
    QVector<double> originalPoints; // Original intensities on the smoothed curve's display scale.
    std::optional<Range> fitInterval; // Only the fit inspector draws extrapolations.
    QString error;
    QStringList warnings;
};

QString referenceLabel(const EnergyGroup &group);
bool validFigureText(const QString &text);
QString automaticFigureTitle(const EnergyGroup &group);
QString figureTitle(const EnergyGroup &group);
QString figureLegend(const EnergyGroup &group, qsizetype index);
QString overviewCaption(const EnergyGroup &group);
QVector<PreparedSeries> prepare(const EnergyGroup &group, const QHash<QString, SpectrumFile> &files);

class RootCanvas : public QWidget {
    Q_OBJECT
public:
    enum Band { Window, PreEdge, PostEdge, Baseline, BandCount };
    static Range bandRange(const EnergyGroup &group, Band band);
    static QColor bandColor(Band band);
    struct View {
        Range x{0, 1};
        Range y{0, 1};
    };

    explicit RootCanvas(QWidget *parent = nullptr);
    void setData(const EnergyGroup &group, QVector<PreparedSeries> curves);
    void setEdgePreview(const PreparedSeries &spectrum, const QString &title);
    const QVector<PreparedSeries> &curves() const { return curves_; }
    void paintFigure(QPainter &painter, QSizeF size) const;
    bool legendFits(QSizeF size) const;
    bool titleFits(QSizeF size) const;
    void paintOverview(QPainter &painter, QSizeF size) const;
    void setView(std::optional<View> view);
    std::optional<View> view() const { return zoom_; }
    void lockView();
    void setEditing(bool enabled);
    void setSelection(const QStringList &ids);

signals:
    void seriesClicked(const QString &id, Qt::KeyboardModifiers modifiers);
    void cursorMoved(const QString &readout);
    void viewChanged();
    void resetRequested();
    void bandPreview(Band band, Range value);
    void bandCommitted(Band band, Range value);
    void bandEditRequested(Band band, QPoint position);
    void bandStepped(Band band, double step);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Layout {
        QRectF plot, legend;
        QFont titleFont;
        QStringList titleLines;
        bool titleComplete = true;
        double titleLineHeight = 0;
        int rows = 0, columns = 1;
        double rowHeight = 0;
        bool inside = false;
    };
    Layout plotLayout(QSizeF size, bool withCaption) const;
    QRectF plotRect(QSizeF size) const;
    View automaticView() const;
    QPointF toData(QPointF position) const;
    QPointF toScreen(double energy, double intensity) const;
    void paintPlot(QPainter &painter, QSizeF size, bool interactive, bool overview = false) const;
    const PreparedSeries *hitSeries(QPointF point) const;
    int hitBand(QPointF point) const;
    void positionBands();
    double screenEnergy(double x, const View &view) const;

    EnergyGroup group_;
    QString title_;
    double legendWidth_ = 0;
    int legendCount_ = 0;
    QVector<PreparedSeries> curves_;
    std::optional<View> zoom_;
    View home_;
    std::optional<QPointF> dragStart_;
    View dragView_;
    struct BandDrag {
        int band;
        int edge;
        Range initial;
        Range current;
    };
    std::optional<BandDrag> bandDrag_;
    QWidget *bands_[BandCount]{};
    bool editing_ = false, moved_ = false;
    QStringList selected_;
    mutable QVector<QPair<QRectF, QString>> legendHits_;
};
} // namespace compare
