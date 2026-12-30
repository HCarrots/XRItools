#include "ArtifactCatalogTests.h"
#include "AirFixture.h"
#include "AirImageData.h"
#include "BondVolume.h"
#include "save/ArtifactCatalogQt.h"
#include "ImagingFixture.h"
#include "Save.h"
#include "SpectrumFixture.h"
#include "SpectrumProcessing.h"
#include "qmerge/QMerge.h"
#include <QCoreApplication>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <iostream>

namespace {
void require(bool condition, const QString &message) {
    if (!condition)
        ImageUtil::fail(message);
}

QByteArray read(const QString &path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), path + ": " + file.errorString());
    return file.readAll();
}

void write(const QString &path, const QByteArray &data) {
    QFile file(path);
    require(file.open(QIODevice::WriteOnly) && file.write(data) == data.size(), path + ": " + file.errorString());
}

QJsonArray sorted(QSet<QString> names) {
    auto list = names.values();
    list.sort(Qt::CaseSensitive);
    return QJsonArray::fromStringList(list);
}

void jsonStructure(const QJsonValue &node, const QString &parent, QSet<QString> &keys, QSet<QString> &schemas) {
    if (node.isObject()) {
        const auto object = node.toObject();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            const auto path = parent + "/" + it.key();
            keys.insert(path);
            if (it.key() == "schema" && it.value().isString())
                schemas.insert(path + "=" + it.value().toString());
            jsonStructure(it.value(), path, keys, schemas);
        }
    } else if (node.isArray()) {
        for (const auto &item : node.toArray())
            jsonStructure(item, parent + "/[]", keys, schemas);
    }
}

void addJsonStructure(QJsonObject &signature, const QByteArray &content, const QString &source) {
    QJsonParseError error;
    const auto json = QJsonDocument::fromJson(content, &error);
    require(error.error == QJsonParseError::NoError, source + ": " + error.errorString());
    QSet<QString> keys, schemas;
    jsonStructure(json.isArray() ? QJsonValue(json.array()) : QJsonValue(json.object()), {}, keys, schemas);
    signature.insert("keys", sorted(keys));
    signature.insert("schemas", sorted(schemas));
}

void hdfStructure(const QString &file, const QString &path, QJsonObject &objects) {
    const auto node = HdfFile::inspect(file, path);
    QSet<QString> names;
    QString schema, version;
    for (const auto &[name, value] : node.attributes) {
        names.insert(name);
        if (name == "schema")
            schema = value;
        else if (name == "version")
            version = value;
    }
    QJsonArray shape;
    for (const auto dim : node.dims)
        shape.append(qint64(dim));
    if (!node.group || !names.isEmpty()) {
        QJsonObject signature{{"dtype", node.type}, {"shape", shape}, {"attributes", sorted(names)}};
        if (!schema.isEmpty())
            signature.insert("schema", schema);
        if (!version.isEmpty())
            signature.insert("version", version);
        objects.insert(path, signature);
    }
    if (node.group)
        for (const auto &child : HdfFile::children(file, path))
            hdfStructure(file, child.path, objects);
}

QJsonObject fingerprint(const QDir &directory, const QString &scratch) {
    QJsonObject tree;
    QDirIterator files(directory.path(), QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const auto path = files.next();
        const auto info = files.fileInfo();
        const auto relative = directory.relativeFilePath(path);
        if (info.isDir()) {
            tree.insert(relative + "/", QJsonObject{{"directory", true}});
            continue;
        }
        QJsonObject item{{"bytes", info.size()}};
        if (relative.endsWith(".h5", Qt::CaseInsensitive) || relative.endsWith(".hdf5", Qt::CaseInsensitive)) {
            QJsonObject objects;
            hdfStructure(path, "/", objects);
            item.insert("hdf5", objects);
            const QString diagnostic = "/entry/bond/direct/crystal_json";
            if (objects.contains(diagnostic)) {
                auto embedded = ImagingH5(path).text(diagnostic).toUtf8();
                embedded.replace(scratch.toUtf8(), "$FIXTURE");
                QJsonObject signature{{"normalized_bytes", qint64(embedded.size())}};
                addJsonStructure(signature, embedded, path + diagnostic);
                item.insert("embedded_diagnostics", signature);
            }
        } else if (relative.endsWith(".json") || relative.endsWith(".txt") || relative.endsWith(".log") ||
                   relative.endsWith(".tsv")) {
            auto content = read(path);
            content.replace(scratch.toUtf8(), "$FIXTURE");
            content.replace("\r\n", "\n");
            item.insert("normalized_bytes", qint64(content.size()));
            if (relative.endsWith(".json"))
                addJsonStructure(item, content, path);
        }
        tree.insert(relative, item);
    }
    return tree;
}

