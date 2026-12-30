#include "AnalyzerGeometry.h"
#include "ImagingIO.h"
#include "SpectrumProcessing.h"
#include "qmerge/QMerge.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

namespace {
using namespace QMerge;
const std::atomic_bool running{false};
Crystal crystal(QString name, double q, QVector<double> y) {
    Crystal c;
    c.label = name;
    c.q = q;
    c.intensity = std::move(y);
    return c;
}
Source setting(const QString &name, const QVector<Crystal> &crystals, QVector<double> x = {1., 2., 3.}) {
    Source src;
    src.input.path = name + ".h5";
    src.unit = "Counts";
    src.sample = "carbon";
    src.name = name;
    src.crystals = crystals;
    src.energy = x;
    return src;
}
Settings grid(double lo, double hi, double width = 1.) {
    Settings options;
    options.autoRange = false;
    options.lower = lo;
    options.upper = hi;
    options.width = width;
    return options;
}
QByteArray bytes(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}
} // namespace

class QMergeTests : public QObject {
    Q_OBJECT
  private slots:
    void sharedLabelsAndAverages() {
        auto a = setting("A", {crystal("VU-C2", 1.25, {2, 4, 6}), crystal("VU-C1", 1.75, {6, 8, 10})});
        auto b = setting("B", {crystal("VU-C2", 1.9, {10, 12, 14}), crystal("VU-C1", 2.4, {-2, 0, 2})});
        auto opts = grid(1, 3);
        const auto res = merge({a, b}, opts, running);
        QCOMPARE(res.usedCrystals, 4);
        QCOMPARE(res.bins.size(), 2);
        const auto &bin = res.bins.first();
        QCOMPARE(bin.crystals, 3);
        QCOMPARE(bin.parts.size(), 2);
        QCOMPARE(bin.parts[0].profile, QVector<double>({4, 6, 8}));
        QCOMPARE(bin.cells[0].crystals, 3);
        QCOMPARE(bin.cells[0].settings, 2);
        QCOMPARE(bin.cells[0].measured, 7.);
        QCOMPARE(bin.cells[0].effectiveQ, 1.7);
        QCOMPARE(bin.cells[0].spread, std::sqrt(18.));
        QCOMPARE(bin.crossSetting, 3);
        QCOMPARE(res.bins.last().cells[0].measured, -2.);
        QVERIFY(std::isnan(res.bins.last().cells[0].spread));
        opts.equalSettings = false;
        const auto flat = merge({a, b}, opts, running);
        QCOMPARE(flat.bins[0].cells[0].measured, 6.);
        QCOMPARE(flat.bins[0].cells[0].spread, 4.);
        QCOMPARE(flat.bins[0].cells[0].effectiveQ, (1.25 + 1.75 + 1.9) / 3.);
        a.input.excluded.insert("VU-C1");
        a.input.scale = 2.;
        a.summedScans = 2;
        b.summedScans = 1;
        opts.perScan = true;
        const auto scaled = merge({a, b}, opts, running);
        QCOMPARE(scaled.bins[0].cells[0].measured, 6.);
        b.input.enabled = false;
        QCOMPARE(merge({a, b}, opts, running).usedCrystals, 1);
    }

