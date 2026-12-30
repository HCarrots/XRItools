#include "AirFixture.h"
#include "ComptonProcessing.h"
#include "ImagingIO.h"
#include "ScanEnergy.h"
#include "Spectroscopy.h"
#include "SpectrumFixture.h"
#include "SpectrumProcessing.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>
#include <iomanip>
#include <iostream>

namespace {
int failures = 0;
void expect(bool condition, const char *text) {
    std::cout << (condition ? "PASS " : "FAIL ") << text << '\n';
    if (!condition)
        ++failures;
}
bool close(double a, double b, double tol = 1e-7) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) < tol;
}
template <class F> bool throws(F f) {
    try {
        f();
        return false;
    } catch (const std::exception &) {
        return true;
    }
}

void energyRegression(const QString &root) {
    using namespace ScanEnergy;
    const auto dir = QDir(root).filePath("energy");
    QDir().mkpath(dir);
    const auto a = inspect({10., 10., 10.0002, 10.0003, 10.0004, 10.0005});
    expect(a.repeats == 1 && a.jumps == 1 && a.marks[1] == Mark::Repeat && a.marks[2] == Mark::Jump &&
               close(a.typicalStepEv, .1) && inspect({10.0002, 10.0001, 10.}).empty(),
           "energy diagnostics mark the second frame, and accept regular descending scans");
    const Grid mixed({3., 1., 1., 2., 3.});
    expect(mixed.energies() == QVector<double>{1., 2., 3.} &&
               mixed.mean({10., 4., 6., 3., 14.}) == QVector<double>{5., 3., 12.} &&
               Grid({3., 2., 2., 1.}).mean({3., 4., 8., 5.}) == QVector<double>{5., 6., 3.} &&
               throws([&] { mixed.mean({1.}); }) && throws([] { Grid({1., NAN}); }) &&
               throws([] { Grid({0., 1.}); }) && throws([] { Grid({2., 2.}); }),
           "aligned interpolation averages exact duplicates and rejects unusable axes");
    const auto tail = Grid::afterFirst({2., 3., 2., 2., 1.});
    expect(tail && tail->energies() == QVector<double>{1., 2., 3.} &&
               tail->mean({0., 8., 4., 6., 0.}) == QVector<double>{0., 5., 8.} &&
               throws([&] { tail->mean({8., 4., 6., 0.}); }) && !Grid::afterFirst({1., 2., 2.}),
           "first-frame omission precedes sorting, retains later zeros and checks original array lengths");
    const auto elastic = SpectrumFixture::create(dir, true, false, true, false, {{1}, true});
    const auto sample = SpectrumFixture::create(dir, false, false, true, false, {{1, 9, 30, 31}, true});
    const auto blank = SpectrumFixture::create(dir, false, true, true, false, {{11}, false});
    SpectrumSettings settings;
    settings.elasticFile = elastic;
    settings.energyStepEv = .125;
    std::atomic_bool stop{false};
    auto c = Spectroscopy::calibrate(settings, SpectrumFixture::rois(), stop);
    const auto refit = Spectroscopy::fitPeak(c.scan.energyKev.sliced(1), c.scan.filtered[0].sliced(1), settings);
    expect(settings.omitZeroElasticFirstFrame && settings.omitZeroFirstFrame &&
               c.fits[0].accepted && c.scan.energyKev.size() == 81 && c.scan.warnings["repeat_indices"].toArray() == QJsonArray{1} &&
               c.fits[0].fitted.size() == 81 && std::isnan(c.fits[0].fitted.first()) &&
               c.fits[0].fitted.sliced(1) == refit.fitted && c.fits[0].centerKev == refit.centerKev,
           "elastic fits omit an initial zero by default and keep original acquisition indices");
    auto keepElastic = settings;
    keepElastic.omitZeroElasticFirstFrame = false;
    const auto kept = Spectroscopy::calibrate(keepElastic, SpectrumFixture::rois(), stop);
    expect(kept.fits[0].fitted == Spectroscopy::fitPeak(c.scan.energyKev, c.scan.filtered[0], settings).fitted,
           "elastic first-frame filtering is independent and reversible");
    const auto scans = Spectroscopy::extract(settings, c, {sample}, stop);
    const auto &s = scans.first();
    const auto &v = s.filtered[0];
    expect(s.energyKev.size() == 81 && v.size() == 81 && s.i0After.size() == 81 &&
               s.energyKev[0] == s.energyKev[1] && v[0] == 0. && v[1] > 0. && v[8] != v[9] &&
               s.warnings["repeat_indices"] == QJsonArray{1, 9, 30, 31} &&
               s.warnings["possible_gap_indices"] == QJsonArray{2, 10, 32} &&
               s.warnings["empty_detector_indices"] == QJsonArray{0},
           "repeated energies, step gaps and simultaneous blank frames warn without dropping detector or I0 rows");
    expect(s.glitches == QVector<int>{30} && s.warnings["i0_midpoint_indices"] == QJsonArray{30} &&
               close(s.i0After[30], 2.) && close(v[30], .5 * (v[29] + v[31])),
           "a glitch inside a three-frame plateau uses the temporal midpoint without division by zero");
    for (auto &fit : c.fits)
        if (fit.accepted)
            fit.centerKev = 9.685;
    const auto combined = Spectroscopy::combine(settings, c, scans, stop);
    const auto &spectrum = combined.crystals[0];
    expect(spectrum.size() == 81 && close(spectrum[0], v[1]) &&
               close(spectrum[8], .5 * (v[8] + v[9])) &&
               close(spectrum[9], .5 * (spectrum[8] + v[10])) &&
               close(spectrum[29], (v[29] + v[30] + v[31]) / 3.) &&
               std::all_of(combined.total.cbegin(), combined.total.cend(), [](double x) { return std::isfinite(x); }),
           "coadd skips only the first zero and averages remaining repeats before interpolation");
    auto keep = settings;
    keep.omitZeroFirstFrame = false;
    const auto legacy = Spectroscopy::combine(keep, c, scans, stop);
    expect(close(legacy.crystals[0][0], .5 * v[1]) && legacy.energyTransferEv == combined.energyTransferEv &&
               s.filtered[0].size() == 81 && s.filtered[0].first() == 0.,
           "turning the option off reproduces the old duplicate mean without reloading or editing the scan");
    auto mixedScan = s;
    mixedScan.filtered[1][0] = 12.;
    mixedScan.filtered[0][2] = 0.;
    mixedScan.raw[0][0] = 17.;
    const auto mixedResult = Spectroscopy::combine(settings, c, {mixedScan, s}, stop);
    expect(close(mixedResult.crystals[0][0], 2 * v[1]) &&
               close(mixedResult.crystals[1][0], 6. + 1.5 * s.filtered[1][1]) &&
               close(mixedResult.crystals[0][2], v[2]) && mixedResult.included[0] && mixedResult.included[1],
           "crystals and scans decide independently, preserving nonzero first counts and later zeros");
    auto raw = settings;
    raw.useFilter = false;
    const auto roiResult = Spectroscopy::combine(raw, c, {mixedScan}, stop);
    expect(close(roiResult.crystals[0][0], (17. + s.raw[0][1]) * .5),
           "the active ROI or mask determines zero counts");
    auto descending = s;
    descending.energyKev = {9.688, 9.687, 9.686, 9.685};
    for (int r : {0, 1, 60})
        descending.filtered[r] = {r == 0 ? 0. : 15., 12., 0., 7.};
    auto coarse = settings;
    coarse.energyStepEv = 1.;
    const auto reverse = Spectroscopy::combine(coarse, c, {descending}, stop);
    expect(reverse.energyTransferEv == QVector<double>{0., 1., 2.} && close(reverse.crystals[0].first(), 7.) &&
               close(reverse.crystals[0][1], 0.) && close(reverse.crystals[0].last(), 12.) &&
               reverse.momentum[0].range < reverse.momentum[1].range,
           "descending scans omit acquisition frame zero, update Q and trim the common range without extrapolation");
    descending.energyKev.resize(2);
    for (int r : {0, 1, 60})
        descending.filtered[r].resize(2);
    const auto limited = Spectroscopy::combine(coarse, c, {descending}, stop);
    expect(!limited.included[0] && !limited.reasons[0].isEmpty() && limited.included[1] && limited.included[60],
           "insufficient remaining energy support excludes only the affected crystal");
    descending.filtered[1][0] = descending.filtered[60][0] = 0.;
    expect(throws([&] { Spectroscopy::combine(coarse, c, {descending}, stop); }),
           "a scan with no usable energy interval stops instead of fabricating a point");
    const WideScanCalibration inputs{settings, c, {}, {}};
    const auto wide = SpectrumProcessing::loadWideReference(sample, {}, &inputs, stop);
    const auto &axis = wide.energyForCrystal("VB-A1");
    expect(axis.size() == 77 && std::adjacent_find(axis.begin(), axis.end(), std::greater_equal<double>()) == axis.end() &&
               close(wide.crystals.value("VB-A1")[7], spectrum[8]) && close(wide.crystals.value("VB-A1").first(), v[1]) &&
               wide.processing.contains("scan_warnings") && wide.processing.contains("first_frame_filter"),
           "raw wide scans share the ordered grid and keep their acquisition warnings");
    QString error;
    const auto output = dir + "/warnings";
    expect(Spectroscopy::saveResult(output, settings, c, scans, combined, &error), "save an irregular scan");
    QFile file(output + "/spectrum_info.json");
    expect(file.open(QIODevice::ReadOnly), "read scan warning record");
    const auto info = QJsonDocument::fromJson(file.readAll()).object();
    const auto reloaded = SpectrumProcessing::load(output + "/spectra.h5", {});
    const auto filter = info["first_frame_filter"].toObject();
    expect(filter["sample"].toBool() && filter["elastic"].toBool() &&
               filter["scans"].toArray().last().toObject()["omitted_crystals"].toArray().size() == 3 &&
               filter == reloaded.processing["first_frame_filter"].toObject(),
           "JSON and HDF5 agree on which crystals dropped an initial zero");
    expect(info["scan_warnings"].toArray().size() == 2 && info["scan_warnings"] == reloaded.processing["scan_warnings"] &&
               info["scans"].toArray().at(0).toObject()["energy_keV"].toArray().size() == 81,
           "JSON and HDF5 retain frame indices and processing policy, JSON retains every readback");
    settings.air.mode = AirMode::Blank;
    settings.air.blankFile = blank;
    const auto corrected = Spectroscopy::extract(settings, c, {sample}, stop);
    const auto net = Spectroscopy::combine(settings, c, corrected, stop);
    expect(Spectroscopy::scanWarnings(c.scan, corrected).size() == 3 && net.airTotal.size() == 81 &&
               close(net.total.first() + net.airTotal.first(), combined.total.first()) &&
               close(net.airBackground[0].first(), corrected.first().air[0].background[1]) &&
               close(net.airTotal[70], 7.5 * (10 + .5 * 69.5 * .125)) &&
               close(net.total[8] + net.airTotal[8], combined.total[8]),
           "measured air uses the same mean at repeated blank energies and aligns with sample subtraction");
    auto cancelled = corrected.first();
    cancelled.filtered[0][0] = cancelled.air[0].background[0];
    const auto withNetZero = Spectroscopy::combine(settings, c, {cancelled}, stop);
    expect(cancelled.filtered[0][0] > 0. && close(withNetZero.crystals[0][0], .5 * net.crystals[0][0]),
           "a zero after air subtraction is a valid measurement when detector counts are nonzero");
}

