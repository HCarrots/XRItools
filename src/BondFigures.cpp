#include "BondFigures.h"
#include "PlotStyle.h"
#include "WorkflowUi.h"
#include <QMouseEvent>
#include <QPainterPath>
#include <QPolygonF>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <tuple>

namespace {
QColor blend(QColor a, QColor b, double t) {
    return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t, a.greenF() * (1 - t) + b.greenF() * t,
                            a.blueF() * (1 - t) + b.blueF() * t);
}

QColor spectralColor(double fraction) {
    static const std::array<QColor, 6> colors{QColor("#183397"), QColor("#1669c0"), QColor("#00b5ca"),
                                              QColor("#65cc77"), QColor("#ffe443"), QColor("#ed391c")};
    const double at = std::clamp(fraction, 0., 1.) * (colors.size() - 1);
    const auto i = std::min(size_t(at), colors.size() - 2);
    return blend(colors[i], colors[i + 1], at - i);
}
struct MeshProjection {
    QVector3D center;
    QPointF origin;
    double scale, yaw, pitch;

    auto projector() const {
        const double ca = std::cos(yaw), sa = std::sin(yaw);
        const double cp = std::cos(pitch), sp = std::sin(pitch);
        return [view = *this, ca, sa, cp, sp](const QVector3D &point) {
            const auto v = point - view.center;
            const double horizontal = v.x() * ca - v.y() * sa, forward = v.x() * sa + v.y() * ca;
            return QVector3D(float(view.origin.x() + horizontal * view.scale),
                             float(view.origin.y() - (v.z() * cp - forward * sp) * view.scale),
                             float((v.z() * sp + forward * cp) * view.scale));
        };
    }
};

void drawMeshFaces(QPainter &p, const std::array<QVector<SurfaceTriangle>, 2> &meshes,
                   const std::array<QColor, 2> &colors, const MeshProjection &view,
                   const QVector<double> &depths = {}, const QVector<double> &sensitivity = {},
                   double threshold = 0.) {
    const auto project = view.projector();
    struct Face {
        std::array<QVector3D, 3> projected;
        double depth;
        int layer;
        bool lowResponse = false;
    };
    std::vector<Face> faces;
    faces.reserve(meshes[0].size() + meshes[1].size());
    for (int layer = 0; layer < 2; ++layer)
        for (const auto &triangle : meshes[layer]) {
            Face f{{project(triangle[0]), project(triangle[1]), project(triangle[2])}, 0, layer};
            f.depth = f.projected[0].z() + f.projected[1].z() + f.projected[2].z();
            if (threshold > 0 && depths.size() >= 2 && sensitivity.size() == depths.size()) {
                const double x = (triangle[0].x() + triangle[1].x() + triangle[2].x()) / 3.;
                const auto index = std::clamp(
                    qRound((x - depths.first()) / (depths.last() - depths.first()) * (depths.size() - 1)), 0,
                    int(depths.size() - 1));
                f.lowResponse = sensitivity[index] < threshold;
            }
            faces.push_back(f);
        }
    std::sort(faces.begin(), faces.end(), [](const Face &a, const Face &b) { return a.depth < b.depth; });
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);
    const std::array<QColor, 2> dark{colors[0].darker(160), colors[1].darker(160)};
    const std::array<QColor, 2> light{colors[0].lighter(155), colors[1].lighter(155)};
    for (const auto &face : faces) {
        const auto &q = face.projected;
        const auto normal = QVector3D::normal(q[1] - q[0], q[2] - q[0]);
        auto color = blend(dark[face.layer], light[face.layer], std::abs(normal.z()));
        color.setAlpha(colors[face.layer].alpha());
        if (face.lowResponse)
            color.setAlpha(75);
        p.setBrush(color);
        QPointF points[]{q[0].toPointF(), q[1].toPointF(), q[2].toPointF()};
        p.drawPolygon(points, 3);
    }
}

int nearestDepth(const QVector<double> &axis, double depth) {
    const auto upper = std::lower_bound(axis.cbegin(), axis.cend(), depth);
    if (upper == axis.cbegin())
        return 0;
    if (upper == axis.cend())
        return int(axis.size() - 1);
    return int(upper - axis.cbegin()) - (depth - *(upper - 1) <= *upper - depth ? 1 : 0);
}

std::pair<double, double> spectralLimits(const QVector<QVector<double>> &rows) {
    double lo = INFINITY, hi = -INFINITY;
    for (const auto &spectrum : rows)
        for (double value : spectrum)
            if (std::isfinite(value)) {
                lo = std::min(lo, value);
                hi = std::max(hi, value);
            }
    return {lo, hi > lo ? hi : lo + std::max(1e-10, std::abs(lo) * 1e-6)};
}
} // namespace

BondFigures::BondFigures(QWidget *parent) : QWidget(parent) {
    setMinimumSize(390, 300);
}

QColor BondFigures::fieldColor(double fraction, bool signedContrast) {
    const double f = std::clamp(fraction, 0., 1.);
    if (signedContrast)
        return f < .5 ? blend(QColor("#2166ac"), QColor("#f7f7f7"), 2 * f)
                      : blend(QColor("#f7f7f7"), QColor("#b2182b"), 2 * f - 1);
    return f < .5 ? blend(QColor("#440154"), QColor("#21918c"), 2 * f)
                  : blend(QColor("#21918c"), QColor("#fde725"), 2 * f - 1);
}

void BondFigures::setMontage(const QVector<QVector<double>> &axes, const QVector<double> &field,
                             const QVector<int> &zIndices, double minimum, double maximum,
                             bool signedContrast, const QString &scaleLabel) {
    m_kind = Kind::Montage;
    m_axes = axes;
    m_field = field;
    m_z = zIndices;
    m_min = minimum;
    m_max = maximum;
    m_signed = signedContrast;
    m_label = scaleLabel;
    update();
}

