#pragma once
#include "QMerge.h"
#include <QImage>
#include <QWidget>
#include <memory>

// Both panels share the same physical q axis and bin selection. The energy
// map samples native coordinates, including irregular loss grids.
class QMergeView : public QWidget {
    Q_OBJECT
  public:
    enum Mode { Coverage, Intensity, Status };
    explicit QMergeView(Mode, QWidget *parent = nullptr);
    void setResult(std::shared_ptr<const QMerge::Result> result);
    void setMode(Mode mode);
    void selectBin(int bin);
    static QColor settingColor(int id);
    static QColor binColor(const QMerge::Bin &);

  signals:
    void picked(int bin);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  private:
    QRectF plotArea() const;
    int binAt(double x) const;
    int energyAt(double y) const;
    void rebuildMap(const QRectF &area);
    std::shared_ptr<const QMerge::Result> m_result;
    QImage m_image;
    Mode m_mode;
    int m_selected = -1, m_peak = 1;
    QVector<int> m_settingIds;
    double m_min = 0., m_max = 1.;
};
