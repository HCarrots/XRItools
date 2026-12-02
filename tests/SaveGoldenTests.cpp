#include "BondVolume.h"
#include "ImagingFixture.h"
#include "SpectrumFixture.h"
#include "SpectrumProcessing.h"
#include <QCoreApplication>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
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
    QString schema;
    for (const auto &[name, value] : node.attributes) {
        names.insert(name);
        if (name == "schema")
            schema = value;
    }
    QJsonArray shape;
    for (const auto dim : node.dims)
        shape.append(qint64(dim));
    if (!node.group || !names.isEmpty()) {
        QJsonObject signature{{"dtype", node.type}, {"shape", shape}, {"attributes", sorted(names)}};
        if (!schema.isEmpty())
            signature.insert("schema", schema);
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
        if (relative.endsWith(".h5")) {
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
        } else if (relative.endsWith(".json") || relative.endsWith(".txt") || relative.endsWith(".log")) {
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
                (workflow == "ixs" && path == "volume_inputs/summary.json"))
                file.remove("normalized_bytes");
            files[path] = file;
        }
        fingerprints[workflow] = files;
    }
    return fingerprints;
}

QJsonObject capture(const QTemporaryDir &scratch) {
    const std::atomic_bool stop{false};
    const auto imagingSource = scratch.filePath("imaging");
    const auto result = Imaging::run(ImagingFixture::create(imagingSource), stop);

    const QDir ixs(scratch.filePath("ixs-output"));
    require(QDir().mkpath(ixs.path()), ixs.path());
    auto directConfig = ImagingFixture::create(scratch.filePath("ixs-source"), false, false, false, false, false,
                                                true, 2, {1., 2.}, true);
    const auto geometry = scratch.filePath("geometry.tsv");
    write(geometry, "key\tq_inv_angstrom\tanalyzer_kev\tangle_deg\n1_test\t\t1\t30\n2_second\t\t2\t45\n");
    directConfig["direct"] = QJsonObject{{"q_geometry", geometry}, {"geometry_source", "reference"},
                                          {"monitor_normalized", false}};
    BondImaging::saveV2(ixs.filePath("volume.h5"), BondImaging::run(directConfig, stop), stop);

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

    const QDir edge(scratch.filePath("edge-output"));
    require(QDir().mkpath(edge.path()), edge.path());
    const ProcessedSpectrum nearEdge{{0, 1, 2, 3, 4, 5}, {{"VB-A1", {2, 3, 11, 7, 6, 7}}}, "counts", {}};
    const auto fit = SpectrumProcessing::fit(nearEdge.energyEv, nearEdge.crystals["VB-A1"],
                                             {false, {{0, 1}, {4, 5}}, false}, stop);
    const QMap<QString, CrystalBackground> fits{{"VB-A1", fit}};
    const QMap<QString, QMap<QString, QVector<double>>> components{{"linear", {{"VB-A1", fit.background}}}};
    SpectrumProcessing::save(edge.filePath("edge.h5"), nearEdge, fits, components);
    SpectrumProcessing::saveText(edge.filePath("edge.txt"), nearEdge, fits, components);

    return {{"imaging", fingerprint(QDir(result.directory), scratch.path())},
            {"ixs", fingerprint(ixs, scratch.path())},
            {"spectroscopy", fingerprint(QDir(spectra), scratch.path())},
            {"near-edge", fingerprint(edge, scratch.path())}};
}
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        require(args.size() == 2 || (args.size() == 3 && args.at(2) == "--capture"),
                "Usage: xri_save_golden golden.json [--capture]");
        const QTemporaryDir scratch;
        require(scratch.isValid(), scratch.errorString());
        const auto actual = capture(scratch);
        const auto goldenPath = args.at(1);
        if (args.size() == 3) {
            write(goldenPath, QJsonDocument(actual).toJson());
            return 0;
        }
        const auto expected = QJsonDocument::fromJson(read(goldenPath)).object();
        require(!expected.isEmpty(), "Golden is empty");
        if (comparable(actual) != comparable(expected)) {
            write("save-golden.actual.json", QJsonDocument(actual).toJson());
            ImageUtil::fail("Save fingerprint changed. See save-golden.actual.json.");
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
