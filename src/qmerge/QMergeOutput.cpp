#include "ImagingIO.h"
#include "QMerge.h"
#include "Save.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>
#include <algorithm>
#include <limits>

namespace QMerge {
namespace {
QString field(QString value) {
    return value.replace('\t', ' ').replace('\n', ' ').replace('\r', ' ');
}
template <typename Writer> void table(const QString &path, Writer write) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        ImageUtil::fail(f.errorString());
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setLocale(QLocale::c());
    out.setRealNumberPrecision(std::numeric_limits<double>::max_digits10);
    write(out);
    out.flush();
    if (out.status() != QTextStream::Ok || !f.flush())
        ImageUtil::fail(f.errorString());
}
QJsonObject provenance(const QVector<Source> &sources, const Result &result) {
    auto obj = parameters(sources, result.options);
    obj["intensity_unit"] = result.unit;
    obj["warnings"] = QJsonArray::fromStringList(result.warnings);
    obj["q_assignment"] = "left-closed, right-open, final upper edge inclusive";
    obj["energy_grid"] =
        result.options.energyStep > 0. ? "uniform from common minimum" : "coarsest native grid";
    obj["energy_interpolation"] = "linear within common interval, no NaN or >3 median-step bridges";
    obj["q_interpolation"] =
        "bounded linear between effective q at the same loss, estimates stored separately";
    obj["spread"] =
        "sample standard deviation of contributing settings or crystals, not uncertainty of the mean";
    obj["cell_status"] = "0 missing, 1 one crystal, 2 overlapping crystals, 3 q estimate only";
    auto items = obj["sources"].toArray();
    for (int i = 0; i < sources.size(); ++i) {
        const auto &src = sources[i];
        auto item = items[i].toObject();
        item["setting"] = i + 1;
        item["sample_name"] = src.sample;
        item["edge"] = src.edge;
        item["measurement"] = src.measurement;
        item["unit"] = src.unit;
        item["geometry_file"] = src.geometryFile;
        item["module_angles_degrees"] = src.angles;
        item["source_scans"] = QJsonArray::fromStringList(src.scans);
        item["summed_scans"] = src.summedScans;
        item["has_corrected"] = src.hasCorrected;
        items[i] = item;
    }
    obj["sources"] = items;
    return obj;
}

void writeHdf(const QString &path, const Result &r, const QJsonObject &record, const std::atomic_bool &stop) {
    ImagingH5 h5(path, true, ConfigDoc::Type::QMerge);
    const QString root = "/entry/q_merge/";
    const auto n = r.energy.size(), m = r.bins.size();
    QVector<double> centers, edges;
    for (const auto &bin : r.bins) {
        centers.append(bin.center());
        edges.append(bin.low);
    }
    edges.append(r.bins.last().high);
    h5.write(root + "energy_transfer_ev", {quint64(n)}, r.energy.constData());
    h5.write(root + "q_center_inv_angstrom", {quint64(m)}, centers.constData());
    h5.write(root + "q_edges_inv_angstrom", {quint64(m + 1)}, edges.constData());
    const QVector<quint64> shape{quint64(m), quint64(n)};
    const auto real = [&](const QString &name, double Cell::*field) {
        ImageUtil::cancel(stop);
        QVector<double> data;
        data.reserve(n * m);
        for (const auto &b : r.bins)
            for (const auto &cell : b.cells)
                data.append(cell.*field);
        h5.write(root + name, shape, data.constData());
    };
    const auto integer = [&](const QString &name, auto getter) {
        ImageUtil::cancel(stop);
        QVector<quint64> data;
        data.reserve(n * m);
        for (const auto &b : r.bins)
            for (const auto &cell : b.cells)
                data.append(quint64(getter(cell)));
        h5.writeUInt(root + name, shape, data.constData());
    };
    real("measured", &Cell::measured);
    real("estimated", &Cell::estimate);
    real("effective_q_inv_angstrom", &Cell::effectiveQ);
    real("sample_stddev", &Cell::spread);
    integer("crystal_count", [](const Cell &v) { return v.crystals; });
    integer("setting_count", [](const Cell &v) { return v.settings; });
    integer("status", [](const Cell &v) { return v.status(); });
    integer("occupied", [](const Cell &v) { return v.occupied; });
    h5.scales(root + "measured", {root + "q_center_inv_angstrom", root + "energy_transfer_ev"});
    h5.attributes(root.chopped(1), {{"axes", "q,energy_transfer_ev"},
                                    {"intensity_unit", r.unit},
                                    {"cell_status", record["cell_status"]}});
    h5.writeText(root + "processing_json",
                 QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact)));
}
} // namespace

QJsonObject parameters(const QVector<Source> &sources, const Settings &s) {
    QJsonArray inputs;
    for (const auto &source : sources) {
        const auto &input = source.input;
        auto excluded = input.excluded.values();
        excluded.sort();
        inputs.append(QJsonObject{{"path", input.path},
                                  {"geometry_table", input.geometryPath},
                                  {"enabled", input.enabled},
                                  {"scale", input.scale},
                                  {"excluded_crystals", QJsonArray::fromStringList(excluded)}});
    }
    return {{"sources", inputs},
            {"q_min", s.lower},
            {"q_max", s.upper},
            {"q_width", s.width},
            {"auto_range", s.autoRange},
            {"shift_edges", s.shiftEdges},
            {"pointwise_q", s.pointwise},
            {"energy_step_ev", s.energyStep},
            {"signal", s.signal == Signal::Auto    ? "auto"
                       : s.signal == Signal::Input ? "input"
                                                   : "corrected"},
            {"equal_settings", s.equalSettings},
            {"divide_by_scan_count", s.perScan},
            {"max_empty_bins", s.maxGap}};
}