void BondFigures::setSpectralSection(SpectralStyle style, const QVector<double> &energy,
                                     const QVector<double> &x, const QVector<QVector<double>> &rows,
                                     const QString &energyLabel, const QString &intensityLabel,
                                     const QString &sectionLabel,
                                     std::optional<std::pair<double, double>> depthRange,
                                     const QVector<bool> &filledRows, const QString &fillLabel) {
    m_kind = Kind::Spectral;
    m_spectralStyle = style;
    m_spectralDepthRange = depthRange;
    m_filledRows = style == SpectralStyle::Waterfall && filledRows.size() == rows.size() ? filledRows : QVector<bool>{};
    m_fillLabel = m_filledRows.isEmpty() ? QString{} : fillLabel;
    m_axes = {energy, x};
    m_rows = rows;
    std::tie(m_min, m_max) = spectralLimits(rows);
    m_label = energyLabel;
    m_caption = intensityLabel;
    m_sectionLabel = sectionLabel;
    setAccessibleDescription(m_fillLabel.isEmpty() ? sectionLabel : sectionLabel + '\n' + m_fillLabel);
    setToolTip(tr("左键拖动旋转，滚轮缩放，双击复位"));
    update();
}

void BondFigures::setWaterfallView() {
    m_yaw = .30;
    m_pitch = .54;
    m_zoom = 1.;
    update();
}

void BondFigures::setMesh(const QVector<QVector<double>> &axes, const QVector<SurfaceTriangle> &first,
                          const QVector<SurfaceTriangle> &second, const QString &caption,
                          const std::array<QColor, 2> &colors) {
    m_kind = Kind::Mesh;
    m_axes = axes;
    m_mesh[0] = first;
    m_mesh[1] = second;
    m_meshColors = colors;
    m_caption = caption;
    refreshMeshView();
}

QWidget *BondFigures::createMeshControls(const QString &prefix) {
    auto *controls = new QWidget;
    auto *form = new QFormLayout(controls);
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(4);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);

    m_meshDepthControls = new QWidget;
    auto *layout = new QVBoxLayout(m_meshDepthControls);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto *range = new QHBoxLayout;
    range->setSpacing(4);
    m_meshFrom = new QDoubleSpinBox;
    m_meshTo = new QDoubleSpinBox;
    m_meshFrom->setObjectName(prefix + "XFrom");
    m_meshTo->setObjectName(prefix + "XTo");
    m_meshFrom->setAccessibleName(tr("X 起点 / mm"));
    m_meshTo->setAccessibleName(tr("X 终点 / mm"));
    for (auto *boundary : {m_meshFrom, m_meshTo}) {
        boundary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        boundary->setKeyboardTracking(false);
        boundary->setToolTip(tr("起止值相同时，显示最接近该位置的一层。"));
        connect(boundary, &QDoubleSpinBox::valueChanged, this, [this, boundary](double value) {
            if (m_meshFrom->value() > m_meshTo->value()) {
                auto *other = boundary == m_meshFrom ? m_meshTo : m_meshFrom;
                const QSignalBlocker block(other);
                other->setValue(value);
            }
            refreshMeshView();
        });
    }
    range->addWidget(m_meshFrom, 1);
    range->addWidget(new QLabel(QStringLiteral("–")));
    range->addWidget(m_meshTo, 1);
    layout->addLayout(range);
    auto *reset = WorkflowUi::button("rotate-ccw", tr("全范围"));
    reset->setObjectName(prefix + "FullX");
    layout->addWidget(reset, 0, Qt::AlignRight);
    connect(reset, &QPushButton::clicked, this, &BondFigures::resetMeshDepthRange);
    form->addRow(tr("X 范围 / mm"), m_meshDepthControls);
    m_meshDepthControls->setEnabled(m_meshDepths.size() >= 2);
    if (m_meshDepths.size() >= 2)
        resetMeshDepthRange();

    auto *axes = new QCheckBox(tr("显示坐标系"));
    m_meshAxes = axes;
    axes->setObjectName(prefix + "ShowAxes");
    axes->setChecked(m_meshAxesVisible);
    form->addRow(axes);
    connect(axes, &QCheckBox::toggled, this, [this](bool visible) {
        m_meshAxesVisible = visible;
        m_depthProjector = {};
        m_xAxisOnScreen = {};
        update();
        emit meshAxesVisibleChanged(visible);
    });
    return controls;
}

void BondFigures::setMeshDepthAxis(const QVector<double> &axis) {
    if (axis == m_meshDepths)
        return;
    m_meshDepths = axis;
    if (m_meshDepthControls)
        m_meshDepthControls->setEnabled(axis.size() >= 2);
    resetMeshDepthRange();
}

void BondFigures::resetMeshDepthRange() {
    if (m_meshFrom && m_meshDepths.size() >= 2)
        WorkflowUi::resetDepthBounds(m_meshFrom, m_meshTo, m_meshDepths);
    refreshMeshView();
}

void BondFigures::setMeshDepthRange(double from, double to) {
    if (!m_meshFrom || !m_meshTo || !(from < to))
        return;
    const QSignalBlocker first(m_meshFrom), last(m_meshTo);
    m_meshFrom->setValue(from);
    m_meshTo->setValue(to);
    refreshMeshView();
}

