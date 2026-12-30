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
#include <vector>
#include <memory>
#include <functional>

namespace compare {
namespace {
constexpr double inchesToMm = 25.4;
constexpr double aspect = .70;

QString field(QString text) {
    return text.replace('\t', ' ').replace('\r', ' ').replace('\n', ' ');
}

QString numeric(double value) {
    return std::isfinite(value) ? QString::number(value, 'g', 17) : QString{};
}

void writeSource(QTextStream &stream, qsizetype number, const SpectrumSeries &series) {
    const auto flag = [](std::optional<bool> value) {
        return value ? QString::number(*value ? 1 : 0) : QString{};
    };
    const SourceSnapshot empty;
    const auto &source = series.source ? *series.source : empty;
    stream << "# source\t" << number
           << "\tpath\t" << field(series.sourcePath.isEmpty() ? source.path : series.sourcePath)
           << "\tchannel\t" << field(series.channel)
           << "\tscans\t" << field(source.scans.join(","))
           << "\tmodule\t" << field(source.module)
           << "\tcrystal\t" << field(source.crystal)
           << "\tq_ave_A^-1\t" << (source.q ? numeric(*source.q) : QString{})
           << "\tdq_ave_A^-1\t" << (source.dq ? numeric(*source.dq) : QString{})
           << "\tnormalize_xrs\t" << flag(source.normalizeXrs)
           << "\tnormalize_elastic\t" << flag(source.normalizeElastic)
           << "\tid\t" << field(series.id) << '\n';
}

bool writeData(QIODevice &device, const EnergyGroup &group, const QVector<PreparedSeries> &curves) {
    QTextStream stream(&device);
    const bool withReference = usesReference(group.comparison.mode);
    const auto comparison = comparisonKey(group.comparison.mode);
    const auto format = ConfigDoc::info(ConfigDoc::Type::CompareSpectra);
    stream << "# schema\t" << format.name << '\t' << format.version << '\n'
           << "# group\t" << field(group.name) << '\n'
           << "# normalization\t" << modeKey(group.normalization.mode) << '\n'
           << "# window_eV\t" << numeric(group.window.low) << '\t' << numeric(group.window.high) << '\n'
           << "# comparison\t" << comparison << '\n';
    if (withReference)
        stream << "# reference\t" << field(group.comparison.reference) << '\t' << field(referenceLabel(group)) << '\n';
    stream << "# columns use the union of native energy points; empty cells indicate unavailable samples\n"
           << "# series\tlabel\tchannel\tmode\twindow_min_eV\twindow_max_eV\tarea\tcoverage\tpercent\tstatus\n";
    QVector<double> unionEnergy;
    for (qsizetype i = 0; i < curves.size(); ++i) {
        const auto &curve = curves[i];
        const auto &effective = curve.effective;
        const bool percent = effective.settings.mode == NormalizationMode::Area && effective.settings.percent;
        stream << "# " << i + 1 << '\t' << field(curve.style.displayName) << '\t' << field(curve.style.channel)
               << '\t' << modeKey(effective.settings.mode) << '\t' << numeric(effective.window.low)
               << '\t' << numeric(effective.window.high) << '\t'
               << (curve.normalized.coverage > 0 ? numeric(curve.normalized.area) : QString())
               << '\t' << numeric(curve.normalized.coverage) << '\t' << (percent ? 1 : 0)
               << '\t' << field(curve.error.isEmpty() ? curve.warnings.join(" / ") : curve.error) << '\n';
        writeSource(stream, i + 1, curve.style);
        if (curve.style.energyShiftEv != 0.)
            stream << "# energy_shift_eV\t" << i + 1 << '\t' << numeric(curve.style.energyShiftEv) << '\n';
        if (curve.style.smoothingWindow)
            stream << "# smoothing\t" << i + 1 << "\tSavitzky-Golay\twindow_points\t" << curve.style.smoothingWindow
                   << "\torder\t" << curve.style.smoothingOrder << "\tbefore_normalization\n";
        if (effective.settings.jump()) {
            const auto pre = effective.settings.preRange(effective.window);
            const auto post = effective.settings.postRange(effective.window);
            const bool fitted = effective.settings.mode == NormalizationMode::EdgeJump;
            stream << (fitted ? "# edge-fit\t" : "# edge-jump\t") << i + 1
                   << "\tpre_eV\t" << numeric(pre.low) << '\t' << numeric(pre.high)
                   << "\tpost_eV\t" << numeric(post.low) << '\t' << numeric(post.high);
            if (fitted) {
                const auto &settings = effective.settings;
                stream << "\tsampling\t" << (settings.larchSampling ? "larch" : "closed")
                       << "\te0_mode\t" << (settings.e0 ? "fixed" : "auto")
                       << "\tpost_order_mode\t" << (settings.postOrder ? QString::number(*settings.postOrder) : "auto")
                       << "\tnpre\t1\tnvict\t0";
                if (const auto &fit = curve.normalized.fit) {
                    stream << "\te0_eV\t" << numeric(fit->e0) << "\tnnorm\t" << fit->order
                           << "\tpre_points\t" << fit->preCount << "\tpost_points\t" << fit->postCount
                           << "\tpre_at_e0\t" << numeric(fit->preAtE0) << "\tpost_at_e0\t" << numeric(fit->post(fit->e0))
                           << "\tpre_slope\t" << numeric(fit->preSlope)
                           << "\tresidual_slope\t" << numeric(fit->slope)
                           << "\tresidual_quadratic\t" << numeric(fit->curvature)
                           << "\tpost_linear_drift\t" << numeric(fit->postDrift)
                           << "\tpre_first_eV\t" << numeric(fit->preSamples.low)
                           << "\tpre_last_eV\t" << numeric(fit->preSamples.high)
                           << "\tpost_first_eV\t" << numeric(fit->postSamples.low)
                           << "\tpost_last_eV\t" << numeric(fit->postSamples.high)
                           << "\tfitted_step\t" << numeric(fit->jump);
                } else if (settings.e0) {
                    stream << "\te0_eV\t" << numeric(*settings.e0);
                }
            } else {
                stream << "\tpre_mean\t" << numeric(curve.normalized.preMean)
                       << "\tpost_mean\t" << numeric(curve.normalized.postMean);
            }
            stream << "\tjump\t" << (curve.normalized.values.isEmpty() ? QString() : numeric(curve.normalized.divisor))
                   << '\n';
        }
        unionEnergy += curve.energy;
    }
    std::sort(unionEnergy.begin(), unionEnergy.end());
    unionEnergy.erase(std::unique(unionEnergy.begin(), unionEnergy.end()), unionEnergy.end());
    stream << "energy";
    for (qsizetype i = 0; i < curves.size(); ++i) {
        const auto label = QString::number(i + 1) + '_' + field(curves[i].style.displayName);
        if (curves[i].style.energyShiftEv != 0.)
            stream << '\t' << label << "_source_energy_eV";
        stream << '\t' << label << "_raw";
        if (curves[i].style.smoothingWindow)
            stream << '\t' << label << "_smoothed";
        stream << '\t' << label << "_normalized";
        if (withReference)
            stream << '\t' << label << '_' << comparison;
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
                if (curve.style.energyShiftEv != 0.)
                    stream << '\t' << numeric(curve.originalEnergy.at(index));
                stream << '\t' << numeric(curve.raw[index]);
                if (curve.style.smoothingWindow)
                    stream << '\t' << (index < curve.smoothed.size() ? numeric(curve.smoothed[index]) : QString{});
                stream << '\t' << value;
                if (withReference)
                    stream << '\t' << (index < curve.compared.size() ? numeric(curve.compared[index]) : QString{});
                ++index;
            } else {
                stream << (withReference ? "\t\t\t" : "\t\t");
                if (curve.style.energyShiftEv != 0.)
                    stream << '\t';
                if (curve.style.smoothingWindow)
                    stream << '\t';
            }
        }
        stream << '\n';
    }
    stream.flush();
    return stream.status() == QTextStream::Ok;
}

