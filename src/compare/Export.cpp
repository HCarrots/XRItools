#include "Export.h"
#include "save/ConfigType.h"

#include <QCoreApplication>
#include <QImage>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSvgGenerator>
#include <QTextStream>
#include <algorithm>
#include <cmath>

namespace compare {
namespace {
constexpr double dpi = 300;
constexpr double inchesToMm = 25.4;
constexpr double aspect = .70;

QString field(QString text) {
    return text.replace('\t', ' ').replace('\r', ' ').replace('\n', ' ');
}

QString numeric(double value) {
    return std::isfinite(value) ? QString::number(value, 'g', 17) : QString{};
}

bool writeData(QIODevice &device, const EnergyGroup &group, const QVector<PreparedSeries> &curves) {
    QTextStream stream(&device);
    const auto format = ConfigDoc::info(ConfigDoc::Type::CompareSpectra);
    stream << "# schema\t" << format.name << '\t' << format.version << '\n'
           << "# group\t" << field(group.name) << '\n'
           << "# normalization\t" << modeKey(group.normalization.mode) << '\n'
           << "# window_eV\t" << numeric(group.window.low) << '\t' << numeric(group.window.high) << '\n'
           << "# columns use the union of native energy points; empty cells indicate unavailable samples\n"
           << "# series\tlabel\tchannel\tmode\twindow_min_eV\twindow_max_eV\tarea\tcoverage\tpercent\tstatus\n";
    QVector<double> unionEnergy;
    for (qsizetype i = 0; i < curves.size(); ++i) {
        const auto &curve = curves[i];
        const auto effective = curve.effective;
        const bool percent = effective.settings.mode == NormalizationMode::Area && effective.settings.percent;
        stream << "# " << i + 1 << '\t' << field(curve.style.displayName) << '\t' << field(curve.style.channel)
               << '\t' << modeKey(effective.settings.mode) << '\t' << numeric(effective.window.low)
               << '\t' << numeric(effective.window.high) << '\t'
               << (curve.normalized.coverage > 0 ? numeric(curve.normalized.area) : QString())
               << '\t' << numeric(curve.normalized.coverage) << '\t' << (percent ? 1 : 0)
               << '\t' << field(curve.error.isEmpty() ? curve.warnings.join(" / ") : curve.error) << '\n';
        unionEnergy += curve.energy;
    }
    std::sort(unionEnergy.begin(), unionEnergy.end());
    unionEnergy.erase(std::unique(unionEnergy.begin(), unionEnergy.end()), unionEnergy.end());
    stream << "energy";
    for (qsizetype i = 0; i < curves.size(); ++i) {
        const auto label = QString::number(i + 1) + '_' + field(curves[i].style.displayName);
        stream << '\t' << label << "_raw\t" << label << "_normalized";
    }
    stream << '\n';
    QVector<qsizetype> indices(curves.size(), 0);
    for (const double e : unionEnergy) {
        stream << numeric(e);
        for (qsizetype i = 0; i < curves.size(); ++i) {
            const auto &curve = curves[i];
            auto &index = indices[i];
            if (index < curve.energy.size() && curve.energy[index] == e) {
                const auto value = curve.normalized.values.isEmpty() ? QString() : numeric(curve.normalized.values[index]);
                stream << '\t' << numeric(curve.raw[index]) << '\t' << value;
                ++index;
            } else {
                stream << "\t\t";
            }
        }
        stream << '\n';
    }
    stream.flush();
    return stream.status() == QTextStream::Ok;
}

bool paint(QPaintDevice &device, const RootCanvas &canvas, QSizeF natural, QSize pixels) {
    QPainter painter;
    if (!painter.begin(&device))
        return false;
    painter.scale(pixels.width() / natural.width(), pixels.height() / natural.height());
    canvas.paintFigure(painter, natural);
    return painter.end();
}
} // namespace

QString exportBaseName(QString name) {
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]+"));
    static const QRegularExpression dots(QStringLiteral("[ .]+$"));
    name = name.trimmed().replace(forbidden, "_").left(90).remove(dots);
    return name.isEmpty() ? QStringLiteral("XRICompare") : name;
}

bool exportGroup(const QString &path, ExportFormat format, double widthMm, const EnergyGroup &group,
                 const RootCanvas &canvas, QString &error) {
    if (format != ExportFormat::Tsv && (!std::isfinite(widthMm) || widthMm < 30 || widthMm > 400)) {
        error = QCoreApplication::translate("CompareExport", "图幅宽度必须在 30 至 400 mm 之间。");
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }
    const double heightMm = widthMm * aspect;
    const double logicalWidth = std::max(430., widthMm / inchesToMm * 96.);
    const QSizeF logicalSize(logicalWidth, logicalWidth * aspect);
    const QSize pixels(qRound(widthMm / inchesToMm * dpi), qRound(heightMm / inchesToMm * dpi));
    bool ok = false;
    switch (format) {
    case ExportFormat::Png: {
        QImage image(pixels, QImage::Format_RGB32);
        image.setDotsPerMeterX(qRound(dpi / .0254));
        image.setDotsPerMeterY(qRound(dpi / .0254));
        ok = paint(image, canvas, logicalSize, pixels) && image.save(&file, "PNG");
        break;
    }
    case ExportFormat::Svg: {
        QSvgGenerator generator;
        generator.setOutputDevice(&file);
        generator.setResolution(int(dpi));
        generator.setSize(pixels);
        generator.setViewBox(QRect(QPoint{}, pixels));
        generator.setTitle(group.name);
        ok = paint(generator, canvas, logicalSize, pixels);
        break;
    }
    case ExportFormat::Pdf: {
        QPdfWriter pdf(&file);
        pdf.setResolution(int(dpi));
        pdf.setTitle(group.name);
        const QPageSize page(QSizeF(widthMm, heightMm), QPageSize::Millimeter, QString(), QPageSize::ExactMatch);
        pdf.setPageLayout(QPageLayout(page, QPageLayout::Portrait, QMarginsF{}, QPageLayout::Millimeter));
        ok = paint(pdf, canvas, logicalSize, pdf.pageLayout().paintRectPixels(int(dpi)).size());
        break;
    }
    case ExportFormat::Tsv:
        ok = writeData(file, group, canvas.curves());
        break;
    }
    if (!ok) {
        error = file.error() == QFileDevice::NoError ? QCoreApplication::translate("CompareExport", "无法生成导出文件。") : file.errorString();
        return false;
    }
    if (!file.commit()) {
        error = file.errorString();
        return false;
    }
    error.clear();
    return true;
}
} // namespace compare