void save(const QString &directory, const QVector<Source> &sources, const Result &r,
          const std::atomic_bool &stop) {
    ImageUtil::cancel(stop);
    if (r.bins.isEmpty() || r.energy.size() < 2 || !r.usedCrystals)
        ImageUtil::fail(QCoreApplication::translate("QMerge", "没有可导出的合并结果。"));
    RunDirectory::commit(
        directory, "q_merge",
        [&](const QString &stage) {
            const QDir dir(stage);
            const auto record = provenance(sources, r);
            ImageUtil::saveJson(dir.filePath("parameters.json"), record);
            writeHdf(dir.filePath("q_merge.h5"), r, record, stop);
            const auto spectra = [&](const QString &file, double Cell::*member) {
                table(dir.filePath(file), [&](QTextStream &out) {
                    out << "Energy Transfer (eV)";
                    for (const auto &b : r.bins)
                        out << "\tq_" << QString::number(b.center(), 'g', 12);
                    out << '\n';
                    for (qsizetype e = 0; e < r.energy.size(); ++e) {
                        if (e % 128 == 0)
                            ImageUtil::cancel(stop);
                        out << r.energy[e];
                        for (const auto &b : r.bins)
                            out << '\t' << (b.cells[e].*member);
                        out << '\n';
                    }
                });
            };
            spectra("q_measured.tsv", &Cell::measured);
            if (r.options.maxGap)
                spectra("q_estimated.tsv", &Cell::estimate);
            table(dir.filePath("q_bins.tsv"), [&](QTextStream &out) {
                out << "bin\tq_low_A^-1\tq_high_A^-1\tq_center_A^-1\tmean_effective_q_A^-1\tmin_q_A^-1\tmax_"
                       "q_A^-1"
                       "\tcrystals\tsettings\tmeasured_points\toverlap_points\tcross_setting_points"
                       "\testimated_points\tmissing_points\tmembers\n";
                for (int k = 0; k < r.bins.size(); ++k) {
                    const auto &b = r.bins[k];
                    QStringList members;
                    for (auto it = b.parts.cbegin(); it != b.parts.cend(); ++it) {
                        auto ids = it->members.values();
                        std::sort(ids.begin(), ids.end());
                        for (const int j : ids)
                            members.append(QString::number(it.key() + 1) + "/" +
                                           field(sources.at(it.key()).crystals.at(j).label));
                    }
                    out << k + 1 << '\t' << b.low << '\t' << b.high << '\t' << b.center() << '\t' << b.meanQ
                        << '\t' << b.minQ << '\t' << b.maxQ << '\t' << b.crystals << '\t' << b.parts.size()
                        << '\t' << b.measured << '\t' << b.overlaps << '\t' << b.crossSetting << '\t'
                        << b.estimated << '\t' << r.energy.size() - b.measured - b.estimated << '\t'
                        << members.join(",") << '\n';
                }
            });
            table(dir.filePath("q_gaps.tsv"), [&](QTextStream &out) {
                out << "kind\tq_low_A^-1\tq_high_A^-1\tfirst_bin\tlast_bin\tbins\tunmeasured_points"
                       "\tno_crystal_points\tinvalid_intensity_points\testimated_points\tremaining_missing_"
                       "points\n";
                for (const auto &gap : r.gaps) {
                    const auto kind = gap.kind == Gap::Uncovered ? "no_crystal"
                                      : gap.kind == Gap::Invalid ? "no_valid_intensity"
                                                                 : "partial_energy";
                    out << kind << '\t' << r.bins[gap.firstBin].low << '\t' << r.bins[gap.lastBin].high
                        << '\t' << gap.firstBin + 1 << '\t' << gap.lastBin + 1 << '\t'
                        << gap.lastBin - gap.firstBin + 1 << '\t' << gap.missing << '\t'
                        << gap.missing - gap.invalid << '\t' << gap.invalid << '\t' << gap.estimated << '\t'
                        << gap.missing - gap.estimated << '\n';
                }
            });
            table(dir.filePath("q_sources.tsv"), [&](QTextStream &out) {
                out << "setting\tcrystal\tselected\tq_mean_A^-1\tdq_A^-1\ttwo_theta_deg\tanalyzer_keV"
                       "\tscale\tsummed_scans\tpath\tissue\n";
                for (int i = 0; i < sources.size(); ++i) {
                    const auto &src = sources[i];
                    for (const auto &c : src.crystals)
                        out << i + 1 << '\t' << field(c.label) << '\t' << src.selected(c) << '\t' << c.q
                            << '\t' << c.dq << '\t' << c.angleDeg << '\t' << c.analyzerKev << '\t'
                            << src.input.scale << '\t' << src.summedScans << '\t' << field(src.input.path)
                            << '\t' << field(c.issue) << '\n';
                }
            });
        },
        &stop);
}
} // namespace QMerge
