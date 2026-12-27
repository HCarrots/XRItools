#include "Save.h"
#include "SpectrumPlot.h"
#include "UiTheme.h"
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIODevice>
#include <QMessageBox>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <QPicture>
#include <QToolTip>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
constexpr int canvas = 840;
constexpr int left = 80, right = canvas - 28;
constexpr double paperWidthMm = 180.;
constexpr int dpi = 300;
} // namespace

// Recompose from the traces and the active axis limits. This keeps text and
// paths vector-based for PDF and omits transient highlights and UI controls.
QPicture SpectrumPlot::figure() const {
    QPicture picture;
    if (!m_hasData || m_style != Style::Spectroscopy)
        return picture;
    QPainter p(&picture);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor ink("#213750");
    int y = 14;
    if (!m_title.isEmpty()) {
        auto title = UiTheme::font(11);
        title.setWeight(QFont::DemiBold);
        p.setFont(title);
        p.setPen(ink);
        QRectF used;
        p.drawText(QRectF(18, y, canvas - 36, 500), Qt::AlignLeft | Qt::TextWrapAnywhere, m_title, &used);
        y += qCeil(used.height()) + 6;
    }
    const auto legend = [&](bool detail) {
        p.setFont(UiTheme::font(9));
        const auto fm = p.fontMetrics();
        const auto hint = detail ? tr("独立纵轴") : QString{};
        const int end = right - (detail ? fm.horizontalAdvance(hint) + 24 : 0);
        int x = left;
        if (m_showLegend) {
            for (int k = 0; k < m_curves.size(); ++k) {
                if (inDetail(k) != detail || !m_valid[k] || !curveVisible(k))
                    continue;
                const auto &curve = m_curves[k];
                const auto text = fm.elidedText(curve.name, Qt::ElideMiddle, end - left - 49);
                const int w = fm.horizontalAdvance(text) + 49;
                if (x > left && x + w > end) {
                    x = left;
                    y += 22;
                }
                p.save();
                p.translate(x, y + 2);
                drawKey(p, curve, k);
                p.restore();
                p.setPen(ink);
                p.drawText(QRectF(x + 31, y, w - 31, 21), Qt::AlignLeft | Qt::AlignVCenter, text);
                x += w;
            }
        }
        if (detail) {
            p.setPen(QColor("#40556e"));
            p.drawText(QRectF(end, y, right - end, 21), Qt::AlignRight | Qt::AlignVCenter, hint);
        }
        const auto view = panelView(detail);
        const double peak = std::max(std::abs(view.top()), std::abs(view.bottom()));
        if (m_showLegend || detail || peak >= 1e5 || peak < .01)
            y += 32;
        else
            y += 10;
    };
    legend(false);
    const int top = y;
    const int mainHeight = m_split ? 294 : 420;
    drawSpectrumPanel(p, false, QRectF(left, y, right - left, mainHeight), canvas, false);
    y += mainHeight;
    if (m_split) {
        y += 14;
        legend(true);
        drawSpectrumPanel(p, true, QRectF(left, y, right - left, 180), canvas, false);
        y += 180;
    }
    p.setFont(UiTheme::font(10));
    p.setPen(ink);
    p.translate(16, (top + y) * .5);
    p.rotate(-90);
    p.drawText(QRectF((top - y) * .5, -12, y - top, 24), Qt::AlignCenter, m_yLabel);
    p.end();
    picture.setBoundingRect({0, 0, canvas, y + 62});
    return picture;
}

QImage SpectrumPlot::figureImage() const {
    const auto picture = figure();
    if (picture.isNull())
        return {};
    const double scale = paperWidthMm * dpi / (25.4 * canvas);
    QImage image(picture.boundingRect().size() * scale, QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.scale(scale * picture.logicalDpiX() / image.logicalDpiX(),
                  scale * picture.logicalDpiY() / image.logicalDpiY());
    painter.drawPicture(0, 0, picture);
    painter.end();
    image.setDotsPerMeterX(qRound(dpi / .0254));
    image.setDotsPerMeterY(qRound(dpi / .0254));
    return image;
}

bool SpectrumPlot::writeFigurePdf(QIODevice &output) const {
    const auto picture = figure();
    if (picture.isNull() || !output.isWritable())
        return false;
    QPdfWriter pdf(&output);
    pdf.setTitle(m_title);
    pdf.setResolution(600);
    const QSizeF mm(paperWidthMm, paperWidthMm * picture.height() / canvas);
    const QPageSize page(mm, QPageSize::Millimeter, {}, QPageSize::ExactMatch);
    if (!pdf.setPageLayout(QPageLayout(page, QPageLayout::Portrait, QMarginsF{}, QPageLayout::Millimeter)))
        return false;
    QPainter p;
    if (!p.begin(&pdf))
        return false;
    p.fillRect(QRect(0, 0, pdf.width(), pdf.height()), Qt::white);
    const double scale = double(pdf.width()) / canvas;
    p.scale(scale * picture.logicalDpiX() / pdf.logicalDpiX(),
            scale * picture.logicalDpiY() / pdf.logicalDpiY());
    p.drawPicture(0, 0, picture);
    return p.end();
}

void SpectrumPlot::copyFigure() {
    const auto image = figureImage();
    if (image.isNull()) {
        QMessageBox::warning(this, tr("复制高清谱图"), tr("无法生成谱图。"));
        return;
    }
    QGuiApplication::clipboard()->setImage(image);
    QToolTip::showText(mapToGlobal(QPoint(12, 24)), tr("已复制高清谱图"), this);
}

void SpectrumPlot::saveFigure(bool pdf) {
    const auto suffix = pdf ? QStringLiteral("pdf") : QStringLiteral("png");
    const auto name = SavePaths::token(m_title, 64);
    const auto fileName = (name.isEmpty() ? QStringLiteral("spectrum") : name + "_spectrum") + "." + suffix;
    const auto root = SavePaths::outputRoot();
    const auto suggestion = root.isEmpty() ? fileName : QDir(root).filePath(fileName);
    const auto title = pdf ? tr("导出矢量谱图为 PDF…") : tr("导出谱图为 PNG…");
    const auto path =
        SavePaths::manualFile(this, title, pdf ? "PDF (*.pdf)" : "PNG (*.png)", suggestion, suffix);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().compare(suffix, Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, title, tr("请选择扩展名为 .%1 的文件。").arg(suffix));
        return;
    }
    try {
        FileCommit::replaceFile(path, [&](QIODevice &output) {
            if (pdf ? !writeFigurePdf(output) : !figureImage().save(&output, "PNG"))
                throw std::runtime_error(tr("无法生成谱图。").toStdString());
        });
    } catch (const std::exception &e) {
        QMessageBox::warning(this, title, QString::fromUtf8(e.what()));
    }
}