void BondFigures::refreshMeshView() {
    m_meshCrop.reset();
    m_visibleMesh = m_mesh;
    if (m_axes.size() == 3 && m_meshFrom && m_meshDepths.size() >= 2 && m_axes[0] == m_meshDepths) {
        const auto &x = m_meshDepths;
        double from = m_meshFrom->value() == m_meshFrom->minimum() ? x.first() : m_meshFrom->value();
        double to = m_meshTo->value() == m_meshTo->maximum() ? x.last() : m_meshTo->value();
        if (m_meshFrom->value() == m_meshTo->value()) {
            const auto i = nearestDepth(x, from);
            from = i > 0 ? x[i - 1] + .5 * (x[i] - x[i - 1]) : x.first();
            to = i + 1 < x.size() ? x[i] + .5 * (x[i + 1] - x[i]) : x.last();
        }
        if (from > x.first() || to < x.last()) {
            m_meshCrop = std::pair{from, to};
            for (size_t layer = 0; layer < m_mesh.size(); ++layer)
                m_visibleMesh[layer] = Isosurface::clipX(m_mesh[layer], float(from), float(to));
        }
    }
    if (hasMesh()) {
        const auto &start = m_visibleMesh[0].isEmpty() ? m_visibleMesh[1] : m_visibleMesh[0];
        m_visibleMeshMin = m_visibleMeshMax = start.first()[0];
        for (const auto &mesh : m_visibleMesh)
            for (const auto &triangle : mesh)
                for (const auto &vertex : triangle)
                    for (int axis = 0; axis < 3; ++axis) {
                        m_visibleMeshMin[axis] = std::min(m_visibleMeshMin[axis], vertex[axis]);
                        m_visibleMeshMax[axis] = std::max(m_visibleMeshMax[axis], vertex[axis]);
                    }
    }
    m_depthProjector = {};
    m_xAxisOnScreen = {};
    update();
    emit meshViewChanged();
}

bool BondFigures::hasMesh() const {
    return m_kind == Kind::Mesh && (!m_visibleMesh[0].isEmpty() || !m_visibleMesh[1].isEmpty());
}

QJsonObject BondFigures::projectView() const {
    QJsonObject view{{"yaw", m_yaw}, {"pitch", m_pitch}, {"zoom", m_zoom}};
    if (m_kind == Kind::Mesh && m_meshFrom) {
        view["from"] = m_meshFrom->value();
        view["to"] = m_meshTo->value();
        view["axes"] = m_meshAxesVisible;
        view["caption"] = m_caption;
        for (int i = 0; i < 2; ++i)
            if (m_meshColors[i].isValid())
                view["color" + QString::number(i)] = m_meshColors[i].name(QColor::HexArgb);
    }
    return view;
}

void BondFigures::restoreProjectView(const QJsonObject &view, const QVector<QVector<double>> &axes,
                                     const SurfaceLayers &layers) {
    if (view.isEmpty())
        return;
    m_yaw = view["yaw"].toDouble(m_yaw);
    m_pitch = std::clamp(view["pitch"].toDouble(m_pitch), -1.5, 1.5);
    m_zoom = std::clamp(view["zoom"].toDouble(m_zoom), .55, 2.7);
    if (m_meshFrom && axes.size() == 3) {
        const QSignalBlocker first(m_meshFrom), last(m_meshTo);
        m_meshFrom->setValue(view["from"].toDouble(m_meshFrom->minimum()));
        m_meshTo->setValue(std::max(m_meshFrom->value(), view["to"].toDouble(m_meshTo->maximum())));
        m_meshAxes->setChecked(view["axes"].toBool(true));
        setMesh(axes, layers[0], layers[1], view["caption"].toString(),
                {QColor(view["color0"].toString()), QColor(view["color1"].toString())});
    }
    update();
}

void BondFigures::setDepthProfile(const QVector<double> &profile, int index, double threshold) {
    m_depthProfile = profile;
    m_depthIndex = index;
    m_lowThreshold = threshold;
    update();
}

QRectF BondFigures::depthPlotRect() const {
    return QRectF(85, height() - 87, width() - 142, 47);
}

std::function<QImage(double)> BondFigures::rotationFrames(const QSize &size) const {
    if (!hasMesh() || size.isEmpty())
        return {};
    const double yaw = m_yaw, pitch = m_pitch;
    return [meshes = m_visibleMesh, colors = m_meshColors, size, yaw, pitch,
            lo = m_visibleMeshMin, hi = m_visibleMeshMax,
            scale = 1., center = QVector3D(), palette = QList<QRgb>()](double turn) mutable {
        if (palette.isEmpty()) {
            // Fit the bounding cylinder at the chosen elevation for the whole turn.
            center = (lo + hi) / 2;
            const auto span = hi - lo;
            const double diameter = std::hypot(double(span.x()), double(span.y()));
            const double height = std::abs(std::sin(pitch)) * diameter + std::abs(std::cos(pitch)) * span.z();
            const double fit = std::max(diameter / size.width(), height / size.height());
            if (fit > 0.)
                scale = .9 / fit;

            palette.append(qRgb(255, 255, 255));
            const int shades = !meshes[0].isEmpty() && !meshes[1].isEmpty() ? 127 : 255;
            for (int layer = 0; layer < 2; ++layer) {
                if (meshes[layer].isEmpty())
                    continue;
                const auto dark = colors[layer].darker(160), light = colors[layer].lighter(155);
                for (int i = 0; i < shades; ++i)
                    palette.append(blend(dark, light, double(i) / (shades - 1)).rgb());
            }
            while (palette.size() < 256)
                palette.append(qRgb(255, 255, 255));
        }
        constexpr double fullTurn = 6.283185307179586;
        QImage image(size, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        drawMeshFaces(painter, meshes, colors,
                      {center, QPointF(size.width() * .5, size.height() * .5), scale, yaw + fullTurn * turn, pitch});
        painter.end();
        return image.convertToFormat(QImage::Format_Indexed8, palette, Qt::ThresholdDither | Qt::AvoidDither);
    };
}

void BondFigures::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(UiTheme::font(9));
    if (m_kind == Kind::Montage)
        drawMontage(p);
    else if (m_kind == Kind::Spectral)
        drawSpectralSection(p);
    else
        drawMesh(p);
}

