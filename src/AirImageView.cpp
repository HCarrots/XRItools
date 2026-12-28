#include "AirImageView.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
using View = AirImageView;
using Scale = std::array<double, 3>; // minimum, maximum, asinh scale (zero = linear)
using Scales = std::array<Scale, 6>;
const QColor ink("#193957"), subtle("#466482"), line("#cfdde9");

QFont face(int pixels, bool strong = false) {
    QFont f = QApplication::font();
    f.setPixelSize(pixels);
    f.setWeight(strong ? QFont::DemiBold : QFont::Normal);
    return f;
}

QString title(int mode) {
    switch (mode) {
    case View::Raw:
        return AirImageView::tr("原始求和");
    case View::Background:
        return AirImageView::tr("弥散本底估计");
    case View::Signed:
        return AirImageView::tr("净计数 · 未平滑");
    case View::Enhanced:
        return AirImageView::tr("光斑增强 · 仅预览");
    default:
        return AirImageView::tr("本底拟合区域");
    }
}

Scales ranges(const QList<AirImagePtr> &scans) {
    double raw = 1., baseLo = std::numeric_limits<double>::max(), baseHi = 0., netLo = 0., netHi = 1.;
    double peak = 1., noise = 1.;
    for (const auto &frame : scans) {
        const auto &f = frame->field;
        noise = std::max(noise, f.noise);
        for (int i = 0; i < frame->raw.values.size(); ++i) {
            if (f.invalid[i])
                continue;
            raw = std::max(raw, frame->raw.values.at(i));
            baseLo = std::min(baseLo, f.background[i]);
            baseHi = std::max(baseHi, f.background[i]);
            netLo = std::min(netLo, f.net[i]);
            netHi = std::max(netHi, f.net[i]);
            peak = std::max(peak, f.preview[i]);
        }
    }
    if (!(baseLo < baseHi)) {
        baseLo = 0.;
        baseHi = std::max(1., baseHi);
    }
    Scales s{};
    s[View::Raw] = {0., raw, 0.};
    s[View::Background] = {baseLo, baseHi, 0.};
    s[View::Signed] = {netLo, netHi, noise * 2.};
    if (std::all_of(scans.begin(), scans.end(), [](const auto &scan) { return scan->unchanged(); }))
        s[View::Signed] = s[View::Raw];
    s[View::Enhanced] = {0., peak, noise * .85};
    s[View::Mask] = {0., 2., 0.};
    return s;
}

QRgb gradient(const QVector<QColor> &colors, double t) {
    const double v = std::clamp(t, 0., 1.) * (colors.size() - 1);
    const int i = std::min(int(v), int(colors.size()) - 2);
    const double a = v - i;
    const auto mix = [&](int l, int r) { return qRound(l + (r - l) * a); };
    const auto &l = colors.at(i), &r = colors.at(i + 1);
    return qRgb(mix(l.red(), r.red()), mix(l.green(), r.green()), mix(l.blue(), r.blue()));
}

QRgb color(int mode, double value, const Scale &s) {
    static const QVector<QColor> raw{"#0b1733", "#214066", "#166c87", "#159d9c",
                                     "#69caa1", "#cbe691", "#fff3bb"};
    static const QVector<QColor> bright{"#060d20", "#102447", "#134876", "#007e9c",
                                        "#1ac6bc", "#ace994", "#ffdc63", "#fffadb"};
    static const QVector<QColor> negative{"#060d20", "#3c264b", "#87436e", "#e88ca9"};
    if (mode == View::Mask)
        return value > 1.5 ? qRgb(248, 93, 64) : value > .5 ? qRgb(254, 179, 65) : qRgb(32, 117, 140);
    if (s[2] == 0.)
        return gradient(raw, (value - s[0]) / (s[1] - s[0]));
    if (value < 0. && s[0] < 0.)
        return gradient(negative, std::asinh(value / s[2]) / std::asinh(s[0] / s[2]));
    return gradient(bright, std::asinh(std::max(0., value) / s[2]) / std::asinh(s[1] / s[2]));
}