void transmissionRegression(const QString &dir) {
    using SpectrumProcessing::applyTransmission;
    ProcessedSpectrum input{{0., 1., 2.}, {{"R", {4., 6., 8.}}, {"T", {8., 6., 4.}}}, "Counts", {"scan"}};
    const auto unchanged = applyTransmission(input, {});
    expect(unchanged.crystals == input.crystals && !unchanged.processing.contains("transmission"),
           "an empty transmission path leaves the spectrum and processing history untouched");
    auto table = [&](const QByteArray &contents) {
        const auto path = QDir(dir).filePath("transmission.tsv");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(contents) != contents.size())
            throw std::runtime_error("could not write synthetic transmission table");
        return path;
    };
    const auto perCrystal = table("loss_eV\tT\tR\n0\t1\t0.5\n2\t0.5\t1\n");
    const auto corrected = applyTransmission(input, perCrystal);
    expect(corrected.crystals["R"] == QVector<double>{8., 8., 8.} &&
               corrected.crystals["T"] == QVector<double>{8., 8., 8.} &&
               corrected.processing.contains("transmission") && input.crystals["R"].first() == 4. &&
               throws([&] { applyTransmission(corrected, perCrystal); }),
           "named columns divide once by linearly interpolated response regardless of their order");
    const auto saved = QDir(dir).filePath("transmission.h5");
    SpectrumProcessing::save(saved, corrected);
    const auto reloaded = SpectrumProcessing::load(saved, {});
    expect(reloaded.processing["transmission"] == corrected.processing["transmission"] &&
               throws([&] { applyTransmission(reloaded, perCrystal); }),
           "reopening a corrected HDF5 spectrum preserves the duplicate-correction guard");
    auto raw = input;
    raw.energyEv.clear();
    raw.crystalEnergyEv["R"] = {0., 1., 2.};
    raw.crystalEnergyEv["T"] = {.5, 1.5, 2.};
    raw.crystals["T"][2] = NAN;
    const auto uniform = applyTransmission(raw, table("loss_eV\tall\n0\t0.5\n2\t1\n"));
    expect(uniform.crystalEnergyEv == raw.crystalEnergyEv && uniform.energyEv.isEmpty() &&
               close(uniform.crystals["R"][1], 8.) && close(uniform.crystals["T"][0], 8. / .625) &&
               close(uniform.crystals["T"][1], 6. / .875) && std::isnan(uniform.crystals["T"][2]),
           "shared transmission uses each raw analyzer's native energy grid and retains masked data");
    expect(throws([&] { applyTransmission(input, table("loss_eV\tR\n0\t1\n2\t1\n")); }) &&
               throws([&] { applyTransmission(input, table("loss_eV\tall\n0.1\t1\n2\t1\n")); }) &&
               throws([&] { applyTransmission(input, table("loss_eV\tall\n0\t0\n2\t1\n")); }) &&
               throws([&] { applyTransmission(input, table("loss_eV\tall\n0\t1\n2\tnan\n")); }),
           "missing crystal columns, extrapolation, zero or nonfinite transmission are rejected");
}

void valenceRegression(const QString &dir) {
    std::atomic_bool stop{false};
    ProcessedSpectrum wide;
    wide.sources = {"reference-wide"};
    wide.intensityUnit = "Intensity / |I0|";
    wide.geometry["R"] = {9.65, 9.69, 150.};
    wide.geometry["T"] = {8.65, 9.69, 120.};
    for (int e = 0; e <= 860; ++e) {
        wide.crystalEnergyEv["R"].append(e);
        wide.crystalEnergyEv["T"].append(e + .25);
        wide.crystals["R"].append(3. + 500. * std::exp(-std::pow((e - 355.) / 95., 2)));
        wide.crystals["T"].append(3. + 500. * std::exp(-std::pow((e - 282.) / 90., 2)));
    }
    ValenceSettings s;
    s.references = {"R"};
    s.hf.highQMin = 11.; // Manual selection overrides the GUI's automatic suggestion.
    s.hf.composition = "C:1";
    s.hf.normalization = {{60., 810.}};
    s.hf.coreTail = {{700., 820.}};
    s.hf.cleanReference = {{40., 700.}};
    const auto ref = buildValenceReference(wide, s, stop);
    int pairs = 0;
    bool parity = true;
    for (qsizetype i = 0; i < ref.pz.size(); ++i) {
        const auto j = ref.pz.size() - 1 - i;
        if (!std::isfinite(ref.corrected[i]))
            continue;
        ++pairs;
        const double odd = ref.parameters["odd_amplitude"].toDouble() * std::tanh(ref.pz[i] / s.riseAu) *
                           std::exp(-std::pow(ref.pz[i] / s.decayAu, 4));
        parity &= close(ref.pz[j], -ref.pz[i]) && close(ref.symmetric[i], ref.symmetric[j]) &&
                  close(ref.odd[i], -ref.odd[j]) && close(ref.odd[i], odd) &&
                  close(ref.corrected[i], ref.symmetric[i] + odd);
    }
    expect(ref.labels == QStringList{"R"} && pairs > 100 && parity &&
               ref.parameters["covered_points"].toInt() == pairs &&
               ref.parameters["pearson_filled_points"].toInt() == 0,
           "step 6 uses only selected crystals and preserves even/odd symmetry in relativistic pz");
    auto unfiltered = s;
    unfiltered.sigmaAu = 0.;
    const auto raw = buildValenceReference(wide, unfiltered, stop);
    const auto mid = raw.pz.size() / 2;
    expect(close(raw.symmetric[mid], raw.measured[mid]) && !close(raw.symmetric[mid], ref.symmetric[mid], 1e-10),
           "Gaussian smoothing acts on the even profile and zero sigma preserves its central sample");
    auto excluded = s;
    excluded.hf.cleanReference = {{40., 270.}, {300., 700.}};
    auto gapped = wide;
    gapped.crystals["R"][460] = NAN;
    expect(throws([&] { buildValenceReference(gapped, excluded, stop); }),
           "a missing point inside the HF normalization interval invalidates the scale");
    excluded.hf.normalization = {{60., 865.}};
    expect(throws([&] { buildValenceReference(wide, excluded, stop); }),
           "a partially covered HF normalization interval is never silently clipped");
    excluded.hf.normalization = {{60.4, 430.6}};
    const auto filled = buildValenceReference(gapped, excluded, stop);
    bool gap = false;
    for (qsizetype i = 0; i < filled.pz.size(); ++i)
        if (!std::isfinite(filled.measured[i]) && std::abs(filled.pz[i]) < 1.5)
            gap |= std::isnan(filled.corrected[i]);
    expect(gap && filled.parameters["pearson_filled_points"].toInt() > 0,
           "Pearson bridges excluded clean-window intervals without repairing a physical data gap");

    ProcessedSpectrum target;
    target.intensityUnit = wide.intensityUnit;
    target.energyEv = {-1., 240.2, 250.2, 260.2, 285.2, 295.2, 315.2, 840., 900.};
    target.geometry["T"] = {8.60, 9.69, 120.};
    target.crystals["T"].fill(0., target.energyEv.size());
    const auto base = subtractValenceReference(wide, target, "T", s, ref, stop);
    const auto &model = base.total.background;
    expect(base.total.method == "valence_transfer" && base.terms.size() == 1 &&
               base.total.parameters["covered_points"].toInt() == 6 &&
               std::isnan(model.first()) && std::isnan(model[7]) && std::isnan(model.last()) &&
               model[4] > 0 && close(base.total.corrected[4], -model[4]),
           "step 7 transfers J/q below the reference threshold, masking energy and momentum extrapolations");
    const auto file = QDir(dir).filePath("transfer.h5");
    target.processing["valence_reference"] = ref.parameters;
    SpectrumProcessing::save(file, target, {{"T", base.total}}, {{"transferred_valence", {{"T", model}}}}, {}, &ref);
    ImagingH5 hdf(file);
    const QString prefix = "/entry/spectrum/valence_reference/";
    expect(hdf.read(prefix + "pz_au") == ref.pz && hdf.strings(prefix + "crystal_labels", 256) == ref.labels &&
               close(hdf.read(prefix + "measured_j")[mid], ref.measured[mid]) &&
               close(hdf.read(prefix + "corrected_j")[mid + 1],
                     hdf.read(prefix + "symmetric_j")[mid + 1] + hdf.read(prefix + "odd_j")[mid + 1]) &&
               close(hdf.read("/entry/spectrum/background_transferred_valence")[4], model[4]) &&
               std::isnan(hdf.read("/entry/spectrum/corrected").last()),
           "HDF5 keeps the full reference on its own momentum grid plus the cropped masked transfer");
    auto brighter = wide;
    for (auto &sample : brighter.crystals["T"])
        sample *= 2.;
    const auto scaled = subtractValenceReference(brighter, target, "T", s, ref, stop);
    expect(close(scaled.total.background[4], 2. * model[4]),
           "the target analyzer's own wide-scan HF scale restores its intensity units");
    for (int i = 1; i <= 6; ++i)
        target.crystals["T"][i] = model[i] + 5. + .01 * target.energyEv[i];
    target.crystals["T"][4] += 23.;
    target.crystals["T"][5] -= 7.;
    s.hf.highResidual = {{240., 300.}};
    s.protectedWindows = {{280., 310.}};
    const auto edge = subtractValenceReference(wide, target, "T", s, ref, stop);
    expect(edge.terms.size() == 2 && !edge.terms.contains(BackgroundComponent::HfCore) &&
               edge.total.parameters["residual_points"].toInt() == 3 &&
               close(edge.total.corrected[4], 23.) && close(edge.total.corrected[5], -7.) &&
               close(edge.total.corrected[6], 0.) && std::isnan(edge.total.corrected[7]),
           "a protected core signal and negative residuals survive transfer and optional residual-line removal");
    auto invalid = target;
    auto incomplete = wide;
    incomplete.crystals["T"][700] = NAN;
    expect(throws([&] { subtractValenceReference(incomplete, target, "T", s, ref, stop); }),
           "the target wide scan must also cover the complete HF normalization interval");
    auto missing = wide;
    missing.crystals.remove("T");
    expect(throws([&] { subtractValenceReference(missing, target, "T", s, ref, stop); }),
           "a missing target wide scan cannot borrow the unrelated reference's scale");
    invalid.geometry["T"].angleDeg += 3.;
    expect(throws([&] { subtractValenceReference(wide, invalid, "T", s, ref, stop); }),
           "a reused label with a different analyzer angle cannot silently inherit the wide-scan scale");
    invalid = target;
    invalid.intensityUnit = "Counts";
    expect(throws([&] { subtractValenceReference(wide, invalid, "T", s, ref, stop); }),
           "incompatible wide and near-edge intensity units stop valence subtraction");
    invalid = target;
    invalid.energyEv = {830., 840.};
    invalid.crystals["T"] = {1., 2.};
    expect(throws([&] { subtractValenceReference(wide, invalid, "T", s, ref, stop); }),
           "no measured momentum overlap is reported as a failure");
    s.protectedWindows = {{241., 310.}};
    expect(throws([&] { subtractValenceReference(wide, target, "T", s, ref, stop); }),
           "one usable pre-edge point cannot determine a residual line");
    s.protectedWindows.clear();
    s.hf.cleanReference = {{50., 160.}};
    expect(throws([&] { buildValenceReference(wide, s, stop); }) &&
               throws([&] { subtractValenceReference(wide, target, "T", s, ref, stop); }),
           "one-sided clean references and stale reference settings are rejected");
    s.references.clear();
    expect(throws([&] { buildValenceReference(wide, s, stop); }),
           "empty selection never substitutes all wide-scan crystals");
    stop.store(true);
    expect(throws([&] { buildValenceReference(wide, unfiltered, stop); }) &&
               throws([&] { subtractValenceReference(wide, target, "T", unfiltered, raw, stop); }),
           "cancellation interrupts both reference construction and transfer");
}