void BondFigures::drawMontage(QPainter &p) {
    if (m_field.isEmpty() || m_z.isEmpty()) {
        p.drawText(rect(), Qt::AlignCenter, tr("当前能量没有可显示的切片"));
        return;
    }
    const auto &x = m_axes[0], &y = m_axes[1], &z = m_axes[2];
    const double dx = x[1] - x[0], dy = y[1] - y[0];
    const double x0 = x.first() - dx / 2, x1 = x.last() + dx / 2;
    const double y0 = y.first() - dy / 2, y1 = y.last() + dy / 2;
    const int columns = std::min({6, std::max(1, (width() - 104) / 115), int(m_z.size())});
    const int rows = (int(m_z.size()) + columns - 1) / columns;
    const double cellW = std::min(150., (width() - 104.) / columns), cellH = (height() - 32.) / rows;
    const double left = std::max(10., (width() - 104. - columns * cellW) / 2);
    for (int i = 0; i < m_z.size(); ++i) {
        double w = cellW - 42, h = cellH - 58;
        if (w <= 0 || h <= 0)
            return;
        const double ratio = (y1 - y0) / (x1 - x0);
        w = std::min(w, h * ratio);
        h = w / ratio;
        QRectF area(left + (i % columns) * cellW + (cellW - w) / 2,
                    6 + (i / columns) * cellH + (cellH - h) / 2, w, h);
        QImage image(int(y.size()), int(x.size()), QImage::Format_RGB32);
        for (int j = 0; j < y.size(); ++j)
            for (int k = 0; k < x.size(); ++k) {
                const auto v = m_field[(qsizetype(k) * y.size() + j) * z.size() + m_z[i]];
                image.setPixelColor(j, k,
                                    std::isfinite(v) ? fieldColor((v - m_min) / (m_max - m_min), m_signed)
                                                     : QColor("#dddddd"));
            }
        p.drawImage(area, image);
        p.setPen(Qt::black);
        p.drawRect(area);
        PlotStyle::axis(p, area, PlotStyle::ticks(y0, y1, 3), y0, y1, true, false, false, true, 8);
        PlotStyle::axis(p, area, PlotStyle::ticks(x0, x1, 5), x0, x1, false, true, false, true, 8);
        p.drawText(QRectF(area.center().x() - cellW / 2, area.top() - 24, cellW, 24), Qt::AlignCenter,
                   QStringLiteral("Z = %1 mm").arg(z[m_z[i]], 0, 'g', 5));
    }
    QRectF bar(width() - 75., 45, 12, height() - 98.);
    QLinearGradient gradient(bar.bottomLeft(), bar.topLeft());
    for (int i = 0; i <= 10; ++i)
        gradient.setColorAt(i / 10., fieldColor(i / 10., m_signed));
    p.fillRect(bar, gradient);
    p.setPen(Qt::black);
    p.drawRect(bar);
    auto t = PlotStyle::ticks(m_min, m_max, 6);
    for (double value : t.major) {
        double tickY = bar.bottom() - bar.height() * (value - m_min) / (m_max - m_min);
        p.drawLine(QPointF(bar.right(), tickY), QPointF(bar.right() + 4, tickY));
        p.drawText(QRectF(bar.right() + 6, tickY - 8, 56, 16), Qt::AlignVCenter, PlotStyle::label(value, t));
    }
    p.drawText(QRectF(15, height() - 32, width() - 30, 30), Qt::AlignCenter,
               tr("Y (mm) · %1 · %2").arg(m_depthAxisLabel, m_label));
}