QImage raster(const AirImageData &frame, int mode, const Scale &s) {
    const auto &f = frame.field;
    const bool maskNet = mode == View::Signed && !frame.unchanged();
    QImage image(f.width, f.height, QImage::Format_RGB32);
    for (int y = 0; y < f.height; ++y) {
        auto *linePixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < f.width; ++x) {
            const int i = y * f.width + x;
            const double v = mode == View::Raw          ? frame.raw.values.at(i)
                             : mode == View::Background ? f.background[i]
                             : mode == View::Signed     ? f.net[i]
                             : mode == View::Enhanced   ? f.preview[i]
                             : f.invalid[i]             ? 2.
                                                        : double(f.excluded[i]);
            const bool invalid = !std::isfinite(v) || (maskNet && f.invalid[i]);
            linePixels[x] = invalid ? qRgb(85, 91, 106) : color(mode, v, s);
        }
    }
    return image;
}

QString label(double x) {
    return std::abs(x) > 1e5 ? QString::number(x, 'g', 3)
                             : QString::number(x, 'f', std::abs(x) < 10. && x != 0. ? 1 : 0);
}

QRectF panel(QPainter &p, const QRectF &cell, const AirImageData &frame, int mode, const QImage &image,
             const Scale &s, const QRectF &source, bool markers, QPoint point, bool paper) {
    const int fs = paper ? 17 : 12;
    const double left = fs * 2.65, right = fs * 1.25;
    const QRectF room = cell.adjusted(left, fs * 2.55, -right, -fs * 5.05);
    if (room.width() <= 0. || room.height() <= 0.)
        return {};
    const double scale = std::min(room.width() / source.width(), room.height() / source.height());
    QRectF map(QPointF(), source.size() * scale);
    map.moveCenter(room.center());
    const auto pos = [&](double x, double y) {
        return map.topLeft() + QPointF((x - source.left()) * scale, (y - source.top()) * scale);
    };
    p.setFont(face(paper ? 23 : 14, true));
    p.setPen(ink);
    const bool frameMask = mode == View::Mask && !frame.field.frames.empty() && !frame.learning;
    QString heading = frameMask ? AirImageView::tr("异常像素") : title(mode);
    if (frame.learning && mode == View::Enhanced)
        heading = AirImageView::tr("定位增强 · 仅预览");
    if (frame.learning && mode == View::Background)
        heading = AirImageView::tr("估计本底 · 机器学习");
    p.drawText(QRectF(cell.left(), map.top() - 2.5 * fs, cell.width(), 1.9 * fs), Qt::AlignCenter, heading);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(map, image, source);
    p.setFont(face(fs));
    p.setPen(subtle);
    const int ticks = map.width() < 180 ? 2 : 4;
    for (int k = 0; k <= ticks; ++k) {
        const int ix = qRound(source.x() + (source.width() - 1) * k / ticks);
        const int iy = qRound(source.y() + (source.height() - 1) * k / ticks);
        const auto at = pos(ix + .5, iy + .5);
        p.drawText(QRectF(at.x() - 2. * fs, map.bottom() + 2, 4. * fs, fs * 1.55), Qt::AlignCenter,
                   QString::number(ix));
        p.drawText(QRectF(map.left() - left, at.y() - fs, left - 4, 2. * fs),
                   Qt::AlignRight | Qt::AlignVCenter, QString::number(iy));
    }
    p.save();
    p.setClipRect(map);
    if (markers) {
        p.setRenderHint(QPainter::Antialiasing, true);
        const double r = std::max(6., 10. * scale);
        int rank = 0;
        for (const auto &spot : frame.field.spots) {
            ++rank;
            const auto center = pos(spot.x + .5, spot.y + .5);
            if (!map.adjusted(-r, -r, r, r).contains(center))
                continue;
            p.setPen(QPen(QColor(5, 18, 32, 195), 2.4));
            p.drawEllipse(center, r, r);
            p.setPen(QPen(QColor(255, 255, 255, 225), 1.1));
            p.drawEllipse(center, r, r);
            // Match the rank exported for this scan, without covering the peak.
            if (scale >= 1. && map.contains(center)) {
                const auto tag = QString::number(rank);
                p.setFont(face(11, true));
                const int width = p.fontMetrics().horizontalAdvance(tag) + 6;
                QRectF badge(0., 0., width, 15.);
                const double y = center.y() - r - 9.;
                badge.moveCenter({center.x(), y < map.top() + 8. ? center.y() + r + 9. : y});
                if (map.contains(badge)) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(8, 27, 48, 205));
                    p.drawRoundedRect(badge, 3., 3.);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(Qt::white);
                    p.drawText(badge, Qt::AlignCenter, tag);
                }
            }
        }
    }
    if (point.x() >= 0) {
        auto at = pos(point.x() + .5, point.y() + .5);
        p.setPen(QPen(QColor(255, 255, 255, 185), 1., Qt::DashLine));
        p.drawLine(QPointF(at.x(), map.top()), QPointF(at.x(), map.bottom()));
        p.drawLine(QPointF(map.left(), at.y()), QPointF(map.right(), at.y()));
    }
    p.restore();
    const auto bar = QRectF(map.left(), map.bottom() + 2.1 * fs, map.width(), .68 * fs);
    const double lo = s[2] ? std::asinh(s[0] / s[2]) : s[0], hi = s[2] ? std::asinh(s[1] / s[2]) : s[1];
    const auto value = [&](double t) {
        const double x = lo + (hi - lo) * t;
        return s[2] ? s[2] * std::sinh(x) : x;
    };
    QImage ramp(512, 1, QImage::Format_RGB32);
    for (int i = 0; i < 512; ++i)
        ramp.setPixel(i, 0, color(mode, frameMask ? (i < 256 ? 0. : 2.) : value(i / 511.), s));
    p.drawImage(bar, ramp);
    const auto below = bar.translated(0, fs).adjusted(0, -.25 * fs, 0, fs * .75);
    p.setFont(face(fs));
    p.setPen(subtle);
    p.drawText(below, Qt::AlignLeft | Qt::AlignVCenter,
               frameMask            ? AirImageView::tr("有效")
               : mode == View::Mask ? AirImageView::tr("拟合")
                                    : label(s[0]));
    p.drawText(below, Qt::AlignRight | Qt::AlignVCenter,
               mode == View::Mask ? AirImageView::tr("异常") : label(s[1]));
    if (mode == View::Mask) {
        if (!frameMask)
            p.drawText(below, Qt::AlignCenter, AirImageView::tr("保护"));
    } else {
        const double t = s[0] < 0. && -lo / (hi - lo) > .22 && -lo / (hi - lo) < .78 ? -lo / (hi - lo) : .5;
        const double mid = s[0] < 0. && t != .5 ? 0. : value(t);
        const double center = below.left() + t * below.width();
        p.drawLine(QPointF(center, bar.bottom()), QPointF(center, bar.bottom() + 3.));
        p.drawText(QRectF(center - 40, below.top(), 80., below.height()), Qt::AlignCenter, label(mid));
    }
    return map;
}
} // namespace