QJsonObject comparable(QJsonObject fingerprints) {
    for (const auto &workflow : fingerprints.keys()) {
        auto files = fingerprints[workflow].toObject();
        for (const auto &path : files.keys()) {
            auto file = files[path].toObject();
            // Text products may contain the absolute fixture path. For IXS it is embedded in HDF5.
            if (file.contains("normalized_bytes") || file.contains("embedded_diagnostics"))
                file.remove("bytes");
            // These two summaries contain non-deterministic elapsed times.
            if ((workflow == "imaging" && path == "summary.json") ||
                (workflow == "ixs" && path == "volume_inputs/bond_summary.json") || workflow == "imaging-reports")
                file.remove("normalized_bytes");
            files[path] = file;
        }
        fingerprints[workflow] = files;
    }
    return fingerprints;
}

void checkManifestsAndStrip(QJsonObject &actual) {
    using namespace ArtifactCatalog;
    for (const auto *entry : byScope(Scope::Result)) {
        if (entry->schema != Type::Run)
            continue;
        const auto phase = QString::fromLatin1(entry->phase);
        auto files = actual[phase].toObject();
        QString path;
        for (const auto &candidate : files.keys())
            if (matchResultPath(phase, candidate) == entry) {
                require(path.isEmpty(), "More than one result manifest for " + phase);
                path = candidate;
            }
        const auto manifest = files.take(path).toObject();
        const auto keys = manifest["keys"].toArray();
        require(manifest["schemas"].toArray().contains("/schema=" + ConfigDoc::schema(ConfigDoc::Type::Run)) &&
                    keys.contains("/status") && keys.contains("/artifacts/[]/sha256") &&
                    keys.contains("/artifacts/[]/bytes") && keys.contains("/artifacts/[]/path") &&
                    keys.contains("/artifacts/[]/role"),
                "Missing or incomplete result manifest for " + phase);
        actual[phase] = files;
    }
}

const QJsonObject fixtureZeroSources{{"1_test", "table"}, {"2_second", "table"}};

// All three scans in this fixture start with valid counts, including the descending scan.
QJsonObject expectedFirstFrameFilter() {
    const auto record = [](const QString &role, const QString &file, double energy) {
        return QJsonObject{{"role", role}, {"file", file}, {"energy_keV", energy}, {"omitted_crystals", QJsonArray{}}};
    };
    return {{"sample", true}, {"elastic", true}, {"frame_index", 0},
            {"criterion", "integrated_counts_equal_zero_before_air_subtraction"}, {"integration", "filtered"},
            {"scans", QJsonArray{record("elastic", "1_scan_20261106000000_1.nxs", 9.680),
                                 record("sample", "2_scan_20261106000000_1.nxs", 9.685),
                                 record("sample", "3_scan_20261106000000_1.nxs", 9.685 + .010)}}};
}