    void gapsAndBoundaries() {
        const auto a = setting("a", {crystal("A", 1.25, {0, 1, 2}), crystal("B", 3.75, {10, 11, 12}),
                                     crystal("C", 7., {5, 6, 7})});
        auto opts = grid(0., 9.);
        auto result = merge({a}, opts, running);
        QCOMPARE(result.missing, 6);
        QCOMPARE(result.estimated, 0);
        QVERIFY(std::isnan(result.bins[2].cells[0].measured));
        opts.maxGap = 1;
        result = merge({a}, opts, running);
        QCOMPARE(result.estimated, 1);
        QCOMPARE(result.missing, 6);
        QCOMPARE(result.gaps.size(), 4);
        QCOMPARE(result.gaps.at(1).estimated, 3);
        QCOMPARE(result.gaps.at(1).missing, 3);
        QCOMPARE(result.gaps.at(2).firstBin, 4);
        QCOMPARE(result.gaps.at(2).lastBin, 6);
        QCOMPARE(result.gaps.at(2).missing, 9);
        QCOMPARE(result.gaps.at(2).kind, Gap::Uncovered);
        const auto &cell = result.bins[2].cells[1];
        QCOMPARE(cell.status(), 3);
        QCOMPARE(cell.crystals, 0);
        QCOMPARE(cell.settings, 0);
        QCOMPARE(cell.estimate, 6.);
        QVERIFY(std::isnan(cell.measured) && std::isnan(cell.effectiveQ) && std::isnan(cell.spread));
        for (int k : {0, 4, 5, 6, 8})
            QCOMPARE(result.bins[k].cells[1].status(), 0);
        const auto c = setting("c", {crystal("A", .1, {2, 2, 2}), crystal("B", .3, {3, 3, 3}),
                                     crystal("C", .45, {5, 5, 5}), crystal("D", .4501, {6, 6, 6})});
        const auto decimal = merge({c}, grid(.1, .45, .1), running);
        QCOMPARE(decimal.bins.size(), 4);
        QCOMPARE(decimal.indexOf(.1), 0);
        QCOMPARE(decimal.indexOf(.3), 2);
        QCOMPARE(decimal.indexOf(.45), 3);
        QCOMPARE(decimal.indexOf(.4501), -1);
        QCOMPARE(decimal.bins[3].center(), .425);
        QCOMPARE(decimal.bins[2].cells[0].measured, 3.);
        QCOMPARE(decimal.bins[3].cells[0].measured, 5.);
        QCOMPARE(decimal.outside, 1);
    }

    void automaticEdges() {
        const auto a = setting("a", {crystal("A", 1.249, {1, 2, 3}), crystal("B", 1.75, {3, 4, 5})});
        const auto b = setting("b", {crystal("A", 1.251, {7, 6, 5})});
        Settings options;
        const auto fixed = merge({a, b}, options, running);
        QVERIFY(fixed.indexOf(1.249) != fixed.indexOf(1.251));
        options.shiftEdges = true;
        const auto shifted = merge({a, b}, options, running);
        QCOMPARE(shifted.options.width, .25);
        QCOMPARE(shifted.options.lower, 1.125);
        QCOMPARE(shifted.indexOf(1.249), shifted.indexOf(1.251));
        QCOMPARE(shifted.bins[0].cells[0].measured, 4.);
        QCOMPARE(shifted.bins[0].cells[0].settings, 2);
        QCOMPARE(shifted.missing, 1);
        QCOMPARE(shifted.estimated, 0);
        QCOMPARE(merge({b, a}, options, running).options.lower, shifted.options.lower);
        const auto zero = setting("zero", {crystal("C", 0., {0, 0, 0})});
        QCOMPARE(merge({a, b, zero}, options, running).options.lower, 0.);
        options.autoRange = false;
        options.lower = 1.;
        options.upper = 2.;
        const auto manual = merge({a, b}, options, running);
        QVERIFY(!manual.options.shiftEdges);
        QCOMPARE(manual.options.lower, 1.);
    }