QString AirImageView::methodName(AirImage::Method method) {
    switch (method) {
    case AirImage::Method::FrameDark:
        return tr("逐帧 · 暗通道");
    case AirImage::Method::FrameRateDark:
        return tr("逐帧 · 暗通道（低计数）");
    case AirImage::Method::FrameLearned:
        return tr("逐帧 · 机器学习");
    default:
        return tr("先叠加 · 局部平面");
    }
}

AirImageView::AirImageView(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(206);
    setObjectName("AirImageCanvas");
}

void AirImageView::setFrame(AirImagePtr frame) {
    m_frame = std::move(frame);
    m_images = {};
    m_boxes = {};
    m_moving = false;
    m_pixel = {-1, -1};
    unsetCursor();
    if (m_frame) {
        m_scales = ranges({m_frame});
        const QSize grid(m_frame->field.width, m_frame->field.height);
        // Keep a magnified spot in place while stepping through scans.
        if (grid != m_grid || m_detector != m_frame->detector()) {
            m_detector = m_frame->detector();
            m_grid = grid;
            resetView();
            return;
        }
    }
    emit inspected({});
    update();
}

void AirImageView::setMode(int mode) {
    m_mode = std::clamp(mode, int(Compare), int(Mask));
    m_boxes = {};
    update();
}