// Opt-in smoke test against the NCM900505 full scan. The analyzer selection
// and windows follow ncm900505_highq_crystals.ipynb. Check data flow and
// additive closure only, not the physical accuracy of the extracted edge.
void measuredValenceRegression(const QString &file) {
    std::atomic_bool stop{false};
    auto wide = SpectrumProcessing::load(file, {});
    // The supplied ROI table repeats VU-C3. The standard loader must exclude
    // its ambiguous geometry, without modifying either input file.
    expect(!wide.geometry.contains("VU-C3"), "ambiguous VU-C3 ROI geometry is not used in NCM transfer");
    const auto first = std::lower_bound(wide.energyEv.cbegin(), wide.energyEv.cend(), 60.) - wide.energyEv.cbegin();
    const auto end = std::upper_bound(wide.energyEv.cbegin(), wide.energyEv.cend(), 980.) - wide.energyEv.cbegin();
    wide.energyEv = wide.energyEv.mid(first, end - first);
    for (auto &row : wide.crystals)
        row = row.mid(first, end - first);

    ValenceSettings s;
    s.references = {"VB-A1", "VB-A2", "VB-A3", "VB-B1", "VB-B2", "VB-B3", "VB-C1", "VB-C2", "VB-C3"};
    s.hf.composition = "Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2";
    s.hf.normalization = {{80., 970.}};
    s.hf.coreTail = {{700., 740.}, {930., 970.}};
    s.hf.cleanReference = {{120., 510.}, {580., 620.}, {680., 740.}, {920., 970.}};
    s.hf.highResidual = {{460., 510.}};
    const auto ref = buildValenceReference(wide, s, stop);
    std::cout << "NCM reference n=" << ref.labels.size() << " pz="
              << ref.parameters["pz_min_au"].toDouble() << ".." << ref.parameters["pz_max_au"].toDouble()
              << " paired=" << ref.parameters["paired_points"].toInt()
              << " filled=" << ref.parameters["pearson_filled_points"].toInt() << '\n';
    const QStringList targets{"VB-D1", "VB-D2", "VB-D3", "HB-E1", "HB-E2", "HB-E3"};
    for (const auto &label : targets) {
        const auto fit = subtractValenceReference(wide, wide, label, s, ref, stop);
        const auto &input = wide.crystals.constFind(label).value();
        const auto &v = fit.terms.constFind(BackgroundComponent::ComptonPeak)->background;
        const auto &line = fit.terms.constFind(BackgroundComponent::Polynomial)->background;
        int near = 0, validNear = 0, window = 0, valid = 0;
        double maximum = 0.;
        for (qsizetype i = 0; i < wide.energyEv.size(); ++i) {
            const double e = wide.energyEv[i];
            if (e < 520. || e > 600.)
                continue;
            ++window;
            near += e <= 550.;
            if (!std::isfinite(fit.total.corrected[i]))
                continue;
            ++valid;
            validNear += e <= 550.;
            const double error = input[i] - (v[i] + line[i] + fit.total.corrected[i]);
            if (!std::isfinite(error))
                throw std::runtime_error("Nonfinite NCM intensity reconstruction");
            maximum = std::max(maximum, std::abs(error));
        }
        std::cout << "NCM " << label.toStdString() << " 520-550 eV=" << validNear << "/" << near
                  << " 520-600 eV=" << valid << "/" << window << " max closure error=" << maximum << '\n';
        expect(!ref.labels.contains(label) && near > 0 && validNear == near && maximum < 1e-9,
               "NCM independent analyzer covers 520-550 eV and conserves input intensity");
    }
}

// Scan 14517, step-5 graphite export. The independent reference values are
// from check_spectra.py (NumPy Polynomial.fit on the unsmoothed total).
void measuredGraphiteRegression(const QString &file) {
    const auto spectrum = SpectrumProcessing::load(file, {});
    const auto &x = spectrum.energyEv;
    if (x.size() != 171 || spectrum.crystals.size() != 12 || !close(x.first(), 277.) ||
        !close(x[42], 285.4) || !close(x[75], 292.) || !close(x.last(), 311.))
        throw std::runtime_error("Expected the step-5 graphite 14517 spectra.h5 on its 277-311 eV grid");
    QVector<double> total(x.size(), 0.);
    for (const auto &row : spectrum.crystals)
        for (qsizetype i = 0; i < x.size(); ++i)
            total[i] += row[i];
    struct Reference {
        double upper;
        int order, points;
        double rms, at285, at292;
    };
    constexpr Reference cases[] = {
        {282., 1, 26, 2.2111243662912843, 24.50513577283695, 63.74966991768818},
        {282., 2, 26, 2.109593287743839, 35.245068919952075, 114.54665101890862},
        {283., 1, 31, 2.21714401888888, 23.359266915120543, 61.443077078692596},
        {283., 2, 31, 2.216678183753133, 23.772119132954657, 63.68227554830136}};
    std::atomic_bool stop{false};
    for (const auto &test : cases) {
        StagedBackgroundSettings s;
        s.polynomialOrder = test.order;
        s.windows[int(BackgroundComponent::Polynomial)] = {{277., test.upper}};
        const auto fit = fitBackgroundComponent(BackgroundComponent::Polynomial, s, x, total, {}, stop);
        double error = 0.;
        int points = 0;
        for (qsizetype i = 0; i < x.size(); ++i)
            if (x[i] >= 277. && x[i] <= test.upper) {
                error += fit.corrected[i] * fit.corrected[i];
                ++points;
            }
        const double rms = std::sqrt(error / points);
        std::cout << "Graphite 14517 277-" << test.upper << " eV order=" << test.order << " RMS=" << rms
                  << " residual(285.4)=" << fit.corrected[42] << " residual(292)=" << fit.corrected[75] << '\n';
        expect(points == test.points && close(rms, test.rms) &&
                   close(fit.corrected[42], test.at285) && close(fit.corrected[75], test.at292),
               "graphite 14517 narrow-window extrapolation matches independent NumPy results");
    }
}