QJsonObject permittedChanges(QJsonObject expected) {
    // P2 renames three IXS artifacts, removes duplicate spectroscopy exports by default,
    // and adds versioned root schema attributes. All other nodes still come from P0.
    auto imaging = expected["imaging"].toObject();
    auto resolved = imaging["config.resolved.json"].toObject();
    auto keys = resolved["keys"].toVariant().toStringList();
    keys.removeAll("/runtime/output_dir");
    keys.append({"/schema", "/version"});
    keys.sort();
    resolved["keys"] = QJsonArray::fromStringList(keys);
    resolved["schemas"] = QJsonArray{"/schema=" + ConfigDoc::schema(ConfigDoc::Type::ImagingResolved)};
    resolved["normalized_bytes"] = resolved["normalized_bytes"].toInt() + 7;
    imaging["config.resolved.json"] = resolved;
    expected["imaging"] = imaging;

    auto ixs = expected["ixs"].toObject();
    ixs["volume_inputs/bond_inputs.h5"] = ixs.take("volume_inputs/tomography_inputs.h5");
    ixs["volume_inputs/bond_validation.json"] = ixs.take("volume_inputs/input_validation.json");
    ixs["volume_inputs/bond_summary.json"] = ixs.take("volume_inputs/summary.json");
    // The new per-crystal zero provenance is present in both diagnostic records.
    const auto withZeroSources = [](QJsonObject record, const QString &prefix) {
        auto fields = record["keys"].toVariant().toStringList();
        const auto path = prefix + "/energy_zero_source";
        fields.append(path);
        for (const auto &key : fixtureZeroSources.keys())
            fields.append(path + "/" + key);
        fields.sort();
        record["keys"] = QJsonArray::fromStringList(fields);
        return record;
    };
    auto volume = ixs["volume.h5"].toObject();
    auto embedded = withZeroSources(volume["embedded_diagnostics"].toObject(), "/diagnostics");
    const auto extra = QJsonDocument(QJsonObject{{"energy_zero_source", fixtureZeroSources}}).toJson(QJsonDocument::Compact);
    // Replace the enclosing braces with a single separating comma.
    embedded["normalized_bytes"] = embedded["normalized_bytes"].toInteger() + extra.size() - 1;
    volume["embedded_diagnostics"] = embedded;
    ixs["volume.h5"] = volume;
    ixs["volume_inputs/bond_summary.json"] = withZeroSources(ixs["volume_inputs/bond_summary.json"].toObject(), {});
    expected["ixs"] = ixs;
    auto spectroscopy = expected["spectroscopy"].toObject();
    for (const auto &path : {"spectrum_info.txt", "VB-A1_data.txt", "VB-A2_data.txt", "VD-A1_data.txt"})
        spectroscopy.remove(path);
    // Only the new processing record may extend the existing JSON fingerprint.
    auto info = spectroscopy["spectrum_info.json"].toObject();
    const QJsonObject addition{{"first_frame_filter", expectedFirstFrameFilter()}};
    QSet<QString> addedKeys, schemas;
    jsonStructure(addition, {}, addedKeys, schemas);
    auto fields = info["keys"].toVariant().toStringList();
    fields.append(addedKeys.values());
    fields.sort();
    info["keys"] = QJsonArray::fromStringList(fields);
    // Drop the outer "{\n" and "}\n" and add the separating comma.
    info["normalized_bytes"] = info["normalized_bytes"].toInteger() + QJsonDocument(addition).toJson().size() - 3;
    spectroscopy["spectrum_info.json"] = info;
    // Standalone step 5 files also carry the acquisition geometry and scan
    // count in the existing optional processing_json field.
    auto spectrum = spectroscopy["spectra.h5"].toObject();
    auto nodes = spectrum["hdf5"].toObject();
    nodes["/entry/spectrum/processing_json"] = QJsonObject{{"dtype", "UTF-8 / variable string"},
                                                          {"attributes", QJsonArray{}},
                                                          {"shape", QJsonArray{}}};
    spectrum["hdf5"] = nodes;
    spectroscopy["spectra.h5"] = spectrum;
    expected["spectroscopy"] = spectroscopy;

    using Type = ConfigDoc::Type;
    struct RootChange {
        const char *workflow, *file;
        Type schema;
        int bytes; // Physical size observed with the baseline HDF5 writer after adding the root metadata.
    };
    const RootChange roots[]{
        {"imaging", "calibration.h5", Type::ImagingCalibration, 0},
        {"imaging", "tomography_inputs.h5", Type::ImagingInputs, 36617},
        {"imaging", "reconstruction.h5", Type::ImagingResult, 15339},
        {"imaging", "reconstruction_nnls.h5", Type::ImagingResult, 15339},
        {"imaging", "reconstruction_tv.h5", Type::ImagingResult, 15339},
        {"imaging", "solver_diagnostics.h5", Type::ImagingDiagnostics, 344166},
        {"ixs", "volume.h5", Type::BondV2, 0},
        {"ixs", "volume_inputs/bond_inputs.h5", Type::BondInputs, 14464},
        {"ixs", "volume_inputs/calibration.h5", Type::BondCalibration, 0},
        {"near-edge", "edge.h5", Type::SpectrumHdf, 21702},
        {"spectroscopy", "spectra.h5", Type::SpectrumHdf, 21618},
    };
    for (const auto &change : roots) {
        auto files = expected[change.workflow].toObject();
        auto file = files[change.file].toObject();
        QJsonObject group = file["hdf5"].toObject();
        auto root = group["/"].toObject();
        auto attributes = root["attributes"].toVariant().toStringList();
        if (!attributes.contains("schema"))
            attributes.append("schema");
        attributes.append("version");
        attributes.sort();
        group["/"] = QJsonObject{{"dtype", "Group"}, {"shape", QJsonArray{}},
                                 {"attributes", QJsonArray::fromStringList(attributes)},
                                 {"schema", ConfigDoc::schema(change.schema)},
                                 {"version", QString::number(ConfigDoc::version(change.schema))}};
        file["hdf5"] = group;
        if (change.bytes)
            file["bytes"] = change.bytes;
        files[change.file] = file;
        expected[change.workflow] = files;
    }
    return expected;
}