void AirImageView::setEnhanced(bool enabled) {
    m_enhanced = enabled;
    update();
}

void AirImageView::setMarkers(bool enabled) {
    m_markers = enabled;
    update();
}

void AirImageView::resetView() {
    m_zoom = 1.;
    m_moving = false;
    m_pixel = {-1, -1};
    m_boxes = {};
    if (m_frame)
        m_center = QPointF(m_frame->field.width, m_frame->field.height) / 2.;
    unsetCursor();
    emit inspected({});
    update();
}

QRectF AirImageView::sourceRect() const {
    const auto size = QSizeF(m_frame->field.width, m_frame->field.height) / m_zoom;
    QRectF r(QPointF(), size);
    r.moveCenter(m_center);
    return r;
}

QPointF AirImageView::imagePoint(QPointF point) const {
    if (m_frame) {
        const auto src = sourceRect();
        for (const auto &box : m_boxes)
            if (!box.isEmpty() && box.contains(point))
                return src.topLeft() + (point - box.topLeft()) * (src.width() / box.width());
    }
    return {-1., -1.};
}

void AirImageView::constrain() {
    const double w = m_frame->field.width, h = m_frame->field.height;
    const double u = w / (2. * m_zoom), v = h / (2. * m_zoom);
    m_center = {std::clamp(m_center.x(), u, w - u), std::clamp(m_center.y(), v, h - v)};
}

void AirImageView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    m_boxes = {};
    if (!m_frame)
        return;
    const int modes[] = {m_mode == Compare ? Raw : m_mode, Background, m_enhanced ? Enhanced : Signed};
    const int n = m_mode == Compare ? 3 : 1;
    const auto src = sourceRect();
    for (int i = 0; i < n; ++i) {
        const int mode = modes[i];
        if (m_images[mode].isNull())
            m_images[mode] = raster(*m_frame, mode, m_scales[mode]);
        const double w = double(width()) / n;
        const QRectF cell(i * w, 0., w, height());
        if (i) {
            p.setPen(line);
            p.drawLine(cell.topLeft() + QPointF(0, 14), cell.bottomLeft() - QPointF(0, 14));
        }
        m_boxes[i] =
            panel(p, cell, *m_frame, mode, m_images[mode], m_scales[mode], src, m_markers, m_pixel, false);
    }
}

void AirImageView::wheelEvent(QWheelEvent *event) {
    const auto target = imagePoint(event->position());
    if (target.x() < 0. || !event->angleDelta().y()) {
        event->ignore();
        return;
    }
    const double old = m_zoom;
    const double limit =
        std::max(1., std::min(32., std::min(m_frame->field.width, m_frame->field.height) / 8.));
    m_zoom = std::clamp(old * std::pow(1.18, event->angleDelta().y() / 120.), 1., limit);
    m_center = target + (m_center - target) * (old / m_zoom);
    constrain();
    event->accept();
    update();
}

void AirImageView::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || m_zoom <= 1. || imagePoint(event->position()).x() < 0.)
        return;
    m_moving = true;
    m_anchor = m_center;
    m_press = event->position();
    setCursor(Qt::ClosedHandCursor);
}

void AirImageView::mouseReleaseEvent(QMouseEvent *) {
    m_moving = false;
    unsetCursor();
}

