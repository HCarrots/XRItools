#include "AnalyzerGeometry.h"
#include "ImagingIO.h"
#include "QMerge.h"
#include "SpectrumProcessing.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>

namespace QMerge {
namespace {
using ImageUtil::fail;
QString tr(const char *s) {
    return QCoreApplication::translate("QMerge", s);
}
bool standard(const QFileInfo &f) {
    const auto name = f.fileName().toLower();
    return name == "spectra.h5" || name == "spectrum_all_data.txt" || name == "spectrum_data.txt";
}

struct Geometry {
    double q = NAN, dq = NAN, analyzerKev = NAN, angle = NAN;
    QString issue;
};
QMap<QString, Geometry> readGeometry(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(path + " · " + file.errorString());
    QTextStream stream(&file);
    const auto header = stream.readLine().trimmed().split('\t');
    const auto column = [&](const QString &name, const QString &alt) {
        return header.contains(name) ? header.indexOf(name) : header.indexOf(alt);
    };
    const auto label = header.indexOf("crystal"), add = header.indexOf("add");
    const auto q = column("q_ave_A^-1", "q_ave"), dq = column("dq_ave_A^-1", "dq_ave");
    const auto center = column("center_eV", "center"), angle = header.indexOf("two_theta_deg");
    if (label < 0 || q < 0)
        fail(tr("q 表须有 crystal 和 q_ave_A^-1（或 q_ave）列，使用制表符分隔。"));
    QMap<QString, Geometry> result;
    while (!stream.atEnd()) {
        const auto fields = stream.readLine().split('\t');
        const auto name = fields.value(label).trimmed();
        if (name.isEmpty())
            continue;
        if (result.contains(name)) {
            result[name].issue = tr("q 表重复");
            continue;
        }
        auto &g = result[name];
        if (add >= 0 && fields.value(add).trimmed() != "1") {
            g.issue = tr("q 表未启用");
            continue;
        }
        const auto number = [&](qsizetype i) {
            bool ok = false;
            const double value = fields.value(i).toDouble(&ok);
            return ok && std::isfinite(value) ? value : double(NAN);
        };
        g.q = number(q);
        g.dq = number(dq);
        g.analyzerKev = number(center) / 1000.;
        g.angle = number(angle);
        if (!(g.q >= 0.))
            g.issue = tr("无有效 q");
    }
    return result;
}
QJsonObject readInfo(const QDir &directory) {
    QFile file(directory.filePath("spectrum_info.json"));
    if (!file.exists())
        return {};
    if (!file.open(QIODevice::ReadOnly))
        fail(file.errorString());
    const auto document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        fail(tr("无法解析同目录的 spectrum_info.json。"));
    return document.object();
}

void metadata(Source &src, const QJsonObject &info, const QJsonObject &embedded) {
    const auto field = [&](const QString &key) {
        return embedded.value(key).toString(info.value(key).toString()).trimmed();
    };
    src.sample = field("sample_name");
    src.measurement = field("edge_group");
    const QString element = field("target_element"), shell = field("target_shell");
    if (!element.isEmpty() && !shell.isEmpty())
        src.edge = element + "_" + shell;
    src.angles = embedded.value("module_angles_degrees").toObject(info["module_angles_degrees"].toObject());
    if (info["normalize_xrs"].isBool()) {
        const auto unit =
            info["normalize_xrs"].toBool() ? QStringLiteral("Intensity / |I0|") : QStringLiteral("Counts");
        if (!src.unit.isEmpty() && src.unit != unit)
            fail(tr("谱文件与同目录的 I₀ 归一化记录不一致。"));
        src.unit = unit;
    }
    QStringList names;
    const auto records = info["scans"].toArray();
    for (const auto &scan : records)
        names.append(scan.toObject()["file"].toString());
    if (src.scans.isEmpty())
        src.scans = names;
    if (!src.hasCorrected && info["combination"].toString().contains("sum over scans") && !names.isEmpty() &&
        src.scans == names)
        src.summedScans = int(names.size());
    if (embedded["summed_scan_count"].toInt() > 0)
        src.summedScans = embedded["summed_scan_count"].toInt();
}

void attachGeometry(Crystal &c, const QMap<QString, Geometry> &table, const Source &src,
                    const QJsonObject &info, bool embedded) {
    const auto found = table.constFind(c.label);
    if (found != table.cend()) {
        const auto &g = found.value();
        c.issue = g.issue;
        if (std::isfinite(c.q) && std::isfinite(g.q) && std::abs(c.q - g.q) > 1.e-5)
            fail(tr("%1 在谱文件和 q 表中的 q 不一致，请检查角度设置。").arg(c.label));
        if (!std::isfinite(c.q))
            c.q = g.q;
        if (std::isfinite(g.dq))
            c.dq = g.dq;
        if (!std::isfinite(c.analyzerKev))
            c.analyzerKev = g.analyzerKev;
        if (!std::isfinite(c.angleDeg))
            c.angleDeg = g.angle;
        const auto module = AnalyzerGeometry::moduleForCrystal(c.label);
        const double pitch = info["module_pitch_degrees"].toDouble(NAN);
        if (!std::isfinite(c.angleDeg) && src.angles[module].isDouble() && std::isfinite(pitch))
            c.angleDeg = AnalyzerGeometry::scatteringRadians(c.label, src.angles[module].toDouble(), pitch) *
                         (180. / 3.14159265358979323846);
    } else if (!src.input.geometryPath.isEmpty() || (!embedded && !src.geometryFile.isEmpty())) {
        c.issue = tr("q 表缺少此晶体");
    }
    if (c.issue.isEmpty() && !std::isfinite(c.q) && c.hasGeometry() &&
        c.analyzerKev + src.energy.first() / 1000. > 0.) {
        c.q = 0.;
        for (double e : src.energy)
            c.q += c.qAt(e) / src.energy.size();
    }
    if (c.issue.isEmpty() && (!std::isfinite(c.q) || c.q < 0.))
        c.issue = tr("无有效 q");
}
} // namespace

QString resolvePath(const QString &path) {
    const QFileInfo f(path);
    if (f.isDir() || f.fileName().compare("spectrum_data.txt", Qt::CaseInsensitive) == 0) {
        const auto dir = f.isDir() ? QDir(path) : f.dir();
        for (const auto *name : {"spectra.h5", "spectrum_all_data.txt"})
            if (QFileInfo(dir.filePath(name)).isFile())
                return dir.absoluteFilePath(name);
    }
    return f.absoluteFilePath();
}
QString sourceKey(const QString &path) {
    const QFileInfo f(resolvePath(path));
    const auto canonical = f.canonicalFilePath();
    const QFileInfo file(canonical.isEmpty() ? f.absoluteFilePath() : canonical);
    // Raw HDF5, full text matrix and directory are the same observation.
    auto key = standard(file) ? file.dir().absoluteFilePath("spectra.h5") : file.absoluteFilePath();
#ifdef Q_OS_WIN
    key = key.toCaseFolded();
#endif
    return key;
}

Source read(const Input &input) {
    Source src;
    src.input = input;
    const QFileInfo f(resolvePath(input.path));
    src.input.path = f.absoluteFilePath();
    if (!f.isFile())
        fail(tr("找不到逐晶体谱，请选择含 spectra.h5 或 spectrum_all_data.txt 的结果目录。"));
    src.name = standard(f) ? f.dir().dirName() : f.completeBaseName();
    const auto suffix = f.suffix().toLower();
    const bool text = suffix == "txt" || suffix == "tsv";
    SpectrumHdfLayout layout;
    layout.companionGeometry = false; // No inference of two-theta from q for q(E).
    QJsonObject embedded;
    if (text) {
        QFile file(f.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly))
            fail(file.errorString());
        const auto header = QString::fromUtf8(file.readLine()).trimmed().split('\t');
        const auto has = [&](const QString &field) {
            return std::any_of(header.cbegin(), header.cend(),
                               [&](const auto &h) { return h.endsWith(field); });
        };
        src.hasCorrected = has("_corrected");
        if (has("_input"))
            layout.textSuffix = "_input";
        else if (src.hasCorrected)
            fail(tr("近边表缺少逐晶体 _input 列，请使用第 8 步的完整导出。"));
    } else {
        if (suffix != "h5" && suffix != "hdf5" && suffix != "nxs")
            fail(tr("请选择 XRI 的逐晶体 HDF5 或制表符文本。"));
        ImagingH5 hdf(f.absoluteFilePath());
        if (!hdf.contains(layout.energy) || !hdf.contains(layout.labels) || !hdf.contains(layout.intensity))
            fail(tr("缺少逐晶体谱矩阵，请先在谱学第 5 或第 8 步导出。"));
        src.hasCorrected = hdf.contains("/entry/spectrum/corrected");
        if (hdf.contains("/entry/spectrum/processing_json"))
            embedded = QJsonDocument::fromJson(hdf.text("/entry/spectrum/processing_json").toUtf8()).object();
        if (hdf.contains("/entry/spectrum/source_files"))
            src.scans = hdf.strings("/entry/spectrum/source_files", 65536);
        if (hdf.contains("/entry/spectrum/intensity_unit"))
            src.unit = hdf.text("/entry/spectrum/intensity_unit").trimmed();
    }
    const auto data = SpectrumProcessing::load(src.input.path, layout);
    src.energy = data.energyEv;
    ProcessedSpectrum corrected;
    if (src.hasCorrected) {
        layout.intensity = "/entry/spectrum/corrected";
        layout.textSuffix = "_corrected";
        corrected = SpectrumProcessing::load(src.input.path, layout);
        if (corrected.energyEv != src.energy || corrected.crystals.keys() != data.crystals.keys())
            fail(tr("输入强度和扣背景谱的晶体或能量轴不一致。"));
    }
    const bool hasQ = std::any_of(data.geometry.cbegin(), data.geometry.cend(),
                                  [](const auto &g) { return std::isfinite(g.qMean); });
    src.geometryFile = input.geometryPath;
    if (src.geometryFile.isEmpty() && (standard(f) || !hasQ)) {
        const auto candidate = f.dir().filePath("spectrum_rois.txt");
        if (QFileInfo(candidate).isFile())
            src.geometryFile = candidate;
    }
    QMap<QString, Geometry> table;
    if (!src.geometryFile.isEmpty())
        table = readGeometry(src.geometryFile);
    QJsonObject info;
    if (standard(f) || (!src.geometryFile.isEmpty() && QFileInfo(src.geometryFile).dir() == f.dir()))
        info = readInfo(f.dir());
    metadata(src, info, embedded);
    // An explicitly linked table may be in the raw result folder while a
    // near-edge export lives elsewhere. Reuse geometry, never intensity scaling.
    const QFileInfo geometryFile(src.geometryFile);
    if (geometryFile.fileName() == "spectrum_rois.txt" && geometryFile.dir() != f.dir()) {
        const auto companion = readInfo(geometryFile.dir());
        Source origin;
        metadata(origin, companion, {});
        if ((!origin.sample.isEmpty() && !src.sample.isEmpty() &&
             origin.sample.compare(src.sample, Qt::CaseInsensitive) != 0) ||
            (!origin.edge.isEmpty() && !src.edge.isEmpty() && origin.edge != src.edge))
            fail(tr("关联的 q 表与谱文件记录的样品或吸收边不符。"));
        if (src.angles.isEmpty())
            src.angles = origin.angles;
        if (src.sample.isEmpty())
            src.sample = origin.sample;
        if (src.edge.isEmpty())
            src.edge = origin.edge;
        if (src.measurement.isEmpty())
            src.measurement = origin.measurement;
        info["module_pitch_degrees"] = companion["module_pitch_degrees"];
    }
    if (!standard(f) && !src.geometryFile.isEmpty())
        src.warnings.append(tr("请确认关联的 q 表来自该谱的同一角度设置。"));
    static const QRegularExpression single("^([A-Za-z]{2}-[A-E][123])_data$");
    const auto singleMatch = single.match(f.completeBaseName());
    for (auto it = data.crystals.cbegin(); it != data.crystals.cend(); ++it) {
        Crystal c;
        c.label = it.key() == "Intensity" && singleMatch.hasMatch() ? singleMatch.captured(1) : it.key();
        c.intensity = it.value();
        c.corrected = corrected.crystals.value(it.key());
        const auto g = data.geometry.value(it.key());
        c.q = g.qMean;
        c.dq = embedded.value("crystal_dq_inv_angstrom").toObject().value(c.label).toDouble(NAN);
        c.analyzerKev = g.analyzerKev;
        c.angleDeg = g.angleDeg;
        attachGeometry(c, table, src, info, std::isfinite(g.qMean));
        src.crystals.append(std::move(c));
    }
    if (std::none_of(src.crystals.cbegin(), src.crystals.cend(),
                     [](const Crystal &c) { return c.issue.isEmpty(); }))
        src.error = tr("没有可用的逐晶体 q。请关联同状态的 spectrum_rois.txt，或导入带 q 的逐晶体 HDF5。");
    return src;
}
} // namespace QMerge