void airRegression(const QString &dir) {
    using namespace AirFixture;
    std::atomic_bool stop{false};
    SpectrumSettings s;
    s.elasticFile = create(dir, Elastic);
    s.fitModel = 1;
    s.qMax = 20.;
    const auto sample = create(dir, Sample), noLine = create(dir, NoLine), blank = create(dir, Blank);
    const auto c = Spectroscopy::calibrate(s, rois(), stop);
    const auto raw = Spectroscopy::extract(s, c, {sample}, stop);
    const auto original = Spectroscopy::combine(s, c, raw, stop);
    expect(raw.first().air.isEmpty() && original.airTotal.isEmpty() && original.airProcessing.isEmpty(),
           "air subtraction is opt-in");
    s.air.mode = AirMode::DarkNmf;
    const auto scans = Spectroscopy::extract(s, c, {sample, noLine}, stop);
    const auto &scan = scans.first();
    const auto &est = scan.air[0];
    expect(est.applied() && est.referenceSize() >= 32 && scan.air[60].applied(),
           "both detector models have independent dark references");
    if (!est.applied())
        return;
    double sum = 0., dx = 0., dy = 0.;
    bool separated = true;
    for (const auto &patch : est.patches) {
        sum += patch.weight;
        for (int p : patch.pixels) {
            const int x = p % side, y = p / side;
            separated &= x < 25 || x >= 39 || y < 25 || y >= 39;
            dx += (x - 31.5) * patch.weight / patch.pixels.size();
            dy += (y - 31.5) * patch.weight / patch.pixels.size();
        }
    }
    expect(separated && close(sum, 1.) && close(dx, 0.) && close(dy, 0.),
           "dark references exclude the ROI plus guard and interpolate the mask centroid");
    const auto net = scan.intensity(0, true);
    const auto control = scans.last().intensity(0, true);
    double maxLineError = 0., maxAirError = 0.;
    for (int i = 0; i < frames; ++i) {
        maxLineError = std::max(maxLineError, std::abs((net[i] - control[i]) / 64. - line(i)));
        maxAirError = std::max(maxAirError, std::abs(est.background[i] / 64. - diffuse(i, 31.5, 31.5)));
    }
    std::cout << "Synthetic air k=" << est.components << " max per-pixel error=" << maxAirError
              << " line error=" << maxLineError << '\n';
    expect(maxAirError < .005 && est.components == 2 && est.residual < .005,
           "NMF reconstructs known two-component spatially varying background in original units");
    expect(maxLineError < 1.e-10 && net[10] < 0. && scan.filtered == raw.first().filtered &&
               scan.raw == raw.first().raw && est.background == scans.last().air[0].background,
           "a weak sample-only line overlapping a background peak is preserved; no clipping or input edits");
    const auto combined = Spectroscopy::combine(s, c, {scan}, stop);
    double closure = 0.;
    for (int i = 0; i < original.total.size(); ++i)
        closure = std::max(closure, std::abs(original.total[i] - combined.total[i] - combined.airTotal[i]));
    expect(
        closure < 1.e-9 && combined.airProcessing["applied_crystals"].toArray().size() == 2 &&
            SpectrumProcessing::fromResult(combined, c.adjusted, true).processing.contains("air_background"),
        "original = net + air after energy alignment and crystal summation, metadata follows step 5");
    QString error;
    const auto dest = dir + "/air";
    if (!Spectroscopy::saveResult(dest, s, c, {scan}, combined, &error))
        throw std::runtime_error(error.toStdString());
    expect(QFileInfo::exists(dest + "/spectrum_air_diagnostics.json") &&
               QFileInfo::exists(dest + "/spectrum_air.txt"),
           "air diagnostics and net spectra are committed in the same run");
    SpectrumHdfLayout layout;
    layout.intensity = "/entry/spectrum/air_background";
    const auto savedAir = SpectrumProcessing::load(dest + "/spectra.h5", layout);
    layout.intensity = "/entry/spectrum/intensity_before_air";
    const auto savedRaw = SpectrumProcessing::load(dest + "/spectra.h5", layout);
    const auto label = c.adjusted.items()[0].label;
    expect(savedAir.crystals.value(label) == combined.airBackground[0] &&
               close(savedRaw.crystals.value(label).at(5), original.crystals[0][5]),
           "HDF5 exposes air and pre-subtraction rows with matching crystal labels");
    expect(SpectrumProcessing::load(dest + "/spectra.h5", {}).processing["air_background"].toObject() ==
               combined.airProcessing,
           "reopened spectra retain their air method and correction status");
    {
        ImagingH5 saved(dest + "/spectra.h5");
        const QString prefix = "/entry/spectrum/air_scans/1/";
        expect(saved.read(prefix + "incident_energy_kev") == scan.energyKev &&
                   saved.read(prefix + "intensity_before_air").mid(0, frames) == scan.filtered[0] &&
                   saved.read(prefix + "air_background").mid(0, frames) == est.background,
               "native pre-interpolation signals and air references survive HDF5 export");
    }
    const auto glitch = Spectroscopy::extract(s, c, {create(dir, Glitch)}, stop).first();
    expect(glitch.glitches == QVector<int>{30} && glitch.air[0].background[30] > 60. &&
               std::abs(glitch.intensity(0, true)[30]) < .5,
           "reference tiles share sample detector-frame and I0 repair");
    const auto missing = Spectroscopy::extract(s, c, {sample, create(dir, EmptyMini)}, stop);
    const auto partial = Spectroscopy::combine(s, c, missing, stop);
    expect(!missing.first().air[60].applied() && missing.first().air[0].applied() &&
               missing.first().intensity(60, true) == raw.first().filtered[60] &&
               partial.airProcessing["skipped_crystals"].toArray().size() == 1,
           "one missing reference keeps a crystal uncorrected for all repeats with a reported reason");
    auto bad = s;
    bad.useFilter = false;
    expect(throws([&] { Spectroscopy::combine(bad, c, scans, stop); }),
           "changed integration aperture invalidates the background");
    bad.air.rank = 4;
    expect(throws([&] { Spectroscopy::extract(bad, c, {sample}, stop); }),
           "invalid component count rejected");
    s.air.mode = AirMode::Blank;
    s.air.blankFile = blank;
    const auto measured = Spectroscopy::extract(s, c, {sample}, stop).first();
    expect(close(measured.intensity(0, true)[53], 64. * line(53)) && measured.intensity(0, true)[10] < 0.,
           "independent descending blank is aligned by incident energy with its own I0");
    s.air.scale = .5;
    const auto half = Spectroscopy::extract(s, c, {sample}, stop).first();
    expect(close(half.air[0].background[53], measured.air[0].background[53] * .5),
           "blank scale is applied exactly once");
    for (const auto &path : {sample, s.elasticFile, create(dir, ShortBlank), create(dir, RotatedBlank)}) {
        s.air.blankFile = path;
        expect(throws([&] { Spectroscopy::extract(s, c, {sample}, stop); }),
               "reject self, elastic, mismatched energy or mismatched angle blank");
    }
    stop.store(true);
    s.air.mode = AirMode::DarkNmf;
    expect(throws([&] { Spectroscopy::extract(s, c, {sample}, stop); }),
           "cancellation stops scan extraction");
}

