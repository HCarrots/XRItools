#pragma once
#include "Isosurface.h"
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QLineF>
#include <QWidget>
#include <functional>
#include <optional>
#include <utility>

class QCheckBox;
class QDoubleSpinBox;
class QPainter;

class BondFigures : public QWidget {
    Q_OBJECT
  public:
    explicit BondFigures(QWidget *parent = nullptr);
    void setMontage(const QVector<QVector<double>> &axes, const QVector<double> &field,
                    const QVector<int> &zIndices, double minimum, double maximum, bool signedContrast,
                    const QString &scaleLabel);
    enum class SpectralStyle { Surface, Waterfall };
    void setSpectralSection(SpectralStyle style, const QVector<double> &energy, const QVector<double> &x,
                            const QVector<QVector<double>> &rows, const QString &energyLabel,
                            const QString &intensityLabel, const QString &sectionLabel,
                            std::optional<std::pair<double, double>> depthRange,
                            const QVector<bool> &filledRows = {}, const QString &fillLabel = {});
    bool hasWaterfallFill() const { return m_filledRows.contains(true); }
    void setWaterfallView();
    void setMesh(const QVector<QVector<double>> &axes, const QVector<SurfaceTriangle> &first,
                 const QVector<SurfaceTriangle> &second, const QString &caption,
                 const std::array<QColor, 2> &colors = {});
    QWidget *createMeshControls(const QString &prefix);
    void setMeshDepthAxis(const QVector<double> &axis);
    void setMeshDepthRange(double from, double to);
    bool hasMesh() const;
    using SurfaceLayers = std::array<QVector<SurfaceTriangle>, 2>;
    const SurfaceLayers &surfaces() const { return m_mesh; }
    QJsonObject projectView() const;
    void restoreProjectView(const QJsonObject &, const QVector<QVector<double>> &axes = {},
                            const SurfaceLayers &layers = {});
    void setDepthAxisLabel(const QString &label) {
        m_depthAxisLabel = label;
        update();
    }
    void setDepthProfile(const QVector<double> &relativeSensitivity, int index, double lowThreshold);
    // Capture the mesh and view so frames can be rendered on a worker thread.
    std::function<QImage(double)> rotationFrames(const QSize &size) const;
    static QColor fieldColor(double fraction, bool signedContrast);

  signals:
    void depthSelected(int index);
    void meshViewChanged();
    void meshAxesVisibleChanged(bool visible);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;

  private:
    enum class Kind { Montage, Spectral, Mesh };
    void drawMontage(QPainter &);
    void drawSpectralSection(QPainter &);
    void drawMesh(QPainter &);
    void refreshMeshView();
    void resetMeshDepthRange();
    Kind m_kind = Kind::Montage;
    SpectralStyle m_spectralStyle = SpectralStyle::Surface;
    std::optional<std::pair<double, double>> m_spectralDepthRange;
    QVector<bool> m_filledRows;
    QString m_fillLabel;
    QVector<QVector<double>> m_axes, m_rows;
    QVector<double> m_field;
    QVector<int> m_z;
    std::array<QVector<SurfaceTriangle>, 2> m_mesh, m_visibleMesh;
    QVector<double> m_meshDepths;
    std::optional<std::pair<double, double>> m_meshCrop;
    QVector3D m_visibleMeshMin, m_visibleMeshMax;
    QDoubleSpinBox *m_meshFrom = nullptr, *m_meshTo = nullptr;
    QWidget *m_meshDepthControls = nullptr;
    bool m_meshAxesVisible = true;
    QCheckBox *m_meshAxes = nullptr;
    std::array<QColor, 2> m_meshColors;
    double m_min = 0, m_max = 1, m_yaw = -.7, m_pitch = .46, m_zoom = 1.;
    bool m_signed = false;
    QString m_label, m_caption, m_sectionLabel;
    QString m_depthAxisLabel = QStringLiteral("X (mm)");
    QPointF m_lastMouse;
    QVector<double> m_depthProfile;
    int m_depthIndex = -1;
    double m_lowThreshold = 0;
    QLineF m_xAxisOnScreen;
    QPointF m_pressPosition;
    bool m_dragged = false;
    std::function<QVector3D(const QVector3D &)> m_depthProjector;
    QRectF depthPlotRect() const;
};