    void energyAlignmentAndHoles() {
        const auto a = setting("a", {crystal("X", 1.4, {0, 2, 4, 6})}, {0., 1., 2., 3.});
        const auto b = setting("b", {crystal("X", 1.6, {11, 14, 17})}, {.5, 2., 3.5});
        auto options = grid(0., 3.);
        const auto result = merge({a, b}, options, running);
        QCOMPARE(result.energy, QVector<double>({.5, 2.}));
        QCOMPARE(result.bins[1].cells[0].measured, 6.);
        options.energyStep = .5;
        const auto uniform = merge({a, b}, options, running);
        QCOMPARE(uniform.energy, QVector<double>({.5, 1., 1.5, 2., 2.5, 3.}));
        QCOMPARE(uniform.bins[1].cells.last().measured, 11.);
        auto hole = setting("hole", {crystal("l", .5, {2, 3, 4}), crystal("m", 1.5, {4, NAN, 6}),
                                     crystal("r", 2.5, {7, 8, 9})});
        options.maxGap = 1;
        const auto missing = merge({hole}, options, running);
        QCOMPARE(missing.gaps.size(), 1);
        QCOMPARE(missing.gaps.first().kind, Gap::Partial);
        QCOMPARE(missing.gaps.first().invalid, 3);
        QCOMPARE(missing.gaps.first().estimated, 0);
        for (int i : {1, 2, 3}) {
            QVERIFY(missing.bins[1].cells[i].occupied);
            QCOMPARE(missing.bins[1].cells[i].status(), 0);
        }
        const auto partial = merge({a, hole}, options, running);
        QVERIFY(partial.gaps.isEmpty());
        QCOMPARE(partial.bins[1].cells[2].settings, 1);
        QCOMPARE(partial.bins[1].cells[2].measured, 4.);
        const auto leap = setting("leap", {crystal("a", .5, {1, 2, 9, 10})}, {1., 2., 9., 10.});
        const auto segmented = merge({leap}, options, running);
        QCOMPARE(segmented.bins[0].cells[8].status(), 0);
        QCOMPARE(segmented.bins[0].cells[16].measured, 9.);
        hole.crystals[1].intensity.fill(NAN);
        const auto invalid = merge({hole}, options, running);
        QCOMPARE(invalid.gaps.size(), 1);
        QCOMPARE(invalid.gaps.first().kind, Gap::Invalid);
        QCOMPARE(invalid.gaps.first().invalid, 5);
        QCOMPARE(invalid.estimated, 0);
    }

    void pointwiseQ() {
        auto c = crystal("VB-A1", 4.95, {2, 3, 4});
        c.analyzerKev = 9.68;
        c.angleDeg = 60.;
        const auto a = setting("a", {c}, {0., 500., 1000.});
        Settings s;
        s.width = .1;
        s.pointwise = true;
        const auto result = merge({a}, s, running);
        QVERIFY(result.bins.size() >= 3);
        for (int i = 0; i < 3; ++i) {
            const double q = c.qAt(a.energy[i]);
            QCOMPARE(result.bins[result.indexOf(q)].cells[i].effectiveQ, q);
            int count = 0;
            for (const auto &bin : result.bins)
                count += bin.cells[i].crystals;
            QCOMPARE(count, 1);
        }
        QCOMPARE(result.usedCrystals, 1);
        const auto narrow = setting("b", {c}, {450., 500., 550.});
        s.energyStep = 25.;
        s.shiftEdges = true;
        const auto common = merge({a, narrow}, s, running);
        QVERIFY(!common.options.shiftEdges);
        QCOMPARE(common.energy, QVector<double>({450., 475., 500., 525., 550.}));
        QCOMPARE(common.options.lower, std::floor(c.qAt(450.) / s.width) * s.width);
        QCOMPARE(common.options.upper, std::ceil(c.qAt(550.) / s.width) * s.width);
        for (int e = 0; e < common.energy.size(); ++e) {
            const auto &cell = common.bins[common.indexOf(c.qAt(common.energy[e]))].cells[e];
            QCOMPARE(cell.settings, 2);
            QCOMPARE(cell.crystals, 2);
        }
        c.angleDeg = NAN;
        QVERIFY_EXCEPTION_THROWN(merge({setting("missing", {c})}, s, running), std::exception);
    }