void BondFigures::drawSpectralSection(QPainter &p) {
    if (m_rows.isEmpty()) {
        p.drawText(rect(), Qt::AlignCenter, m_sectionLabel);
        return;
    }
    const auto &e = m_axes[0], &x = m_axes[1];
    const double lo = m_min, hi = m_max;
    if (!std::isfinite(lo)) {
        p.drawText(rect(), Qt::AlignCenter, tr("当前 Y/Z 位置没有可显示的谱点"));
        return;
    }
    constexpr double ew = 1.65, xw = 1.12, iw = .9;
    const double ca = std::cos(m_yaw), sa = std::sin(m_yaw);
    const double cp = std::cos(m_pitch), sp = std::sin(m_pitch);
    const double projectedW = std::abs(ca) * ew + std::abs(sa) * xw;
    const double projectedH = std::abs(sp) * (std::abs(sa) * ew + std::abs(ca) * xw) + std::abs(cp) * iw;
    const bool showColorScale = width() >= 560;
    const double colorMargin = showColorScale ? 56. : 0.;
    const double scale = m_zoom * std::min((width() - 182. - colorMargin) / projectedW, (height() - 140.) / projectedH);
    const QPointF center((width() - colorMargin) / 2., height() / 2.);
    struct Projected {
        QPointF screen;
        double depth;
    };
    auto project = [&](double u, double v, double w) -> Projected {
        u = (u - .5) * ew;
        v = (v - .5) * xw;
        w = (w - .5) * iw;
        const double forward = sa * u + ca * v;
        return {center + QPointF(scale * (ca * u - sa * v), scale * (sp * forward - cp * w)),
                cp * forward + sp * w};
    };
    const double farE = sa < 0 ? 1. : 0., farX = ca < 0 ? 1. : 0.;
    const auto et = PlotStyle::ticks(e.first(), e.last(), 5);
    const auto [depthLo, depthHi] = m_spectralDepthRange.value_or(std::pair{x.first(), x.last()});
    const bool singleDepth = depthLo == depthHi;
    auto xt = PlotStyle::ticks(depthLo, depthHi, 5);
    if (singleDepth)
        xt.major.append(depthLo);
    const auto it = PlotStyle::ticks(lo, hi, 5);
    auto energyFraction = [&](double value) { return (value - e.first()) / (e.last() - e.first()); };
    auto positionFraction = [&](double value) {
        return singleDepth ? .5 : std::clamp((value - depthLo) / (depthHi - depthLo), 0., 1.);
    };
    auto intensityFraction = [&](double value) { return (value - lo) / (hi - lo); };
    p.setPen(QPen(QColor("#d0d4da"), .8, Qt::DashLine));
    for (double value : et.major) {
        const double u = energyFraction(value);
        p.drawLine(project(u, 0, 0).screen, project(u, 1, 0).screen);
        p.drawLine(project(u, farX, 0).screen, project(u, farX, 1).screen);
    }
    for (double value : xt.major) {
        const double v = positionFraction(value);
        p.drawLine(project(0, v, 0).screen, project(1, v, 0).screen);
        p.drawLine(project(farE, v, 0).screen, project(farE, v, 1).screen);
    }
    for (double value : it.major) {
        const double w = intensityFraction(value);
        p.drawLine(project(0, farX, w).screen, project(1, farX, w).screen);
        p.drawLine(project(farE, 0, w).screen, project(farE, 1, w).screen);
    }

    auto vertex = [&](qsizetype j, qsizetype i) {
        return project(energyFraction(e[i]), positionFraction(x[j]), intensityFraction(m_rows[j][i]));
    };
    if (m_spectralStyle == SpectralStyle::Surface) {
        struct Face {
            std::array<QPointF, 4> points;
            double depth, color;
        };
        std::vector<Face> faces;
        faces.reserve((e.size() - 1) * (x.size() - 1));
        for (int j = 0; j + 1 < x.size(); ++j)
            for (int i = 0; i + 1 < e.size(); ++i) {
                const double a = m_rows[j][i], b = m_rows[j][i + 1], c = m_rows[j + 1][i + 1],
                             d = m_rows[j + 1][i];
                if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) || !std::isfinite(d))
                    continue;
                const auto p0 = vertex(j, i), p1 = vertex(j, i + 1), p2 = vertex(j + 1, i + 1),
                           p3 = vertex(j + 1, i);
                faces.push_back({{p0.screen, p1.screen, p2.screen, p3.screen},
                                 p0.depth + p1.depth + p2.depth + p3.depth,
                                 intensityFraction((a + b + c + d) / 4)});
            }
        std::sort(faces.begin(), faces.end(), [](const Face &a, const Face &b) { return a.depth < b.depth; });
        for (const auto &face : faces) {
            const auto color = spectralColor(face.color);
            p.setBrush(color);
            p.setPen(QPen(color.darker(120), .42));
            p.drawPolygon(face.points.data(), int(face.points.size()));
        }
        if (faces.empty()) {
            p.setPen(Qt::NoPen);
            for (int j = 0; j < x.size(); ++j)
                for (int i = 0; i < e.size(); ++i)
                    if (std::isfinite(m_rows[j][i])) {
                        p.setBrush(spectralColor(intensityFraction(m_rows[j][i])));
                        p.drawEllipse(vertex(j, i).screen, 2, 2);
                    }
        }
        p.setBrush(Qt::NoBrush);
    } else {
        constexpr int bands = 48;
        std::array<QVector<QLineF>, bands> lines;
        for (qsizetype layer = 0; layer < x.size(); ++layer) {
            const auto j = farX > .5 ? x.size() - 1 - layer : layer;
            const auto &row = m_rows[j];
            if (m_filledRows.value(j)) {
                // Each finite run has its own baseline. A missing channel must leave a gap.
                const double base = std::clamp(intensityFraction(0.), 0., 1.);
                const auto foot = [&](qsizetype i) {
                    return project(energyFraction(e[i]), positionFraction(x[j]), base).screen;
                };
                for (qsizetype i = 0; i < e.size();) {
                    while (i < e.size() && !std::isfinite(row[i]))
                        ++i;
                    const auto begin = i;
                    while (i < e.size() && std::isfinite(row[i]))
                        ++i;
                    if (i - begin < 2)
                        continue;
                    QPainterPath area(foot(begin));
                    for (auto k = begin; k < i; ++k)
                        area.lineTo(vertex(j, k).screen);
                    area.lineTo(foot(i - 1));
                    area.closeSubpath();
                    p.fillPath(area, QColor(151, 151, 151, 130));
                }
            }
            for (qsizetype i = 0; i < e.size(); ++i) {
                if (!std::isfinite(row[i]))
                    continue;
                if (i > 0 && std::isfinite(row[i - 1])) {
                    const double first = intensityFraction(row[i - 1]), last = intensityFraction(row[i]);
                    const QLineF segment(vertex(j, i - 1).screen, vertex(j, i).screen);
                    if (std::abs(last - first) > .1 && segment.length() >= 1.) {
                        QLinearGradient gradient(segment.p1(), segment.p2());
                        gradient.setColorAt(0., spectralColor(first));
                        gradient.setColorAt(1., spectralColor(last));
                        for (int stop = 1; stop < 5; ++stop) {
                            const double fraction = stop / 5.;
                            const double offset = (fraction - first) / (last - first);
                            if (offset > 0. && offset < 1.)
                                gradient.setColorAt(offset, spectralColor(fraction));
                        }
                        p.setPen(QPen(QBrush(gradient), 1.15));
                        p.drawLine(segment);
                    } else {
                        const double t = std::clamp((first + last) * .5, 0., 1.);
                        const int band = int(std::lround(t * (bands - 1)));
                        lines[band].append(segment);
                    }
                } else if (i + 1 == e.size() || !std::isfinite(row[i + 1])) {
                    p.setPen(QPen(spectralColor(intensityFraction(row[i])), 1.3));
                    p.drawPoint(vertex(j, i).screen);
                }
            }
            for (int band = 0; band < bands; ++band) {
                if (lines[band].isEmpty())
                    continue;
                p.setPen(QPen(spectralColor(double(band) / (bands - 1)), 1.15));
                p.drawLines(lines[band]);
                lines[band].clear();
            }
        }
    }

    auto axis = [&](QPointF start, QPointF end, const PlotStyle::Ticks &ticks, auto fraction,
                    bool exact = false) {
        p.setPen(QColor("#333940"));
        p.drawLine(start, end);
        QPointF normal = (start + end) / 2 - center;
        const double length = std::hypot(normal.x(), normal.y());
        if (length > 0)
            normal /= length;
        for (double value : ticks.major) {
            const auto at = start + fraction(value) * (end - start);
            p.drawLine(at, at + 4 * normal);
            if (QLineF(start, end).length() >= 82) {
                const auto text = exact ? QString::number(value, 'g', 10) : PlotStyle::label(value, ticks);
                const double offset = 11 + 22 * std::abs(normal.x());
                const auto label = at + offset * normal;
                p.drawText(QRectF(label.x() - 38, label.y() - 8, 76, 16), Qt::AlignCenter, text);
            }
        }
    };
    axis(project(0, 1 - farX, 0).screen, project(1, 1 - farX, 0).screen, et, energyFraction);
    // Mark just the selected bins along X, including runs hidden by spectra in front.
    if (!singleDepth && !m_filledRows.isEmpty()) {
        const auto tick = [&](double depth) {
            return project(1 - farE, positionFraction(depth), 0.).screen;
        };
        p.setPen(QPen(QColor(151, 151, 151), 6., Qt::SolidLine, Qt::FlatCap));
        for (qsizetype i = 0; i < x.size(); ++i) {
            if (!m_filledRows[i])
                continue;
            const double start = i ? (x[i - 1] + x[i]) * .5 : x[i];
            const double end = i + 1 < x.size() ? (x[i] + x[i + 1]) * .5 : x[i];
            p.drawLine(tick(start), tick(end));
        }
    }
    axis(project(1 - farE, 0, 0).screen, project(1 - farE, 1, 0).screen, xt, positionFraction, singleDepth);
    const auto left = project(farE, 1 - farX, 0).screen.x() < project(1 - farE, farX, 0).screen.x();
    const double vertE = left ? farE : 1 - farE, vertX = left ? 1 - farX : farX;
    axis(project(vertE, vertX, 0).screen, project(vertE, vertX, 1).screen, it, intensityFraction);

    if (showColorScale) {
        const QRectF bar(width() - 72., (height() - 128.) / 2., 10., 128.);
        QLinearGradient gradient(bar.bottomLeft(), bar.topLeft());
        for (int i = 0; i <= 5; ++i)
            gradient.setColorAt(i / 5., spectralColor(i / 5.));
        p.fillRect(bar, gradient);
        p.setPen(QColor("#333940"));
        p.drawRect(bar);
        for (double value : {lo, (lo + hi) / 2., hi}) {
            const double y = bar.bottom() - intensityFraction(value) * bar.height();
            p.drawLine(QPointF(bar.right(), y), QPointF(bar.right() + 4., y));
            p.drawText(QRectF(bar.right() + 6., y - 9., 53., 18.), Qt::AlignVCenter,
                       QString::number(value, 'g', 4));
        }
    }
    p.setPen(Qt::black);
    p.drawText(QRectF(8, 8, width() - 16, 24), Qt::AlignCenter, m_sectionLabel);
    if (!m_fillLabel.isEmpty()) {
        const auto label = p.fontMetrics().elidedText(m_fillLabel, Qt::ElideRight, width() - 48);
        const double keyX = (width() - p.fontMetrics().horizontalAdvance(label) - 21.) / 2.;
        p.fillRect(QRectF(keyX, 37., 14., 10.), QColor(151, 151, 151));
        p.drawText(QRectF(keyX + 21., 31., width() - keyX - 24., 22.), Qt::AlignVCenter, label);
    }
    p.drawText(QRectF(8, height() - 45, width() - 16, 21), Qt::AlignCenter,
               tr("%1 · %2 · %3").arg(m_label, m_depthAxisLabel, m_caption));
}