void AirImageView::mouseMoveEvent(QMouseEvent *event) {
    if (!m_frame)
        return;
    if (m_moving && !m_boxes[0].isEmpty()) {
        m_center = m_anchor - (event->position() - m_press) * (sourceRect().width() / m_boxes[0].width());
        constrain();
    }
    const auto v = imagePoint(event->position());
    const auto &f = m_frame->field;
    const int x = int(std::floor(v.x())), y = int(std::floor(v.y()));
    if (x >= 0 && y >= 0 && x < f.width && y < f.height) {
        m_pixel = {x, y};
        if (!m_moving)
            setCursor(Qt::CrossCursor);
        const int i = y * f.width + x;
        QString flag = f.invalid[i] ? tr("   异常像素") : f.excluded[i] ? tr("   保护区域") : QString();
        if (m_frame->learning && m_frame->learning->clippedHits[i])
            flag += tr("   疑似截顶 %1 帧").arg(m_frame->learning->clippedHits[i]);
        emit inspected(tr("x %1   y %2     原始 %3     本底 %4     净计数 %5%6")
                           .arg(x)
                           .arg(y)
                           .arg(m_frame->raw.values.at(i), 0, 'g', 8)
                           .arg(f.background[i], 0, 'f', 2)
                           .arg(f.net[i], 0, 'f', 2)
                           .arg(flag));
    } else {
        m_pixel = {-1, -1};
        if (!m_moving)
            unsetCursor();
        emit inspected({});
    }
    update();
}

void AirImageView::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        resetView();
}

void AirImageView::leaveEvent(QEvent *) {
    m_pixel = {-1, -1};
    emit inspected({});
    update();
}

QImage AirImageView::report(const QList<AirImagePtr> &scans) {
    if (scans.isEmpty())
        return {};
    constexpr int width = 2384, row = 732, margin = 34, top = 110;
    QImage output(width, top + row * int(scans.size()) + 63, QImage::Format_RGB32);
    output.fill(QColor("#f1f6fa"));
    QPainter p(&output);
    const auto scales = ranges(scans);
    const auto draw = [&](int y, const QString &s, int size, bool strong) {
        p.setFont(face(size, strong));
        p.setPen(strong ? ink : subtle);
        p.drawText(QRect(margin, y, width - margin * 2, size + 14), Qt::AlignVCenter | Qt::AlignLeft,
                   p.fontMetrics().elidedText(s, Qt::ElideMiddle, width - margin * 2));
    };
    draw(11, tr("去空气散射") + "    /    " + scans.first()->detector(), 34, true);
    draw(61, tr("探测器全场计数  ·  同列共用色标  ·  左上角为原点，横坐标 x 和纵坐标 y 均为像素编号"), 21,
         false);
    int y = top;
    for (const auto &scan : scans) {
        const auto &f = scan->field;
        draw(y,
             tr("%1    /    帧 %2–%3    /    %4 × %5 px    /    %6 个候选光斑")
                     .arg(QFileInfo(scan->file).completeBaseName())
                     .arg(scan->first())
                     .arg(scan->last())
                     .arg(f.width)
                     .arg(f.height)
                     .arg(f.spots.size()) +
                 "    /    " + methodName(scan->parameters.method) +
                 (scan->unchanged() ? tr(" · 暗通道全零，未扣除") : QString()),
             23, true);
        const QRectF src(0, 0, f.width, f.height);
        const double column = (width - 2. * margin + 12) / 4.;
        for (int mode = Raw; mode <= Enhanced; ++mode) {
            const QRectF cell(margin + column * (mode - 1), y + 48, column - 12, row - 78);
            p.fillRect(cell, Qt::white);
            panel(p, cell, *scan, mode, raster(*scan, mode, scales[mode]), scales[mode], src, false, {-1, -1},
                  true);
        }
        y += row;
    }
    draw(y - 6,
         std::any_of(scans.begin(), scans.end(), [](const auto &scan) { return bool(scan->learning); })
             ? tr("机器学习的定位增强图仅用于寻找光斑。积分使用带符号的净计数。没有独立空白时，估计本底可能含"
                  "样品信号。")
         : std::all_of(scans.begin(), scans.end(), [](const auto &scan) { return scan->unchanged(); })
             ? tr("暗通道均为零。原图与净图共用线性色标。增强图仅改变显示，不代表已扣除本底。")
             : tr("原始与本底采用线性色标。净图保留负值，增强图仅显示高斯平滑后的正值（σ = 1.6 "
                  "px）。两者均采用 "
                  "asinh 色标。"),
         20, false);
    return output;
}