template <class Writer> bool throws(Writer &&writer) {
    try {
        writer();
        return false;
    } catch (const std::exception &) {
        return true;
    }
}

void checkPrimitives(const QTemporaryDir &scratch) {
    const QDir root(scratch.path());
    auto checkCommit = [&](const QString &name, auto commit, bool directory) {
        const auto final = root.filePath(name);
        const auto writeRecord = [&](const QString &path) {
            FileCommit::writeBytes(directory ? QDir(path).filePath("data.txt") : path, "original");
        };
        require(throws([&] {
            commit(final, [&](const QString &path) {
                writeRecord(path);
                ImageUtil::fail("test writer failure");
            });
        }), "commit_atomic: writer throws");
        require(!QFileInfo::exists(final) && root.entryList(QDir::AllEntries | QDir::NoDotAndDotDot |
                                                            QDir::Hidden).isEmpty(),
                "commit_atomic: clean staging and destination");
        commit(final, writeRecord);
        require(throws([&] { commit(final, writeRecord); }), "no_overwrite: results reject existing paths");
        const auto saved = directory ? QDir(final).filePath("data.txt") : final;
        require(read(saved) == "original", "no_overwrite: first result remains intact");
        if (directory)
            QDir(final).removeRecursively();
        else
            QFile::remove(final);
    };
    checkCommit("output.dat", FileCommit::commitFile, false);
    checkCommit("result", FileCommit::commitDirectory, true);

    const auto resolved = root.filePath("arbitrary-name.json");
    auto input = ImagingFixture::create(root.filePath("source"));
    ConfigDoc::save(resolved, ConfigDoc::Type::ImagingResolved, input);
    auto runtime = input["runtime"].toObject();
    runtime.remove("output_dir");
    input["runtime"] = runtime;
    const auto document = ConfigDoc::load(resolved);
    const auto roundtrip = root.filePath("roundtrip.json");
    ConfigDoc::save(roundtrip, document.type, document.payload);
    require(read(resolved) == read(roundtrip), "config_roundtrip: stable JSON bytes");
    require(document.type == ConfigDoc::Type::ImagingResolved && Imaging::loadConfig(resolved) == input,
            "config_schema_dispatch: resolved imaging can be renamed");
    require(ConfigDoc::load(root.filePath("source/config.json")).legacy,
            "config_schema_dispatch: unversioned imaging configuration remains readable");
    const auto oldConfig = Imaging::loadConfig(root.filePath("source/config.json"));
    require(!oldConfig["runtime"].toObject().contains("output_dir") &&
                !document.payload["runtime"].toObject().contains("output_dir"),
            "config_no_output_dir: loaded imaging configuration cannot choose the result directory");
    auto ixs = input;
    runtime["output_dir"] = root.filePath("old-output");
    ixs["runtime"] = runtime;
    ConfigDoc::save(roundtrip, ConfigDoc::Type::IxsConfig, ixs);
    require(!ConfigDoc::load(roundtrip).payload["runtime"].toObject().contains("output_dir"),
            "config_no_output_dir: IXS configuration omits the destination");

    const auto destination = root.filePath("run");
    RunDirectory::commit(destination, "imaging", [](const QString &path) {
        FileCommit::writeBytes(QDir(path).filePath("run.log"), "evidence");
    });
    const auto layout = RunDirectory::open(destination, "imaging");
    require(!layout.legacy && read(layout.path("run.log")) == "evidence", "manifest_load: completed result");
    require(RunDirectory::open(root.filePath("source"), "imaging").legacy, "manifest_load: legacy fallback");
    const auto failed = root.filePath("failed");
    require(throws([&] {
        RunDirectory::commit(failed, "imaging", [](const QString &path) {
            FileCommit::writeBytes(QDir(path).filePath("partial.txt"), "incomplete");
            ImageUtil::fail("test failed run");
        });
    }) && throws([&] { RunDirectory::open(failed, "imaging"); }) &&
                QDir(failed).entryList(QDir::Files) == QStringList{RunDirectory::manifestName()},
            "manifest_load: failed runs publish only a manifest and cannot be loaded");

    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("settings"));
    QSettings old;
    old.setValue("lastDirectory", "previous-directory");
    old.sync();
    require(StateStore::lastDirectory(StateStore::Directory::Data) == "previous-directory",
            "state_migration: preserve the old value");
    QSettings migrated;
    require(!migrated.contains("lastDirectory") && migrated.value("paths/last/data") == "previous-directory",
            "state_migration: move rather than duplicate the key");
    using Derived = SavePaths::Derived;
    const QStringList names{"roi-drafts", "calibration-cache", "geometry-cache"};
    const auto fallback = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    for (int i = 0; i < names.size(); ++i)
        require(SavePaths::derivedRoot(Derived(i)) == QDir(fallback).filePath(names[i]), "derived_roots: local data");
    const std::atomic_bool stop{false};
    const auto withoutWorkspace = Imaging::run(oldConfig, stop);
    require(QFileInfo(withoutWorkspace.directory).absolutePath() == root.filePath("source"),
            "config_no_output_dir: runs with no workspace can save beside the sample");
    SavePaths::setRoot(root.path());
    for (int i = 0; i < names.size(); ++i)
        require(SavePaths::derivedRoot(Derived(i)) == root.filePath(names[i]), "derived_roots: workspace");
    auto next = [] {
        return SavePaths::uniqueFile(SavePaths::Workflow::Imaging, SavePaths::Kind::Config, "sample", "imaging", "json");
    };
    const auto allocated = next();
    require(QDir::isRelativePath(allocated) && allocated != next(), "unique paths without depending on the clock");
    const auto firstRun = Imaging::run(oldConfig, stop);
    const auto secondRun = Imaging::run(oldConfig, stop);
    require(firstRun.directory != secondRun.directory &&
                QFileInfo(firstRun.directory).absolutePath() == root.filePath("imaging/results") &&
                QFileInfo(secondRun.directory).absolutePath() == root.filePath("imaging/results"),
            "config_no_output_dir: each run receives an independent destination");
}

