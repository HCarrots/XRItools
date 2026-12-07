#pragma once

#include "CompareProject.h"
#include "SpectrumFile.h"

#include <QHash>
#include <QWidget>

namespace compare {
struct PreparedSeries {
    SpectrumSeries style;
    QVector<double> energy;
    QVector<double> raw;
    NormalizedSpectrum normalized;
    SeriesNormalization effective;
    QVector<double> plotted;
    QString error;
    QStringList warnings;
};

QVector<PreparedSeries> prepare(const EnergyGroup &group, const QHash<QString, SpectrumFile> &files);

class RootCanvas : public QWidget {
public:
    explicit RootCanvas(QWidget *parent = nullptr);
    void setData(const EnergyGroup &group, QVector<PreparedSeries> curves);
    void setAxisLabels(const QString &x, const QString &y);
    const QVector<PreparedSeries> &curves() const { return curves_; }
    void paintFigure(QPainter &painter, QSizeF size) const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct View {
        Range x{0, 1};
        Range y{0, 1};
    };

    QRectF plotRect(QSizeF size) const;
    View automaticView() const;
    QPointF toData(QPointF position) const;

    EnergyGroup group_;
    QVector<PreparedSeries> curves_;
    std::optional<View> zoom_;
    View home_;
    std::optional<QPointF> cursor_;
    std::optional<QPointF> dragStart_;
    View dragView_;
    QString xLabel_;
    QString yLabel_;
};
} // namespace compare