using Draw = std::function<void(QPainter &, QSizeF)>;
bool paint(QPaintDevice &device, const Draw &draw, QSizeF natural, QSize pixels) {
    QPainter painter;
    if (!painter.begin(&device))
        return false;
    painter.scale(pixels.width() / natural.width(), pixels.height() / natural.height());
    draw(painter, natural);
    return painter.end();
}
} // namespace

FigureSize figureSize(double widthMm, const FigureOptions &options) {
    const QSizeF mm(widthMm, options.heightMm > 0 ? options.heightMm : widthMm * aspect);
    // The canvas uses a 14-unit tick font. Map those units to physical points
    // before choosing the raster resolution, also for the live vector preview.
    return {mm, mm * (72. * 14. / (inchesToMm * options.fontPt)),
            (mm * (options.dpi / inchesToMm)).toSize()};
}

static bool writeFigure(const QString &path, ExportFormat format, const QString &title,
                        QSizeF millimeters, QSizeF logicalSize, int dpi, const Draw &draw,
                        const std::function<bool(QIODevice &)> &data, QString &error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }
    const QSize pixels(qRound(millimeters.width() / inchesToMm * dpi),
                       qRound(millimeters.height() / inchesToMm * dpi));
    bool ok = false;
    switch (format) {
    case ExportFormat::Png: {
        QImage image(pixels, QImage::Format_RGB32);
        if (image.isNull())
            break;
        image.setDotsPerMeterX(qRound(dpi / .0254));
        image.setDotsPerMeterY(qRound(dpi / .0254));
        ok = paint(image, draw, logicalSize, pixels) && image.save(&file, "PNG");
        break;
    }
    case ExportFormat::Svg: {
        QSvgGenerator generator;
        generator.setOutputDevice(&file);
        generator.setResolution(int(dpi));
        generator.setSize(pixels);
        generator.setViewBox(QRect(QPoint{}, pixels));
        generator.setTitle(title);
        ok = paint(generator, draw, logicalSize, pixels);
        break;
    }
    case ExportFormat::Pdf: {
        QPdfWriter pdf(&file);
        pdf.setResolution(int(dpi));
        pdf.setTitle(title);
        const QPageSize page(millimeters, QPageSize::Millimeter, QString(), QPageSize::ExactMatch);
        pdf.setPageLayout(QPageLayout(page, QPageLayout::Portrait, QMarginsF{}, QPageLayout::Millimeter));
        ok = paint(pdf, draw, logicalSize, pdf.pageLayout().paintRectPixels(int(dpi)).size());
        break;
    }
    case ExportFormat::Tsv:
        ok = data && data(file);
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

QString exportBaseName(QString name) {
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\|?*\x00-\x1f]+"));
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
    if (format != ExportFormat::Tsv && !group.figure.valid()) {
        error = QCoreApplication::translate("CompareExport", "导出图参数无效。");
        return false;
    }
    const auto dimensions = format == ExportFormat::Tsv ? FigureSize{} : figureSize(widthMm, group.figure);
    if (format != ExportFormat::Tsv && !dimensions.readable()) {
        error = QCoreApplication::translate("CompareExport", "图幅太小，请增大图宽、图高或减小字号。");
        return false;
    }
    // Batch export bypasses the preview. Do not silently truncate the title.
    if (format != ExportFormat::Tsv && !canvas.titleFits(dimensions.logical)) {
        error = QCoreApplication::translate("compare::ProjectWindow", "标题过长。请缩短英文标题、增大图宽或减小字号。");
        return false;
    }
    return writeFigure(path, format, figureTitle(group), dimensions.mm, dimensions.logical, group.figure.dpi,
        [&canvas](QPainter &p, QSizeF size) { canvas.paintFigure(p, size); },
        [&group, &canvas](QIODevice &file) { return writeData(file, group, canvas.curves()); }, error);
}