void BondFigures::drawMesh(QPainter &p) {
    const bool emptyCrop = m_meshCrop && (!m_mesh[0].isEmpty() || !m_mesh[1].isEmpty()) && !hasMesh();
    const auto caption = emptyCrop ? tr("所选 X 范围内没有等值面。") : m_caption;
    if (m_axes.size() != 3 || (!m_meshAxesVisible && !hasMesh())) {
        p.drawText(rect(), Qt::AlignCenter, caption);
        return;
    }
    const auto &x = m_axes[0], &y = m_axes[1], &z = m_axes[2];
    const auto [from, to] = m_meshCrop.value_or(std::pair{x.first(), x.last()});
    const auto lo = m_meshAxesVisible ? QVector3D(from, y.first(), z.first()) : m_visibleMeshMin;
    const auto hi = m_meshAxesVisible ? QVector3D(to, y.last(), z.last()) : m_visibleMeshMax;
    const auto center = (lo + hi) / 2;
    const double ca = std::cos(m_yaw), sa = std::sin(m_yaw);
    const double cp = std::cos(m_pitch), sp = std::sin(m_pitch);
    const auto span = hi - lo;
    const double projectedW = std::abs(ca) * span.x() + std::abs(sa) * span.y();
    const double projectedH =
        std::abs(sp) * (std::abs(sa) * span.x() + std::abs(ca) * span.y()) + std::abs(cp) * span.z();
    const bool inspect = m_meshAxesVisible && m_depthProfile.size() == x.size() &&
                         m_depthIndex >= 0 && m_depthIndex < x.size();
    const double modelHeight = height() - (inspect ? 94 : 0);
    const double w = width() - (m_meshAxesVisible ? 160. : 44.);
    const double h = modelHeight - (m_meshAxesVisible ? 110. : 44.);
    const double fit = std::max(projectedW / w, projectedH / h);
    const double scale = fit > 0. ? m_zoom / fit : m_zoom;
    const MeshProjection view{center, QPointF(width() * .5, modelHeight * .49), scale, m_yaw, m_pitch};
    if (!m_meshAxesVisible) {
        drawMeshFaces(p, m_visibleMesh, m_meshColors, view);
        return;
    }
    const auto project = view.projector();
    std::array<QVector3D, 8> box;
    for (int i = 0; i < 8; ++i)
        box[i] =
            project(QVector3D(i & 1 ? hi.x() : lo.x(), i & 2 ? hi.y() : lo.y(), i & 4 ? hi.z() : lo.z()));
    p.setPen(QPen(QColor("#aeb6be"), 1, Qt::DashLine));
    for (int i = 0; i < 8; ++i)
        for (int bit : {1, 2, 4})
            if (!(i & bit))
                p.drawLine(box[i].toPointF(), box[i | bit].toPointF());
    drawMeshFaces(p, m_visibleMesh, m_meshColors, view, x, m_depthProfile, inspect ? m_lowThreshold : 0.);
    p.setRenderHint(QPainter::Antialiasing);
    if (inspect) {
        auto plane = [&](double depth) {
            QPolygonF face;
            for (int corner : {0, 1, 3, 2})
                face << project(QVector3D(depth, corner & 1 ? hi.y() : lo.y(), corner & 2 ? hi.z() : lo.z()))
                            .toPointF();
            return face;
        };
        // Highlight complete low-response depth intervals, including empty parts of the field.
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(214, 140, 39, 34));
        for (int i = 0; i < x.size();) {
            if (m_depthProfile[i] >= m_lowThreshold) {
                ++i;
                continue;
            }
            const int first = i++;
            while (i < x.size() && m_depthProfile[i] < m_lowThreshold)
                ++i;
            const double low = std::max(from, first ? (x[first - 1] + x[first]) * .5 : x.first());
            const double high = std::min(to, i < x.size() ? (x[i - 1] + x[i]) * .5 : x.last());
            if (low >= high)
                continue;
            const auto a = plane(low);
            const auto b = plane(high);
            p.drawPolygon(a);
            p.drawPolygon(b);
            for (int k = 0; k < 4; ++k) {
                const int n = (k + 1) % 4;
                p.drawPolygon(QPolygonF{a[k], a[n], b[n], b[k]});
            }
        }
        p.setPen(QPen(QColor("#176e85"), 1));
        p.setBrush(QColor(40, 157, 177, 27));
        if (x[m_depthIndex] >= from && x[m_depthIndex] <= to)
            p.drawPolygon(plane(x[m_depthIndex]));
        m_xAxisOnScreen = QLineF(box[0].toPointF(), box[1].toPointF());
        m_depthProjector = project;
    }
    p.setPen(Qt::black);
    const std::array bounds{std::pair{from, to}, std::pair{y.first(), y.last()}, std::pair{z.first(), z.last()}};
    for (int i = 0; i < 3; ++i) {
        const auto start = box[0].toPointF(), end = box[std::size_t(1) << i].toPointF();
        p.drawLine(start, end);
        const auto [lower, upper] = bounds[i];
        auto ticks = PlotStyle::ticks(lower, upper, 5);
        for (double v : ticks.major) {
            auto point = start + (end - start) * ((v - lower) / (upper - lower));
            p.drawLine(point, point + QPointF(0, 4));
            if (QLineF(start, end).length() > 95)
                p.drawText(point + QPointF(3, 13), PlotStyle::label(v, ticks));
        }
        p.drawText(end + QPointF(5, -7), i == 0 ? m_depthAxisLabel : QStringLiteral("%1 / mm").arg(QStringLiteral("YZ").at(i - 1)));
    }
    p.drawText(QRectF(8, modelHeight - 30, width() - 16, 24), Qt::AlignCenter, caption);
    if (!inspect)
        return;
    const auto area = depthPlotRect();
    auto plotted = [&](int i) {
        return QPointF(area.left() + area.width() * (x[i] - x.first()) / (x.last() - x.first()),
                       area.bottom() - area.height() * m_depthProfile[i]);
    };
    p.fillRect(area, Qt::white);
    for (int i = 0; i < x.size(); ++i) {
        if (m_depthProfile[i] < m_lowThreshold) {
            const double left = i ? (plotted(i - 1).x() + plotted(i).x()) * .5 : area.left();
            const double right = i + 1 < x.size() ? (plotted(i).x() + plotted(i + 1).x()) * .5 : area.right();
            p.fillRect(QRectF(left, area.top(), right - left, area.height()), QColor(214, 140, 39, 42));
        }
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor("#89939a"));
    p.drawRect(area);
    p.drawText(QRectF(0, area.top() - 8, area.left() - 6, 18), Qt::AlignRight, "100%");
    p.drawText(QRectF(0, area.bottom() - 9, area.left() - 6, 18), Qt::AlignRight, "0%");
    QPainterPath curve(plotted(0));
    for (int i = 1; i < x.size(); ++i)
        curve.lineTo(plotted(i));
    p.setPen(QPen(QColor("#176e85"), 1.6));
    p.drawPath(curve);
    const double selected = plotted(m_depthIndex).x();
    p.drawLine(QPointF(selected, area.top()), QPointF(selected, area.bottom()));
    p.setBrush(QColor("#176e85"));
    p.drawEllipse(plotted(m_depthIndex), 3., 3.);
    p.setPen(Qt::black);
    p.drawText(QPointF(area.left() - 6, area.bottom() + 16), QString::number(x.first(), 'g', 5));
    p.drawText(QRectF(area.right() - 72, area.bottom() + 2, 80, 20), Qt::AlignRight,
               QString::number(x.last(), 'g', 5));
    p.drawText(QRectF(area.left(), area.bottom() + 1, area.width(), 23), Qt::AlignCenter,
               tr("相对灵敏度 · %1").arg(m_depthAxisLabel));
}