QJsonObject capture(const QTemporaryDir &scratch) {
    const std::atomic_bool stop{false};
    const auto imagingSource = scratch.filePath("imaging");
    const auto result = Imaging::run(ImagingFixture::create(imagingSource), stop);

    // Keep the baseline single-crystal reconstruction fingerprint. Use a separate
    // two-crystal run to exercise all three post-run diagnostic writers.
    const auto diagnostic = Imaging::run(
        ImagingFixture::create(scratch.filePath("report-source"), false, false, false, false, false, true), stop);
    const QDir reports(scratch.filePath("reports"));
    require(QDir().mkpath(reports.path()), reports.path());
    using ArtifactCatalog::findByRole;
    const std::pair<const char *, QJsonObject> savedReports[]{
        {"imaging.depth_validation", Imaging::validateDepth(diagnostic.directory, stop)},
        {"imaging.boundary_stability", Imaging::validateBoundaries(diagnostic.directory, stop)},
        {"imaging.psf_model_comparison", Imaging::comparePsfModels(diagnostic.directory, stop)},
    };
    QStringList reportPaths;
    for (const auto &[role, report] : savedReports) {
        const auto path = QString::fromLatin1(findByRole(role)->path);
        reportPaths.append(path);
        ImageUtil::saveJson(QDir(diagnostic.directory).filePath(path), report);
    }
    RunDirectory::appendArtifacts(diagnostic.directory, reportPaths, &stop);
    const auto reportResult = RunDirectory::open(diagnostic.directory, "imaging");
    for (const auto &path : reportPaths)
        require(QFile::copy(reportResult.path(path), reports.filePath(path)), "Missing report in run manifest: " + path);

    const QDir ixs(scratch.filePath("ixs-output"));
    require(QDir().mkpath(ixs.path()), ixs.path());
    auto directConfig = ImagingFixture::create(scratch.filePath("ixs-source"), false, false, false, false, false,
                                                true, 2, {1., 2.}, true);
    const auto geometry = scratch.filePath("geometry.tsv");
    write(geometry, "key\tq_inv_angstrom\tanalyzer_kev\tangle_deg\n1_test\t\t1\t30\n2_second\t\t2\t45\n");
    directConfig["direct"] = QJsonObject{{"q_geometry", geometry}, {"geometry_source", "reference"},
                                          {"monitor_normalized", false}};
    BondImaging::saveV2(ixs.filePath("volume.h5"), BondImaging::run(directConfig, stop), stop);
    require(BondImaging::loadV2(ixs.filePath("volume.h5")).diagnostics["energy_zero_source"].toObject() ==
                fixtureZeroSources,
            "IXS volume lost the analyzer energy sources");

    const auto spectroscopySource = scratch.filePath("spectroscopy");
    require(QDir().mkpath(spectroscopySource), spectroscopySource);
    SpectrumSettings settings;
    settings.elasticFile = SpectrumFixture::create(spectroscopySource, true);
    const QStringList sources{SpectrumFixture::create(spectroscopySource, false),
                              SpectrumFixture::create(spectroscopySource, false, true)};
    const auto calibration = Spectroscopy::calibrate(settings, SpectrumFixture::rois(), stop);
    const auto scans = Spectroscopy::extract(settings, calibration, sources, stop);
    const auto spectrum = Spectroscopy::combine(settings, calibration, scans, stop);
    const auto spectra = scratch.filePath("spectroscopy-output");
    QString error;
    const bool saved = Spectroscopy::saveResult(spectra, settings, calibration, scans, spectrum, &error);
    require(saved, error);
    const auto info = QJsonDocument::fromJson(read(QDir(spectra).filePath("spectrum_info.json"))).object();
    require(info["first_frame_filter"].toObject() == expectedFirstFrameFilter(),
            "First-frame settings or recorded acquisition order changed");

    const auto merged = scratch.filePath("q-merge-output");
    const QVector<QMerge::Source> states{QMerge::read({spectra})};
    const auto standalone = scratch.filePath("single-setting.h5");
    require(QFile::copy(QDir(spectra).filePath("spectra.h5"), standalone), "Cannot copy standalone spectrum");
    const auto isolated = QMerge::read({standalone});
    require(isolated.summedScans == scans.size() && !isolated.angles.isEmpty() &&
                isolated.crystals.size() == states[0].crystals.size(),
            "Standalone spectrum lost scan count or geometry");
    for (qsizetype i = 0; i < isolated.crystals.size(); ++i)
        require(std::abs(isolated.crystals[i].dq - states[0].crystals[i].dq) < 1.e-10,
                "Standalone spectrum changed crystal q width");
    QMerge::Settings binning;
    binning.maxGap = 1;
    QMerge::save(merged, states, QMerge::merge(states, binning, stop), stop);
    require(!RunDirectory::open(merged, "q_merge").legacy, "Missing q merge manifest");

    const QDir edge(scratch.filePath("edge-output"));
    require(QDir().mkpath(edge.path()), edge.path());
    const ProcessedSpectrum nearEdge{{0, 1, 2, 3, 4, 5}, {{"VB-A1", {2, 3, 11, 7, 6, 7}}}, "counts", {}};
    const auto fit = SpectrumProcessing::fit(nearEdge.energyEv, nearEdge.crystals["VB-A1"],
                                             {false, {{0, 1}, {4, 5}}, false}, stop);
    const QMap<QString, CrystalBackground> fits{{"VB-A1", fit}};
    const QMap<QString, QMap<QString, QVector<double>>> components{{"linear", {{"VB-A1", fit.background}}}};
    SpectrumProcessing::save(edge.filePath("edge.h5"), nearEdge, fits, components);
    SpectrumProcessing::saveText(edge.filePath("edge.txt"), nearEdge, fits, components);

    const auto airSource = scratch.filePath("air-source");
    require(QDir().mkpath(airSource), airSource);
    const auto airFile = AirFixture::create(airSource, AirFixture::Sample);
    AirImage::Parameters parameters;
    parameters.method = AirImage::Method::FrameDark;
    const auto image = AirImageData::read(airFile, "MINIPIX", {0, 2}, parameters, stop);
    QImage preview(16, 16, QImage::Format_RGB32);
    preview.fill(Qt::black);
    const auto airOutput = scratch.filePath("air-output");
    image->save(airOutput, preview);
    const auto airLayout = RunDirectory::open(airOutput, "air_image");
    require(!airLayout.legacy && QFileInfo::exists(airLayout.path("frames.csv")), "Missing per-frame air results");

    return {{"air_image", fingerprint(QDir(airOutput), scratch.path())},
            {"q_merge", fingerprint(QDir(merged), scratch.path())},
            {"imaging", fingerprint(QDir(result.directory), scratch.path())},
            {"imaging-reports", fingerprint(reports, scratch.path())},
            {"ixs", fingerprint(ixs, scratch.path())},
            {"spectroscopy", fingerprint(QDir(spectra), scratch.path())},
            {"near-edge", fingerprint(edge, scratch.path())}};
}
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setOrganizationName("XRI Save Tests");
    app.setApplicationName("xri_save_golden");
    try {
        const auto args = app.arguments();
        require(args.size() == 2 || (args.size() == 3 && (args.at(2) == "--capture" ||
                    args.at(2) == "--catalog-cover" || args.at(2) == "--catalog-declared")),
                "Usage: xri_save_golden golden.json [--capture|--catalog-cover|--catalog-declared]");
        if (args.at(1) == "--catalog") {
            ArtifactTests::catalog();
            return 0;
        }
        const QTemporaryDir scratch;
        require(scratch.isValid(), scratch.errorString());
        if (args.at(1) == "--append-manifest") {
            ArtifactTests::appendManifest(scratch.path());
            return 0;
        }
        if (args.at(1) == "--legacy-manifest") {
            ArtifactTests::legacyManifest(scratch.path());
            return 0;
        }
        if (args.at(1) == "--primitives") {
            checkPrimitives(scratch);
            return 0;
        }
        const auto goldenPath = args.at(1);
        const auto mode = args.value(2);
        if (mode == "--catalog-declared") {
            ArtifactTests::declared(QJsonDocument::fromJson(read(goldenPath)).object());
            return 0;
        }
        const auto actual = capture(scratch);
        if (mode == "--capture") {
            write(goldenPath, QJsonDocument(actual).toJson());
            return 0;
        }
        const auto expected = QJsonDocument::fromJson(read(goldenPath)).object();
        require(!expected.isEmpty(), "Golden is empty");
        if (mode == "--catalog-cover") {
            ArtifactTests::cover(expected);
            ArtifactTests::cover(actual);
            return 0;
        }
        auto verified = actual;
        checkManifestsAndStrip(verified);
        if (comparable(verified) != comparable(permittedChanges(expected))) {
            write("save-golden.actual.json", QJsonDocument(actual).toJson());
            ImageUtil::fail("Save fingerprint changed. See save-golden.actual.json.");
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