bool exportOverview(const QString &path, ExportFormat format, const QList<EnergyGroup> &groups,
                    const QHash<QString, SpectrumFile> &files, QString &error) {
    if (groups.isEmpty() || format == ExportFormat::Tsv)
        return false;
    std::vector<std::unique_ptr<RootCanvas>> charts;
    for (const auto &group : groups) {
        auto chart = std::make_unique<RootCanvas>();
        chart->setData(group, prepare(group, files));
        charts.push_back(std::move(chart));
    }
    constexpr double width = 480, rowHeight = 365;
    const double logicalHeight = rowHeight * std::ceil(groups.size() / 2.);
    // Retain the two-column grid while capping the output dimensions for large projects.
    const auto ratio = logicalHeight / (2 * width);
    const double mm = std::min(177.8, 520. / ratio);
    const auto paint = [&](QPainter &p, QSizeF logical) {
        p.fillRect(QRectF(QPointF{}, logical), Qt::white);
        for (qsizetype i = 0; i < groups.size(); ++i) {
            const double x = i % 2 * width, y = i / 2 * rowHeight;
            p.save();
            p.translate(x, y);
            charts[size_t(i)]->paintOverview(p, {width, rowHeight});
            p.restore();
        }
    };
    return writeFigure(path, format, QStringLiteral("Energy groups"),
                       {mm, mm * ratio}, {2 * width, logicalHeight}, 300, paint, {}, error);
}
} // namespace compare