void BondFigures::mousePressEvent(QMouseEvent *event) {
    if (m_kind == Kind::Montage || event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    if (m_kind == Kind::Mesh && m_meshAxesVisible && m_axes.size() == 3 && m_depthIndex >= 0 &&
        m_depthProfile.size() == m_axes[0].size()) {
        const auto pos = event->position();
        const auto graph = depthPlotRect();
        const auto &x = m_axes[0];
        double selected = NAN;
        if (graph.adjusted(-3, -3, 3, 3).contains(pos)) {
            const double t = std::clamp((pos.x() - graph.left()) / graph.width(), 0., 1.);
            selected = x.first() + t * (x.last() - x.first());
        } else if (m_xAxisOnScreen.length() > 12) {
            const QPointF d = m_xAxisOnScreen.p2() - m_xAxisOnScreen.p1();
            const double fraction =
                QPointF::dotProduct(pos - m_xAxisOnScreen.p1(), d) / QPointF::dotProduct(d, d);
            if (fraction >= 0 && fraction <= 1 && QLineF(pos, m_xAxisOnScreen.pointAt(fraction)).length() < 6) {
                const auto [from, to] = m_meshCrop.value_or(std::pair{x.first(), x.last()});
                selected = from + fraction * (to - from);
            }
        }
        if (std::isfinite(selected)) {
            emit depthSelected(nearestDepth(x, selected));
            event->accept();
            return;
        }
    }
    m_lastMouse = event->position();
    m_pressPosition = m_lastMouse;
    m_dragged = false;
    setCursor(Qt::ClosedHandCursor);
    event->accept();
}

void BondFigures::mouseMoveEvent(QMouseEvent *event) {
    if (m_kind != Kind::Montage && cursor().shape() == Qt::ClosedHandCursor && (event->buttons() & Qt::LeftButton)) {
        if (!m_dragged && QLineF(m_pressPosition, event->position()).length() < 3.)
            return;
        m_dragged = true;
        const auto delta = event->position() - m_lastMouse;
        m_yaw += delta.x() * .012;
        m_pitch = std::clamp(m_pitch + delta.y() * .012, -1.5, 1.5);
        m_lastMouse = event->position();
        update();
        event->accept();
    }
}

void BondFigures::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && cursor().shape() == Qt::ClosedHandCursor && !m_dragged &&
        m_kind == Kind::Mesh && m_depthProjector && m_depthIndex >= 0 && m_axes.size() == 3) {
        // A screen point may hit several faces. Take the frontmost hit and interpolate its physical X.
        auto cross = [](QPointF a, QPointF b) { return a.x() * b.y() - a.y() * b.x(); };
        double front = -INFINITY, selectedX = 0.;
        for (const auto &mesh : m_visibleMesh)
            for (const auto &face : mesh) {
                const auto a = m_depthProjector(face[0]), b = m_depthProjector(face[1]),
                           c = m_depthProjector(face[2]);
                const auto u = (b - a).toPointF(), v = (c - a).toPointF(),
                           d = event->position() - a.toPointF();
                const double det = cross(u, v);
                if (std::abs(det) < 1e-8)
                    continue;
                const double s = cross(d, v) / det, t = cross(u, d) / det;
                const double depth = a.z() + s * (b.z() - a.z()) + t * (c.z() - a.z());
                if (s >= 0 && t >= 0 && s + t <= 1 && depth > front) {
                    front = depth;
                    selectedX =
                        face[0].x() + s * (face[1].x() - face[0].x()) + t * (face[2].x() - face[0].x());
                }
            }
        if (std::isfinite(front)) {
            const auto &x = m_axes[0];
            emit depthSelected(nearestDepth(x, selectedX));
        }
    }
    if (event->button() == Qt::LeftButton)
        unsetCursor();
    QWidget::mouseReleaseEvent(event);
}

void BondFigures::mouseDoubleClickEvent(QMouseEvent *event) {
    if (m_kind == Kind::Montage || event->button() != Qt::LeftButton) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    m_yaw = -.7;
    m_pitch = .46;
    m_zoom = 1.;
    m_lastMouse = event->position();
    unsetCursor();
    update();
    event->accept();
}

void BondFigures::wheelEvent(QWheelEvent *event) {
    if (m_kind == Kind::Montage || event->angleDelta().y() == 0) {
        QWidget::wheelEvent(event);
        return;
    }
    m_zoom = std::clamp(m_zoom * std::pow(1.15, event->angleDelta().y() / 120.), .55, 2.7);
    update();
    event->accept();
}