// Optional data check with the same calibration, extraction, summation and
// writer as the dialog. Keep unshifted repeat spectra separate from the export.
int checkMeasuredAir(const QStringList &args) {
    if (args.size() < 6)
        throw std::runtime_error("--air-check ELASTIC ROI NEW_DIRECTORY SAMPLE [SAMPLE ...]");
    SpectrumSettings s;
    s.elasticFile = args.at(2);
    s.fitModel = 1;
    s.qMax = 20.;
    s.air.mode = AirMode::DarkNmf;
    QVector<QSize> sizes;
    for (const auto &name : {"D_LAMBDA", "D_MINIPIX"}) {
        const auto node = HdfFile::inspect(s.elasticFile, QString("/entry/data/") + name);
        sizes.append({int(node.dims.at(2)), int(node.dims.at(1))});
    }
    QFile file(args.at(3));
    CrystalRois rois;
    QString error;
    if (!file.open(QIODevice::ReadOnly) || !rois.restore(file.readAll(), sizes, &error))
        throw std::runtime_error(("Invalid ROI: " + error).toStdString());
    const QString dest = args.at(4);
    if (QFileInfo::exists(dest) || !QDir().mkpath(dest))
        throw std::runtime_error("Specify a new output directory");
    std::atomic_bool stop{false};
    const auto calibration = Spectroscopy::calibrate(s, rois, stop);
    const auto scans = Spectroscopy::extract(s, calibration, args.mid(5), stop);
    const auto result = Spectroscopy::combine(s, calibration, scans, stop);
    if (!Spectroscopy::saveResult(dest + "/stack", s, calibration, scans, result, &error))
        throw std::runtime_error(error.toStdString());
    QFile repeats(dest + "/scans.tsv");
    if (!repeats.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        throw std::runtime_error(repeats.errorString().toStdString());
    QTextStream table(&repeats);
    table.setRealNumberPrecision(17);
    table << "repeat\tcrystal\tincluded\tpixels\tref_pixels\trank\tresidual\tincident_"
             "eV\ti0\tbefore\tair\tafter\n";
    for (int j = 0; j < scans.size(); ++j) {
        const auto &scan = scans.at(j);
        for (int r = 0; r < 75; ++r) {
            const auto &curve = scan.uncorrected(r, s.useFilter);
            const auto net = scan.intensity(r, s.useFilter);
            const auto &model = scan.air.at(r);
            const int refs = model.referenceSize();
            for (int i = 0; i < curve.size(); ++i)
                table << j + 1 << '\t' << rois.items()[r].label << '\t' << result.included[r] << '\t'
                      << calibration.filteredPixels[r].size() << '\t' << refs << '\t' << model.components
                      << '\t' << model.residual << '\t' << scan.energyKev[i] * 1000 << '\t' << scan.i0After[i]
                      << '\t' << curve[i] << '\t' << model.background.value(i) << '\t' << net[i] << '\n';
        }
    }
    table.flush();
    if (table.status() != QTextStream::Ok)
        throw std::runtime_error("Failed to write the repeat data");
    std::cout << "Scans " << scans.size() << " accepted " << result.included.count(true) << " corrected "
              << result.airProcessing["applied_crystals"].toArray().size() << " bins " << result.total.size()
              << '\n';
    return 0;
}
} // namespace
int main(int argc, char **argv) {
    std::cout.setf(std::ios::unitbuf);
    std::cout << std::setprecision(17);
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    std::atomic_bool cancel{false};
    SpectrumSettings s;
    try {
        if (app.arguments().value(1) == "--air-check")
            return checkMeasuredAir(app.arguments());
        if (argc == 3 && QString::fromLocal8Bit(argv[1]) == "--compton-reference") {
            QDir root(QString::fromLocal8Bit(argv[2]));
            auto load = [&](const QString &name) {
                return SpectrumProcessing::load(
                    root.filePath("workspace/data/" + name + "/" + name + "_all_data.txt"), {});
            };
            const auto wide = load("Compton_all_crystal");
            const auto stitched =
                SpectrumProcessing::replaceEdges(wide, {load("O_K_530_550"), load("Ni_L_840_870")}, cancel);
            qsizetype replacements = 0;
            for (const auto &origin : stitched.pointSources)
                replacements +=
                    std::count_if(origin.cbegin(), origin.cend(), [](int source) { return source > 0; });
            expect(replacements == 22788 && stitched.energyEv == wide.energyEv &&
                       stitched.crystals.keys() == wide.crystals.keys(),
                   "reference O K and Ni L scans replace the expected 22788 wide-scan samples");
            ComptonSettings settings;
            settings.hfTable = root.filePath("xrsana/resources/data/ComptonProfiles.dat");
            settings.composition = "Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2";
            settings.normalization = {{80, 970}};
            settings.coreTail = {{700, 740}, {930, 970}};
            settings.cleanReference = {{120, 510}, {580, 620}, {680, 740}, {920, 970}};
            settings.highResidual = settings.lowLinear = {{460, 510}};
            auto result = analyzeCompton(wide, stitched, settings, cancel);
            int high = 0, low = 0;
            for (auto it = result.crystals.cbegin(); it != result.crystals.cend(); ++it) {
                if (it->high)
                    ++high;
                else
                    ++low;
                expect(it->high == (wide.geometry.value(it.key()).qMean >= settings.highQMin),
                       "successful crystal uses the selected q branch");
            }
            std::cout << "High=" << high << " Low=" << low << " References=" << result.references.size()
                      << " PearsonR2=" << result.referenceFit.rSquared
                      << " PearsonCenter=" << result.referenceFit.centerEv
                      << " PearsonWidth=" << result.referenceFit.fwhmEv << '\n';
            for (auto it = result.failures.cbegin(); it != result.failures.cend(); ++it)
                std::cout << "Excluded " << it.key().toStdString() << " " << it.value().toUtf8().constData()
                          << '\n';
            expect(high > 0 && low > 0 && result.referenceFit.rSquared > .8,
                   "real reduced scans produce high-q valence subtraction and low-q linear results");
            const auto highCrystal = std::find_if(result.crystals.cbegin(), result.crystals.cend(),
                                                  [](const ComptonCrystal &item) { return item.high; });
            if (highCrystal != result.crystals.cend()) {
                const auto geometry = wide.geometry.value(highCrystal.key());
                QVector<double> incident;
                for (double loss : wide.energyEv)
                    incident.append(geometry.analyzerKev + loss / 1000.);
                const auto model = transferCompton(wide, highCrystal.key(), incident, settings, cancel);
                qsizetype compared = 0;
                double maxError = 0;
                for (qsizetype i = 0; i < wide.energyEv.size(); ++i)
                    if (std::isfinite(model.valence[i]) && std::isfinite(highCrystal->valence[i])) {
                        ++compared;
                        maxError = std::max(maxError, std::abs(model.valence[i] - highCrystal->valence[i]));
                    }
                expect(compared > 100 && maxError < 1e-10 && model.analyzerKev == geometry.analyzerKev,
                       "transferred valence matches spectroscopy on the original incident grid");
            }
            ProcessedSpectrum independent = stitched;
            independent.energyEv = {wide.energyEv.first() - 5., 461.1, 470.1, 480.1, 490.1, 505.1,
                                    wide.energyEv.last() + 5.};
            for (auto &row : independent.crystals)
                row.fill(1., independent.energyEv.size());
            auto nativeWide = wide;
            for (auto it = nativeWide.crystals.cbegin(); it != nativeWide.crystals.cend(); ++it)
                nativeWide.crystalEnergyEv.insert(it.key(), wide.energyEv);
            nativeWide.energyEv.clear();
            const auto separate = analyzeCompton(nativeWide, independent, settings, cancel);
            const auto independentlyCorrected =
                std::find_if(separate.crystals.cbegin(), separate.crystals.cend(),
                             [](const ComptonCrystal &item) { return item.high; });
            expect(independentlyCorrected != separate.crystals.cend() &&
                       independentlyCorrected->fit.corrected.size() == independent.energyEv.size() &&
                       std::isnan(independentlyCorrected->fit.corrected.first()) &&
                       std::isnan(independentlyCorrected->fit.corrected.last()) &&
                       std::isfinite(independentlyCorrected->fit.corrected[3]),
                   "independent near-edge grids retain target points with no Compton correction outside wide coverage");
            return failures ? 1 : 0;
        }
        if (argc == 4 && QString::fromLocal8Bit(argv[1]) == "--real-elastic") {
            std::cout << "Inspect real detectors\n";
            s.elasticFile = QString::fromLocal8Bit(argv[2]);
            QVector<QSize> sizes;
            for (const auto &name : {"D_LAMBDA", "D_MINIPIX"}) {
                auto node = HdfFile::inspect(s.elasticFile, QString("/entry/data/") + name);
                sizes.append({int(node.dims[2]), int(node.dims[1])});
            }
            QFile file(QString::fromLocal8Bit(argv[3]));
            expect(file.open(QIODevice::ReadOnly), "real ROI scheme opens read-only");
            CrystalRois realRois;
            QString error;
            expect(realRois.restore(file.readAll(), sizes, &error),
                   "real ROI scheme matches detector geometry");
            auto calibration =
                Spectroscopy::calibrate(s, realRois, cancel, [](const QString &phase, int progress) {
                    std::cout << progress << " " << phase.toStdString() << '\n';
                });
            int count = 0;
            for (int r = 0; r < 75; ++r)
                if (realRois.items()[r].state == RoiState::Valid) {
                    const auto &fit = calibration.fits[r];
                    count += fit.accepted;
                    std::cout << realRois.items()[r].label.toStdString() << " center=" << fit.centerKev
                              << " FWHM=" << fit.fwhmEv << " R2=" << fit.rSquared
                              << " accepted=" << fit.accepted << " reason=" << fit.reason.toUtf8().constData()
                              << '\n';
                }
            std::cout << "Accepted " << count << " / " << realRois.count(RoiState::Valid) << '\n';
            expect(calibration.images.size() == 2 && calibration.fits.size() == 75,
                   "real file calibration returns images and explicit fit states");
            return failures ? 1 : 0;
        }
        if (!temp.isValid())
            throw std::runtime_error(temp.errorString().toStdString());
        energyRegression(temp.path());
        airRegression(temp.path());
        QVector<double> x, l, g;
        for (int i = 0; i < 201; ++i) {
            double e = 9.680 + i * .00005;
            x.append(e);
            l.append(123 / (1 + std::pow((e - 9.6848) * 1000 / .35, 2)) + 4);
            g.append(123 * std::exp(-.5 * std::pow((e - 9.6848) * 1000 / .35, 2)) + 4);
        }
        auto fit = Spectroscopy::fitPeak(x, l, s);
        expect(fit.accepted && close(fit.centerKev, 9.6848, 1e-9) && close(fit.fwhmEv, .7, 1e-6) &&
                   close(fit.rSquared, 1, 1e-10),
               "Lorentzian fit recovers known center and FWHM");
        s.fitModel = 1;
        fit = Spectroscopy::fitPeak(x, g, s);
        expect(fit.accepted && close(fit.centerKev, 9.6848, 1e-9) &&
                   close(fit.fwhmEv, .35 * 2.354820045, 1e-6),
               "Gaussian fit recovers known center and FWHM");
        expect(!Spectroscopy::fitPeak(x, QVector<double>(201, 1), s).accepted,
               "flat/empty elastic curves fail explicitly");
        s.fitModel = 0;
        s.maxFwhmEv = .3;
        expect(!Spectroscopy::fitPeak(x, l, s).accepted, "FWHM quality threshold excludes broad peak");
        s.maxFwhmEv = 2;
        auto elastic = SpectrumFixture::create(temp.path(), true);
        auto xrs = SpectrumFixture::create(temp.path(), false);
        auto reverse = SpectrumFixture::create(temp.path(), false, true);
        s.elasticFile = elastic;
        auto rois = SpectrumFixture::rois();
        {
            const auto reference = Spectroscopy::pixelSpectra(xrs, s, rois.items()[0], {8, 8}, cancel);
            expect(reference.pixels.size() == 4 && close(reference.intensity[0][30], 11.875),
                   "spectral reference applies glitch correction and I0 exactly once");
            PixelSpectra mixture;
            mixture.energyKev = {1, 2, 3, 4};
            mixture.intensity = {{1, 1, 1, 1}, {4, 4, 4, 4},   {0, 0, 3, 3},
                                 {1, 1, 7, 7}, {9, 9, 12, 12}, {2, 2, 11, 11}};
            const QVector<int> rows{0, 1, 2, 3, 4, 5};
            for (auto method : {UnmixMethod::NNMF, UnmixMethod::PCA, UnmixMethod::ICA}) {
                const auto factors = decomposePixels(mixture, rows, method, 2, cancel);
                expect(factors.spectra.size() == 2 && factors.relativeResidual < 1e-3,
                       "two-component model reconstructs rank-two sample/background spectra");
                const int target =
                    std::abs(factors.covariance[0][2]) > std::abs(factors.covariance[1][2]) ? 0 : 1;
                const auto &scores = factors.covariance[target];
                expect(close(scores[0], 0) && std::abs(scores[2]) > 0.1 && close(scores[3], 2 * scores[2]) &&
                           close(scores[2], scores[4]),
                       "sample covariance rejects flat background and is offset invariant");
            }
            expect(throws([&] { decomposePixels(mixture, {0}, UnmixMethod::PCA, 2, cancel); }),
                   "one surviving pixel cannot be decomposed into two components");
            auto options = s;
            options.spectralMasks[0].pixels = {{1, 1}};
            options.filterFraction = 1.;
            options.autoRoi = true;
            options.roiSize = 1;
            const auto refined = Spectroscopy::calibrate(options, rois, cancel);
            auto target = Spectroscopy::extract(options, refined, {reverse}, cancel);
            expect(refined.pixels[0].size() == 4 && refined.filteredPixels[0] == QVector<int>{9} &&
                       refined.adjusted.items()[0].mask == options.spectralMasks[0].pixels &&
                       refined.adjusted.items()[1].rect == rois.items()[1].rect &&
                       refined.filteredPixels[1] == refined.pixels[1] &&
                       close(target[0].filtered[0][40], 12.5) && target[0].raw[0][40] > 12.5,
                   "spectral masks ignore threshold and recentering, preserve other ROIs and transfer to XRS scans");
        }
        auto c = Spectroscopy::calibrate(s, rois, cancel);
        expect(c.fits[0].accepted && c.fits[1].accepted && c.fits[60].accepted && !c.fits[2].accepted,
               "three valid crystals fit, manually invalid crystals skipped");
        expect(c.pixels[0].size() == 4 && c.filteredPixels[0].size() == 2,
               "threshold mask strictly selects pixels above 15 percent");
        expect(close(c.scan.filtered[0][40], 128.75, 1e-6) && close(c.scan.raw[0][40], 139.05, 1e-6),
               "elastic normalization and raw/masked integrals agree with independent values");
        {
            auto masked = rois;
            const QVector<QSize> sizes{{8, 8}, {6, 6}};
            const QVector<QPoint> mask{{1, 1}, {1, 2}, {2, 2}};
            CrystalRois reopened;
            QString error;
            expect(masked.assignMask(0, mask, sizes[0]) &&
                       reopened.restore(masked.serialize(elastic, sizes), sizes, &error) &&
                       reopened.items()[0].mask == mask && reopened.items()[1].mask.isEmpty(),
                   "shared scheme round-trips mask and rectangular ROIs together");
            expect(CrystalRois::decodeMask(QJsonArray{QJsonArray{0, 2}, QJsonArray{1, 2}}, sizes[0]).isEmpty() &&
                       CrystalRois::decodeMask(QJsonArray{QJsonValue(QJsonArray{63, 2})}, sizes[0]).isEmpty(),
                   "shared mask decoder rejects repeated and out-of-range pixels");
            auto options = s;
            options.autoRoi = true;
            options.roiSize = 2;
            auto fitted = Spectroscopy::calibrate(options, reopened, cancel);
            auto maskedScans = Spectroscopy::extract(options, fitted, {xrs}, cancel);
            expect(fitted.fits[0].accepted && fitted.adjusted.items()[0].mask == mask &&
                       fitted.pixels[0] == QVector<int>{9, 17, 18} && fitted.filteredPixels[0] == fitted.pixels[0] &&
                       close(fitted.scan.filtered[0][40], 113.3, 1e-6) &&
                       close(maskedScans[0].filtered[0][40], 13.75, 1e-6),
                   "elastic and XRS scans integrate the exact saved mask despite rectangular ROI options");
        }
        auto scans = Spectroscopy::extract(s, c, {xrs, reverse}, cancel);
        expect(scans.size() == 2 && scans[0].glitches == QVector<int>{30} &&
                   scans[1].glitches == QVector<int>{50},
               "isolated I0 glitch detected in ascending and descending scans");
        expect(close(scans[0].i0Before[30], .2) && close(scans[0].i0After[30], 2) &&
                   close(scans[0].filtered[0][30], 1.25 * (10 + .5 * 3.75)),
               "glitch repairs both frame and I0 before normalization");
        {
            QTemporaryDir irregular;
            auto options = s;
            for (bool descending : {false, true}) {
                const auto file = SpectrumFixture::create(irregular.path(), false, descending, true, true);
                const auto repaired = Spectroscopy::extract(s, c, {file}, cancel).first();
                const int i = descending ? 50 : 30;
                const double w = .625;
                const double flux = (1 - w) * 2 + w * 2.04;
                const double counts = (1 - w) * 2 * (10 + .5 * 29 * .125) +
                                      w * 2.04 * (10 + .5 * 31 * .125);
                expect(repaired.glitches == QVector<int>{i} && close(repaired.i0After[i], flux) &&
                           close(repaired.filtered[0][i], 1.25 * counts / flux) &&
                           close(repaired.filtered[60][i], 3.75 * counts / flux),
                       "an isolated 8% dropout repairs I0 and both detectors on an irregular energy grid");
                options.glitchDropFraction = .30;
                const auto strict = Spectroscopy::extract(options, c, {file}, cancel).first();
                expect(strict.glitches.isEmpty() && strict.i0Before == strict.i0After &&
                           strict.filtered[0][i] == 0, "30% threshold leaves shallow drop and lost frame intact");
            }
        }
        auto result = Spectroscopy::combine(s, c, scans, cancel);
        double error = 0;
        for (int i = 0; i < result.total.size(); ++i)
            error = std::max(error, std::abs(result.total[i] - 15 * (10 + .5 * result.energyTransferEv[i])));
        expect(error < 1e-5 && result.total.size() == 51,
               "two opposite-direction scans interpolate and sum to analytic spectrum");
        expect(result.included[0] && result.included[1] && result.included[60] && !result.included[2],
               "invalid crystals excluded from result");
        auto q = Spectroscopy::momentum("VB-C2", 90, 9.685, 9.685, s);
        constexpr double pi = 3.14159265358979323846;
        double k = 2 * pi * 9.685 / 12.398419297617678;
        expect(close(q.first, k * std::sqrt(2.0)) && close(q.second, k / std::sqrt(2.0) * 100 / 1070),
               "Q and dQ match analytic 90 degree geometry");
        s.excludedCrystals.insert(1);
        auto selected = Spectroscopy::combine(s, c, scans, cancel);
        expect(!selected.included[1] &&
                   close(selected.total[10], 10 * (10 + .5 * selected.energyTransferEv[10]), 1e-5),
               "manual exclusion removes crystal contribution");
        s.modules = {"VB"};
        selected = Spectroscopy::combine(s, c, scans, cancel);
        expect(selected.included[0] && !selected.included[60] && selected.modules.size() == 1,
               "module selection is applied");
        s.qMax = .01;
        expect(throws([&] { Spectroscopy::combine(s, c, scans, cancel); }),
               "empty Q selection fails without invented output");
        s = SpectrumSettings();
        s.elasticFile = elastic;
        auto overlapping = rois;
        overlapping.assign(1, {1, 1, 2, 2}, {8, 8});
        auto ov = Spectroscopy::calibrate(s, overlapping, cancel);
        expect(ov.overlapPixels == 2 && ov.filteredPixels[0].isEmpty() && ov.filteredPixels[1].isEmpty() &&
                   !ov.fits[0].accepted,
               "overlap pixels removed from every affected crystal");
        s.removeOverlap = false;
        ov = Spectroscopy::calibrate(s, overlapping, cancel);
        expect(ov.filteredPixels[0].size() == 2 && ov.filteredPixels[1].size() == 2,
               "overlap removal can be disabled explicitly");
        s.removeOverlap = true;
        s.autoRoi = true;
        s.roiSize = 2;
        s.shifts[0] = {1, 0};
        auto adjusted = Spectroscopy::calibrate(s, rois, cancel);
        expect(adjusted.original.items()[0].rect == QRect(1, 1, 2, 2) &&
                   adjusted.adjusted.items()[0].rect == QRect(1, 0, 2, 2),
               "auto recenter and manual shift preserve original ROI");
        s.autoRoi = false;
        s.shifts[0] = {};
        expect(throws([&] { Spectroscopy::extract(s, c, {xrs, xrs}, cancel); }), "duplicate scans rejected");
        auto grid = temp.path() + "/4_grid_scan_20261106000000_1.nxs";
        expect(QFile::copy(xrs, grid) && throws([&] { Spectroscopy::extract(s, c, {grid}, cancel); }),
               "grid_scan is not accepted as a spectroscopy scan");
        auto badEnergy = scans;
        badEnergy[1].energyKev.fill(20, badEnergy[1].energyKev.size());
        expect(throws([&] { Spectroscopy::combine(s, c, badEnergy, cancel); }),
               "non-overlapping energy-transfer ranges cannot be combined");
        auto noFluxDir = temp.path() + "/without-i0";
        expect(QDir().mkpath(noFluxDir), "create missing-I0 fixture directory");
        auto noFlux = SpectrumFixture::create(noFluxDir, false, false, false);
        expect(throws([&] { Spectroscopy::extract(s, c, {noFlux}, cancel); }),
               "missing required I0 produces an error");
        s.normalizeXrs = false;
        auto unnormalized = Spectroscopy::extract(s, c, {noFlux}, cancel);
        expect(unnormalized[0].glitches.isEmpty() && unnormalized[0].i0Path.isEmpty() &&
                   close(unnormalized[0].filtered[0][0], 25),
               "normalization off reads raw counts without requiring I0");
        s.normalizeXrs = true;
        auto pending = rois;
        pending.clear(2);
        expect(throws([&] { Spectroscopy::calibrate(s, pending, cancel); }), "pending ROI blocks processing");
        cancel.store(true);
        expect(throws([&] { Spectroscopy::calibrate(s, rois, cancel); }),
               "cancellation interrupts processing");
        cancel.store(false);
        QString errorText;
        auto output = temp.path() + "/result";
        s.saveIndividualCrystals = true;
        expect(Spectroscopy::saveResult(output, s, c, scans, result, &errorText),
               "results and provenance saved as a new directory");
        QFile info(output + "/spectrum_info.json");
        expect(info.open(QIODevice::ReadOnly), "processing provenance can be reopened");
        auto object = QJsonDocument::fromJson(info.readAll()).object();
        expect(object.value("combination").toString().contains("no averaging") &&
                   QFileInfo::exists(output + "/VB-A1_data.txt") &&
                   QFileInfo::exists(output + "/adjusted_roi.roi.json") &&
                   QFileInfo::exists(output + "/spectrum_masks.json"),
               "saved outputs contain physical convention, individual curves, ROIs and masks");
        expect(!Spectroscopy::saveResult(output, s, c, scans, result, &errorText),
               "existing result directory never overwritten");
        s.saveIndividualCrystals = false;
        const auto minimal = temp.path() + "/minimal";
        expect(Spectroscopy::saveResult(minimal, s, c, scans, result, &errorText) &&
                   !QFileInfo::exists(minimal + "/VB-A1_data.txt") &&
                   !QFileInfo::exists(minimal + "/spectrum_info.txt") &&
                   QFileInfo::exists(minimal + "/spectrum_all_data.txt") &&
                   QFileInfo::exists(minimal + "/spectrum_info.json"),
               "default spectroscopy save keeps the complete crystal table and a single provenance file");
        auto saved = SpectrumProcessing::stitch({output + "/spectra.h5"}, {}, cancel);
        expect(saved.energyEv == result.energyTransferEv && saved.crystals["VB-A1"] == result.crystals[0],
               "step five saves an HDF5 spectrum that can be loaded for processing");
        auto first = temp.path() + "/part-a.h5", second = temp.path() + "/part-b.h5";
        SpectrumProcessing::save(first, {{0, 1, 2}, {{"A", {1, 2, 3}}, {"B", {10, 20, 30}}}, "counts", {}});
        {
            ImagingH5 hdf(second, true);
            const double axis[]{.003, .002, .001};
            const double values[]{40, 5, 50, 7, 60, 9};
            hdf.write("/axis", {3}, axis);
            hdf.writeStrings("/labels", {"B", "A"});
            hdf.write("/values", {3, 2}, values);
        }
        SpectrumHdfLayout external{"/axis", "/labels", "/values", "counts", true, true};
        auto converted = SpectrumProcessing::stitch({second}, external, cancel);
        auto convertedPath = temp.path() + "/converted.h5";
        SpectrumProcessing::save(convertedPath, converted);
        auto stitched = SpectrumProcessing::stitch({first, convertedPath, first}, {}, cancel);
        expect(stitched.energyEv == QVector<double>({0, 1, 2, 3}) &&
                   stitched.crystals["A"] == QVector<double>({1, 5.5, 5, 5}) &&
                   stitched.crystals["B"] == QVector<double>({10, 40, 40, 40}) &&
                   stitched.sources.size() == 2,
               "align crystal names and energy points, average overlap and ignore repeated input files");
        auto wide = SpectrumProcessing::load(first, {});
        ProcessedSpectrum edge{{1, 2}, {{"A", {50, 60}}, {"C", {9, 10}}}, "counts", {"edge"}};
        auto replaced = SpectrumProcessing::replaceEdges(wide, {edge}, cancel);
        expect(replaced.energyEv == wide.energyEv && replaced.crystals["A"] == QVector<double>({1, 50, 60}) &&
                   replaced.crystals["B"] == wide.crystals["B"] && !replaced.crystals.contains("C") &&
                   replaced.pointSources["A"] == QVector<int>({0, 1, 1}),
               "near-edge replacement preserves wide axes, unmeasured crystals and source identity");
        expect(throws([&] { SpectrumProcessing::replaceEdges(wide, {edge, edge}, cancel); }),
               "overlapping replacements require a source decision");
        auto stitchedPath = temp.path() + "/stitched.h5";
        SpectrumProcessing::save(stitchedPath, replaced);
        auto reopened = SpectrumProcessing::load(stitchedPath, {});
        expect(reopened.crystals == replaced.crystals && reopened.wideCrystals == wide.crystals &&
                   reopened.pointSources == replaced.pointSources && reopened.sources == replaced.sources,
               "stitched HDF5 retains the original Compton reference and per-point provenance");
        QVector<double> energy, line, compton;
        for (int i = 0; i <= 100; ++i) {
            double e = i * .1, u = 2 * (e - 4.2) / 3.4;
            energy.append(e);
            line.append(8 + .7 * e + (i == 50 ? 13 : 0));
            compton.append(3 + 27 * std::pow(1 + std::expm1(std::log(2.) / 2.5) * u * u, -2.5));
        }
        auto linear = SpectrumProcessing::fit(energy, line, {false, {{0, 2}, {8, 10}}}, cancel);
        expect(close(linear.corrected[50], 13, 1e-9) && close(linear.corrected[10], 0, 1e-9),
               "linear fit subtracts independent sidebands and keeps excluded signal peak");
        auto secondLine = line;
        for (qsizetype i = 0; i < energy.size(); ++i)
            secondLine[i] = 20 - .4 * energy[i] + (i == 50 ? 5 : 0);
        ProcessedSpectrum edgeOnly{energy, {{"A", line}, {"B", secondLine}}, "counts", {}};
        edgeOnly.geometry["B"].qMean = 12;
        const auto edgePath = temp.path() + "/edge_only.h5";
        SpectrumProcessing::save(edgePath, edgeOnly);
        const auto direct = analyzeLinear(SpectrumProcessing::load(edgePath, {}), {{0, 2}, {8, 10}}, cancel);
        expect(direct.failures.isEmpty() && direct.crystals.size() == 2 && !direct.crystals.value("B").high &&
                   close(direct.crystals.value("A").fit.corrected.value(50), 13) &&
                   close(direct.crystals.value("B").fit.corrected.value(50), 5) &&
                   direct.parameters.value("background_mode").toString() == "linear_only",
               "edge-only linear processing fits high-q and unknown-q crystals independently without a wide "
               "scan");
        ProcessedSpectrum sampled;
        sampled.crystalEnergyEv = {{"VB-A1", {0., 1., 2., 3., 4.}}, {"VB-A2", {.5, 1.5, 2.5, 3.5}}};
        sampled.crystals = {{"VB-A1", {1., 2., 3., 4., 5.}}, {"VB-A2", {10., 12., 14., 16.}}};
        const auto sum = SpectrumProcessing::selectSamples(sampled, {"VB-A1", "VB-A2"}, 0., 4.);
        const auto within = SpectrumProcessing::selectSamples(sampled, {"VB-A1", "VB-A2"}, 1., 3.);
        const auto single = SpectrumProcessing::selectSamples(sampled, {"VB-A1"}, 1., 3.);
        expect(sum.energyEv == QVector<double>{1., 2., 3.} && sum.intensity == QVector<double>{13., 16., 19.} &&
                   within.energyEv == QVector<double>{2.} && within.intensity == QVector<double>{16.} &&
                   single.energyEv == QVector<double>{1., 2., 3.} && single.intensity == QVector<double>{2., 3., 4.},
               "preview sums on shared coverage and uses only samples inside the selected energy interval");
        sampled.intensityUnit = "counts";
        sampled.sources = {"compton"};
        ProcessedSpectrum detailed{{1.25, 2.25, 2.75},
                                    {{"VB-A1", {60., 80., 100.}}, {"VB-A2", {120., 140., 160.}}},
                                    "counts", {"near-a", "near-b"}};
        detailed.geometry["VB-A1"].qMean = 4.;
        const auto joined = SpectrumProcessing::spliceCompton(sampled, detailed, true, cancel);
        const auto &joinedA = joined.crystals["VB-A1"];
        expect(joined.energyEv == QVector<double>{0., .5, 1., 1.25, 2.25, 2.75, 3., 3.5, 4.} &&
                   joinedA[0] == 1. && std::isnan(joinedA[1]) && joinedA[3] == 30. && joinedA[4] == 40. &&
                   joinedA[5] == 50. && joinedA[6] == 4. && std::isnan(joinedA[7]) &&
                   joined.pointSources["VB-A1"][3] == 1 && joined.pointSources["VB-A1"][6] == 0 &&
                   joined.geometry.value("VB-A1").qMean == 4.,
               "contained near-edge ranges replace coarse points while retaining distinct per-crystal energies");
        detailed.energyEv = {7., 7.5, 8.};
        const auto disjoint = SpectrumProcessing::spliceCompton(sampled, detailed, false, cancel);
        expect(disjoint.energyEv == QVector<double>{0., .5, 1., 1.5, 2., 2.5, 3., 3.5, 4., 7., 7.5, 8.} &&
                   disjoint.crystals["VB-A1"].last() == 100. && disjoint.crystals["VB-A2"].last() == 160.,
               "disjoint ranges retain only measured energies and unnormalized intensity when requested");
        detailed.energyEv = {3.25, 4., 5.};
        const auto partial = SpectrumProcessing::spliceCompton(sampled, detailed, false, cancel);
        expect(partial.energyEv == QVector<double>{0., .5, 1., 1.5, 2., 2.5, 3., 3.25, 4., 5.} &&
                   partial.crystals["VB-A1"][8] == 80.,
               "partially overlapping scans keep the near-edge points and the unoverlapped wide-scan tail");
        transmissionRegression(temp.path());
        valenceRegression(temp.path());
        const auto ncm = qEnvironmentVariable("XRI_VALENCE_NCM");
        if (!ncm.isEmpty())
            measuredValenceRegression(ncm);
        const auto graphite = qEnvironmentVariable("XRI_GRAPHITE_14517");
        if (!graphite.isEmpty())
            measuredGraphiteRegression(graphite);
        auto pearson = SpectrumProcessing::fit(energy, compton, {true, {{0, 10}}}, cancel);
        expect(close(pearson.centerEv, 4.2, 1e-5) && close(pearson.fwhmEv, 3.4, 1e-5) &&
                   close(pearson.exponent, 2.5, 1e-4) && close(pearson.corrected[42], 0, 1e-5),
               "Pearson VII fit recovers known Compton center, FWHM and shape");
        auto withGap = line;
        withGap[55] = NAN;
        StagedBackgroundSettings plan;
        plan.windows[int(BackgroundComponent::Polynomial)] = {{0, 10}};
        plan.protectedWindows = {{4.8, 5.2}};
        const auto protectedLine = fitBackgroundStages(plan, energy, withGap, {}, cancel);
        expect(close(protectedLine.total.corrected[50], 13, 1e-9) &&
                   std::isnan(protectedLine.total.background[55]) && std::isnan(protectedLine.total.corrected[55]),
               "positive near-edge signal is excluded from the fit and masked samples stay masked");
        auto curved = withGap;
        for (qsizetype i = 0; i < energy.size(); ++i)
            curved[i] += .07 * energy[i] * energy[i];
        plan.polynomialOrder = 2;
        const auto polynomial = fitBackgroundStages(plan, energy, curved, {}, cancel);
        const auto polyFit = polynomial.terms.value(BackgroundComponent::Polynomial);
        expect(close(polyFit.rSquared, 1.) && close(polynomial.total.corrected[50], 13.) &&
                   close(polynomial.total.corrected[80], 0.) && std::isnan(polynomial.total.corrected[55]) &&
                   polyFit.parameters.value("coefficients_ascending").toArray().size() == 3,
               "a quadratic background fits protected windows and retains masked samples");
        plan.polynomialOrder = 1;

        const QVector<double> uniformEnergy{0., 1., 2., 3., 4., 5., 6.};
        const QVector<double> impulse{0., 0., 0., 1., 0., 0., 0.};
        const auto filtered = SpectrumProcessing::savitzkyGolay(uniformEnergy, impulse, 5, 2);
        expect(close(filtered[3], 17. / 35.) && close(filtered[2], 12. / 35.),
               "Savitzky–Golay uses the expected five-point quadratic weights");
        const QVector<double> unevenEnergy{0., .7, 1.9, 3.4, 4., 6., 7.5, 8., 8.2, 10., 13., 14.};
        QVector<double> unevenCurve;
        for (const double e : unevenEnergy)
            unevenCurve.append(e * e + (e < 8. ? 0. : 200.));
        unevenCurve[0] = NAN;
        const auto segmented = SpectrumProcessing::savitzkyGolay(unevenEnergy, unevenCurve, 7, 2, {7});
        expect(std::isnan(segmented[0]) &&
                   std::equal(segmented.cbegin() + 1, segmented.cend(), unevenCurve.cbegin() + 1,
                              [](double a, double b) { return close(a, b); }),
               "Savitzky–Golay preserves quadratic signals on irregular grids within each segment and preserves gaps");
        plan.protectedWindows.clear();
        plan.windows[int(BackgroundComponent::ComptonPeak)] = {{0, 10}};
        QVector<double> reduced;
        for (const double value : compton)
            reduced.append(value - 3.);
        const auto peakOnly = fitBackgroundComponent(BackgroundComponent::ComptonPeak, plan, energy, reduced, {}, cancel);
        expect(close(peakOnly.peakHeight, 27, 1e-5) && close(peakOnly.centerEv, 4.2, 1e-5) &&
                   close(peakOnly.corrected[0], 0, 1e-5),
               "the Compton peak component has a fixed zero baseline");

        plan.hfTable = temp.filePath("test-profiles.dat");
        QFile hfTable(plan.hfTable);
        if (!hfTable.open(QIODevice::WriteOnly))
            throw std::runtime_error("could not write the synthetic HF table");
        hfTable.write("#S 6 C\n#UOCCUP 2 2\n#UBIND 8 284\n#L pz total L1 K\n"
                      "0 2 1 1\n1 1 .2 .8\n2 .6 .1 .5\n5 .2 .03 .17\n10 .05 .01 .04\n");
        hfTable.close();
        plan.composition = "C:1";
        expect(backgroundHfShells(plan.hfTable, plan.composition).value("C:2").bindingEv == 284.,
               "the selectable HF shell identifiers preserve the tabulated binding energies");
        const auto builtinShells = backgroundHfShells({}, "O:2, Ni:1, Kr:1, K:1");
        const auto selection = resolveHfShellSelection(builtinShells, {"O:K", "Ni:L2", "Ni:L3", "Kr:L23", "K:M4"});
        expect(selection.identifiers == QStringList{"O:1", "Ni:3", "Kr:3", "Kr:4"} &&
                   selection.missing == QStringList{"K:M4"} && builtinShells.value("Ni:3").edge == "L23",
               "absorption edges resolve to the actual Biggs profiles, including combined and split spin-orbit shells");
        expect(resolveHfShellSelection(builtinShells, {"Ni:3"}).identifiers == QStringList{"Ni:3"},
               "legacy numbered selections remain valid");
        plan.hfShells = {"C:K"};
        plan.windows[int(BackgroundComponent::HfCore)] = {{350, 900}};
        plan.windows[int(BackgroundComponent::Asymmetry)] = {{15, 180}};
        const SpectrumGeometry geometry{5., 9.69, 60.};
        QVector<double> broadEnergy, positive, odd;
        for (int e = 0; e <= 1000; e += 5) {
            broadEnergy.append(e);
            positive.append(e == 500 ? NAN : 50.);
            odd.append(e < 93 ? 10. : -10.);
        }
        const auto hfFit = fitBackgroundComponent(BackgroundComponent::HfCore, plan, broadEnergy, positive,
                                                  geometry, cancel);
        expect(hfFit.parameters.value("scale").toDouble() > 0. && hfFit.background[30] == 0. &&
                   hfFit.background[80] > 0. && std::isnan(hfFit.background[100]) &&
                   hfFit.parameters.value("resolved_shells").toObject().value("C:2") == "K",
               "the custom table's named K shell drives the fit and its actual identifier is recorded");
        const auto oddFit = fitBackgroundComponent(BackgroundComponent::Asymmetry, plan, broadEnergy, odd,
                                                   geometry, cancel);
        expect(oddFit.background[12] * oddFit.background[24] < 0.,
               "the asymmetry correction is signed on opposite sides of the crystal's Compton center");
        plan.hfShells.clear();
        expect(throws([&] { fitBackgroundComponent(BackgroundComponent::HfCore, plan, broadEnergy, positive,
                                                  geometry, cancel); }),
               "HF fitting requires explicit shell selection");
        const auto stagedPath = temp.filePath("staged-background.h5");
        SpectrumProcessing::save(stagedPath, {energy, {{"A", withGap}}, "counts", {}},
                                 {{"A", protectedLine.total}},
                                 {{"linear", {{"A", protectedLine.total.background}}}});
        ImagingH5 stagedFile(stagedPath);
        const auto savedLine = stagedFile.read("/entry/spectrum/background_linear");
        expect(close(savedLine[50], protectedLine.total.background[50]) && std::isnan(savedLine[55]),
               "HDF5 export keeps each background component and its missing samples");
        const auto textPath = temp.filePath("staged-background.txt");
        const ProcessedSpectrum textSpectrum{energy, {{"A", withGap}}, "counts", {}};
        const QMap<QString, CrystalBackground> textFits{{"A", protectedLine.total}};
        const QMap<QString, QMap<QString, QVector<double>>> textComponents{
            {"linear", {{"A", protectedLine.total.background}}}};
        SpectrumProcessing::saveText(textPath, textSpectrum, textFits, textComponents);
        QFile savedText(textPath);
        if (!savedText.open(QIODevice::ReadOnly))
            throw std::runtime_error("could not open the exported text spectrum");
        const auto lines = savedText.readAll().split('\n');
        savedText.close();
        const auto signal = lines.value(51).split('\t'), gap = lines.value(56).split('\t');
        expect(lines.size() == energy.size() + 2 &&
                   lines.first() == "Energy Transfer (eV)\tA_input\tA_background_linear\tA_background_total\tA_corrected" &&
                   signal.size() == 5 && signal.value(0).toDouble() == energy[50] &&
                   signal.value(2).toDouble() == savedLine[50] && close(signal.value(4).toDouble(), 13.) &&
                   gap == QList<QByteArray>{QByteArray::number(energy[55], 'g', 17), "nan", "nan", "nan", "nan"},
               "text export preserves the energy grid, full-precision intensities, background columns and gaps");
        expect(throws([&] { SpectrumProcessing::saveText(textPath, textSpectrum, textFits, textComponents); }),
               "text export never overwrites an existing spectrum");
        auto correctedPath = temp.path() + "/corrected.h5";
        SpectrumProcessing::save(correctedPath, {energy, {{"A", line}, {"B", compton}}, "counts", {}},
                                 {{"A", linear}});
        SpectrumHdfLayout correctedLayout;
        correctedLayout.intensity = "/entry/spectrum/corrected";
        auto corrected = SpectrumProcessing::stitch({correctedPath}, correctedLayout, cancel);
        expect(corrected.crystals.size() == 1 && close(corrected.crystals["A"][50], 13),
               "exported corrected matrix preserves the fitted crystal and omits unprocessed rows");
        if (argc > 1) {
            QDir().mkpath(QString::fromLocal8Bit(argv[1]));
            auto directory = QString::fromLocal8Bit(argv[1]);
            SpectrumFixture::create(directory, true);
            SpectrumFixture::create(directory, false);
            SpectrumFixture::create(directory, false, true);
        }
    } catch (const std::exception &e) {
        std::cerr << "UNEXPECTED " << e.what() << '\n';
        ++failures;
    }
    return failures ? 1 : 0;
}