    void guards() {
        auto a = setting("a", {crystal("x", 1., {1., 2., 3.})});
        auto b = setting("b", {crystal("x", 1., {1., 2., 3.})});
        QVERIFY_EXCEPTION_THROWN(merge({a, a}, {}, running), std::exception);
        a.scans = b.scans = {QDir::current().absoluteFilePath("same-acquisition.nxs")};
        const auto repeated = merge({a, b}, {}, running);
        QCOMPARE(repeated.warnings.size(), 1);
        QVERIFY(repeated.warnings.first().contains("S1") && repeated.warnings.first().contains("S2"));
        QVERIFY_EXCEPTION_THROWN(merge({a}, {}, std::atomic_bool{true}), std::exception);
        QVERIFY_EXCEPTION_THROWN(merge({a}, grid(0., 20., .0001), running), std::exception);
        QVERIFY_EXCEPTION_THROWN(merge({a}, grid(0., 1., 0.), running), std::exception);
        QVERIFY_EXCEPTION_THROWN(merge({a}, grid(1.5, 2.), running), std::exception);
        b.sample = "other";
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        b.sample = a.sample;
        b.unit = "Intensity / |I0|";
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        b.unit = a.unit;
        b.edge = "O_K";
        a.edge = "C_K";
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        b.edge.clear();
        b.hasCorrected = true;
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        Settings s;
        s.signal = Signal::Input;
        QCOMPARE(merge({a, b}, s, running).usedCrystals, 2);
        s.perScan = true;
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, s, running), std::exception);
        b.hasCorrected = false;
        b.energy = {6., 7., 8.};
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        b.energy = {1., 1., 2.};
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
    }

    void nativeAndText() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto h5 = temp.filePath("spectra.h5");
        ProcessedSpectrum data{{1., 2., 3.}, {{"VU-C2", {2., 3., 4.}}}, "Counts", {"scan1", "scan2"}};
        data.processing = {{"sample_name", "C"}, {"target_element", "C"}, {"target_shell", "K"}};
        data.geometry = {{"VU-C2", {1.7, 9.68, 20.}}};
        SpectrumProcessing::save(h5, data);
        const auto raw = temp.filePath("spectrum_all_data.txt");
        FileCommit::writeBytes(raw, "Energy Transfer (eV)\tVU-C2\n1\t2\n2\t3\n3\t4\n");
        const auto rois = temp.filePath("spectrum_rois.txt");
        FileCommit::writeBytes(rois, "crystal\tq_ave_A^-1\tdq_ave_A^-1\tadd\nVU-C2\t1.7\t.35\t1\n");
        FileCommit::writeBytes(
            temp.filePath("spectrum_info.json"),
            R"({"combination":"sum over scans","normalize_xrs":false,"scans":[{"file":"scan1"},{"file":"scan2"}]})");
        auto a = read({temp.path()});
        auto b = read({raw});
        QCOMPARE(a.summedScans, 2);
        QCOMPARE(a.edge, QString("C_K"));
        QCOMPARE(a.crystals[0].dq, .35);
        QCOMPARE(b.crystals[0].q, a.crystals[0].q);
        QVERIFY(a.crystals[0].hasGeometry() && !b.crystals[0].hasGeometry());
        QCOMPARE(sourceKey(h5), sourceKey(raw));
        QCOMPARE(sourceKey(h5), sourceKey(temp.filePath("spectrum_data.txt")));
        QVERIFY_EXCEPTION_THROWN(merge({a, b}, {}, running), std::exception);
        CrystalBackground fit;
        fit.corrected = {-1., 0., 1.};
        fit.background = {3., 3., 3.};
        const auto edge = temp.filePath("C_near_edge.h5");
        const auto text = temp.filePath("C_near_edge.txt");
        SpectrumProcessing::save(edge, data, {{"VU-C2", fit}});
        SpectrumProcessing::saveText(text, data, {{"VU-C2", fit}}, {});
        const auto nearH5 = read({edge}), nearText = read({text});
        QCOMPARE(nearH5.crystals[0].corrected, nearText.crystals[0].corrected);
        QCOMPARE(merge({nearText}, {}, running).bins[0].cells[0].measured, -1.);
        Settings options;
        options.signal = Signal::Input;
        QCOMPARE(merge({nearH5}, options, running).bins[0].cells[0].measured, 2.);
        const auto map = temp.filePath("map.tsv");
        FileCommit::writeBytes(map, "crystal\tq_ave\tadd\nVU-C2\t1.7\t0\n");
        QVERIFY(!read({text, map}).error.isEmpty());
        FileCommit::writeBytes(map, "crystal\tq_ave\nVU-C2\t1.7\nVU-C2\t2\n");
        QVERIFY(!read({text, map}).error.isEmpty());
        FileCommit::writeBytes(map, "crystal\tq_ave\nVU-C2\t2\n");
        QCOMPARE(read({text, map}).crystals[0].q, 2.);
        QVERIFY_EXCEPTION_THROWN(read({edge, map}), std::exception);

        QTemporaryDir elsewhere;
        QVERIFY(elsewhere.isValid());
        const auto nearOnly = elsewhere.filePath("near.txt");
        QVERIFY(QFile::copy(text, nearOnly));
        QVERIFY(!read({nearOnly}).error.isEmpty());
        const auto external = elsewhere.filePath("spectrum_rois.txt");
        FileCommit::writeBytes(external, "crystal\tq_ave\tcenter_eV\nVU-C2\t1.7\t9680\n");
        FileCommit::writeBytes(
            elsewhere.filePath("spectrum_info.json"),
            R"({"sample_name":"other","module_angles_degrees":{"VU":20},"module_pitch_degrees":7})");
        QVERIFY_EXCEPTION_THROWN(read({edge, external}), std::exception);
        const auto linked = read({text, external});
        QVERIFY(linked.crystals.first().hasGeometry());
        QCOMPARE(linked.crystals.first().angleDeg, 20.);
        QCOMPARE(linked.crystals.first().analyzerKev, 9.68);
        QCOMPARE(linked.summedScans, 0);
        QCOMPARE(linked.sample, QString("other"));
    }

    void exportReadback() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto a = setting("a", {crystal("X", .5, {2, 3, 4}), crystal("Y", 2.5, {4, 5, 6})});
        auto s = grid(0., 4.);
        s.maxGap = 1;
        const auto r = merge({a}, s, running);
        const auto path = temp.filePath(QStringLiteral("分箱 1"));
        save(path, {a}, r, running);
        const auto run = RunDirectory::open(path, "q_merge");
        QCOMPARE(run.artifacts.size(), 7);
        QVERIFY(!run.legacy);
        ImagingH5 hdf(run.path("q_merge.h5"));
        const QString base = "/entry/q_merge/";
        QVector<quint64> shape;
        const auto y = hdf.read(base + "measured", &shape);
        QCOMPARE(shape, QVector<quint64>({4, 3}));
        QVERIFY(std::isnan(y[3]));
        QCOMPARE(y[8], 6.);
        QCOMPARE(hdf.read(base + "estimated")[3], 3.);
        QCOMPARE(hdf.read(base + "status"), QVector<double>({1, 1, 1, 3, 3, 3, 1, 1, 1, 0, 0, 0}));
        QCOMPARE(hdf.read(base + "crystal_count")[3], 0.);
        QCOMPARE(hdf.read(base + "q_edges_inv_angstrom"), QVector<double>({0, 1, 2, 3, 4}));
        const auto json = QJsonDocument::fromJson(bytes(run.path("parameters.json"))).object();
        QCOMPARE(json["max_empty_bins"].toInt(), 1);
        QCOMPARE(json["sources"].toArray().first().toObject()["path"].toString(), a.input.path);
        QVERIFY(bytes(run.path("q_bins.tsv")).contains("1/X"));
        QVERIFY(bytes(run.path("q_gaps.tsv")).contains("no_crystal\t1\t2\t2\t2\t1\t3\t3\t0\t3\t0"));
        QVERIFY(bytes(run.path("q_measured.tsv")).contains("\t2\tnan\t4\tnan"));
        QVERIFY(bytes(run.path("q_estimated.tsv")).contains("\tnan\t3\tnan\tnan"));
        QVERIFY_EXCEPTION_THROWN(save(path, {a}, r, running), std::exception);
    }
};

QTEST_GUILESS_MAIN(QMergeTests)
#include "QMergeTests.moc"
