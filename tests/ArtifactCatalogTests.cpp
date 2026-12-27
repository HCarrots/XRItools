#include "ArtifactCatalogTests.h"

#include "ImagingIO.h"
#include "save/ArtifactCatalogQt.h"
#include <QSet>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>
#include <cstdint>
#include <iterator>

namespace {
using namespace ArtifactCatalog;

void require(bool condition, const QString &message) {
    if (!condition)
        ImageUtil::fail(message);
}

bool validRole(const Artifact &entry) {
    const auto role = std::string_view(entry.role);
    const auto dot = role.find('.');
    const auto phase = std::string_view(entry.phase);
    if (dot != phase.size() || role.substr(0, dot) != phase || role.size() == dot + 1)
        return false;
    for (auto c : role.substr(dot + 1))
        if (!(c == '_' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
            return false;
    return true;
}

QString phase(QString workflow) {
    if (workflow == "near-edge")
        return QStringLiteral("spectroscopy");
    if (workflow == "imaging-reports")
        return QStringLiteral("imaging");
    return workflow;
}

QSet<const Artifact *> covered(const QJsonObject &golden, QStringList &unknown) {
    QSet<const Artifact *> findings;
    for (auto run = golden.constBegin(); run != golden.constEnd(); ++run) {
        const auto workflow = phase(run.key());
        const auto files = run.value().toObject();
        for (auto file = files.constBegin(); file != files.constEnd(); ++file) {
            if (file.value().toObject().value("directory").toBool())
                continue;
            auto *artifact = matchPath(workflow, file.key());
            if (!artifact && file.value().toObject().value("hdf5").isObject())
                artifact = matchResultPath(workflow, file.key(), true);
            if (artifact)
                findings.insert(artifact);
            else
                unknown.append(run.key() + ": " + file.key());
        }
    }
    return findings;
}

// Published IDs are an external protocol. Freeze a prefix so new roles can be
// appended without updating this contract or repeating the catalog in tests.
constexpr std::size_t published = 81;
constexpr std::uint64_t publishedRoleFingerprint = 0x1eb630dd17f79949ULL;

std::uint64_t roleFingerprint(std::size_t count) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::size_t i = 0; i < count; ++i) {
        for (const auto c : std::string_view(catalog[i].role)) {
            hash ^= static_cast<unsigned char>(c);
            hash *= 1099511628211ULL;
        }
        hash ^= '\n';
        hash *= 1099511628211ULL;
    }
    return hash;
}
} // namespace

void ArtifactTests::catalog() {
    using namespace ArtifactCatalog;
    require(std::size(ArtifactCatalog::catalog) >= published && roleFingerprint(published) == publishedRoleFingerprint,
            "Published ArtifactCatalog roles cannot be removed, renamed or reordered.");
    QSet<QString> roles, schemas;
    QSet<int> referenced;
    for (const auto &entry : ArtifactCatalog::catalog) {
        const QString id = QString::fromLatin1(entry.role);
        require(validRole(entry) && !roles.contains(id), "Invalid or duplicate role: " + id);
        require(findByRole(entry.role) == &entry, "Role lookup failed: " + id);
        roles.insert(id);
        require(entry.docZh && *entry.docZh, "Missing documentation: " + id);
        require(entry.scope != Scope::Result || (entry.producer && *entry.producer), "Result has no producer: " + id);
        require(entry.manifest == Manifest::Excluded || entry.scope == Scope::Result,
                "Only result artifacts may appear in a manifest: " + id);
        for (const auto *pattern : {entry.path, entry.alternate, entry.legacy[0], entry.legacy[1], entry.explicitPath})
            require(!pattern || validPattern(pattern), "Invalid artifact path pattern: " + id);
        for (const auto type : {entry.schema, entry.relatedSchema}) {
            if (type != Type::None) {
                require(type < Type::Count, "Invalid ConfigDoc schema type: " + id);
                referenced.insert(int(type));
            }
        }
    }
    for (int i = 0; i < int(Type::Count); ++i) {
        const auto type = Type(i);
        const auto schema = ConfigDoc::schema(type);
        require(!schema.isEmpty() && ConfigDoc::version(type) > 0 && !schemas.contains(schema) && referenced.contains(i),
                "ConfigDoc schema is invalid or has no artifact: " + schema);
        schemas.insert(schema);
    }
    require(matchPath(u"ixs", u"sample_bond_inputs/bond_summary.json") == findByRole("ixs.bond_summary") &&
            matchPath(u"ixs", u"volume_inputs/summary.json") == findByRole("ixs.bond_summary") &&
            !matchResultPath(u"ixs", u"volume_inputs/summary.json") &&
            matchResultPath(u"ixs", u"chosen.hdf5", true) == findByRole("ixs.bond") &&
            !matchResultPath(u"ixs", u"unregistered.json") &&
            matchPath(u"ixs", u"volume_inputs/bond_summary.json") == findByRole("ixs.bond_summary"),
            "IXS path patterns and read-only compatibility");
    require(matchPath(u"spectroscopy", u"VU-B2_data.txt") == findByRole("spectroscopy.crystal_data") &&
            matchPath(u"spectroscopy", u"spectrum_all_data.txt") == findByRole("spectroscopy.spectrum_all_data") &&
            !matchResultPath(u"imaging", u"nested/summary.json") &&
            !matchPath(u"roi", u"roi-drafts/short.json") &&
            !matchPath(u"imaging", u"../../summary.json") &&
            !matchPath(u"imaging", u"folder\\summary.json"), "Path segment boundaries and specificity");
    require(!validPattern("invalid/<unknown>.txt") && !validPattern("/absolute.txt") &&
            !validPattern("nested//missing") && !validPattern("literal*"), "Malformed patterns must be rejected");
}

void ArtifactTests::cover(const QJsonObject &golden) {
    QStringList missing;
    covered(golden, missing);
    require(missing.isEmpty(), "Paths missing from ArtifactCatalog:\n" + missing.join('\n'));
}

void ArtifactTests::declared(const QJsonObject &golden) {
    constexpr struct Exception {
        const char *role, *reason;
    } allowedOptional[]{
        {"imaging.diagnostics_png", "The headless save fixture disables plot output."},
        {"imaging.reconstruction_am", "The baseline fixture uses the HDF5 output only."},
        {"roi.spot_rois", "Read-only legacy detector export, superseded by the unified ROI plan."},
        {"spectroscopy.air_background", "SpectroscopyTests verifies the optional air correction export."},
        {"spectroscopy.air_diagnostics", "SpectroscopyTests verifies the optional air diagnostics."},
    };
    QStringList unknown;
    const auto used = covered(golden, unknown);
    require(unknown.isEmpty(), "Paths missing from ArtifactCatalog:\n" + unknown.join('\n'));
    QSet<const Artifact *> exempt;
    for (const auto &exception : allowedOptional) {
        const auto *entry = findByRole(exception.role);
        require(entry && entry->scope == Scope::Result && entry->manifest == Manifest::Optional &&
                    !used.contains(entry) && *exception.reason,
                QStringLiteral("Invalid or unnecessary optional-fixture exception: %1").arg(exception.role));
        exempt.insert(entry);
    }
    QStringList absent;
    for (const auto *entry : byScope(Scope::Result))
        if (entry->manifest != Manifest::Excluded && !used.contains(entry) && !exempt.contains(entry))
            absent.append(QStringLiteral("%1 (%2)").arg(entry->role, entry->path));
    require(absent.isEmpty(), "Result catalog entries absent from save-layout.json:\n" + absent.join('\n'));
}

namespace {
QByteArray readFile(const QString &path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), file.errorString());
    return file.readAll();
}

QString sha256(const QByteArray &bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
} // namespace

void ArtifactTests::appendManifest(const QString &directory) {
    const auto destination = QDir(directory).filePath("result");
    const auto initial = QString::fromLatin1(findByRole("imaging.run_log")->path);
    RunDirectory::commit(destination, "imaging", [&initial](const QString &stage) {
        FileCommit::writeBytes(QDir(stage).filePath(initial), "log\n");
    });
    const QDir result(destination);
    const auto manifest = result.filePath(RunDirectory::manifestName());
    const auto *report = findByRole("imaging.depth_validation");
    const auto reportPath = QString::fromLatin1(report->path);
    const auto before = readFile(manifest);
    require(RunDirectory::open(destination, "imaging").artifacts[initial].toObject()["role"] ==
                QStringLiteral("imaging.run_log"), "Completed runs use stable roles.");
    // Verify inserting, updating, and replaying the same path uses the content on disk.
    for (const int size : {3, 12}) {
        const auto bytes = QJsonDocument(QJsonObject{{"schema", ConfigDoc::schema(report->schema)},
                                                   {"note", QString(size, 'x')}}).toJson();
        FileCommit::writeBytes(result.filePath(reportPath), bytes);
        RunDirectory::appendArtifacts(destination, {reportPath});
        const auto snapshot = readFile(manifest);
        const auto open = RunDirectory::open(destination, "imaging");
        const auto row = open.artifacts[reportPath].toObject();
        require(!row.isEmpty() && row["role"] == QString::fromLatin1(report->role) &&
                    row["path"].toString() == reportPath && row["sha256"].toString() == sha256(bytes) &&
                    row["bytes"].toInteger() == bytes.size() && row["schema"].toString() == ConfigDoc::schema(report->schema),
                "Appended artifact must include path, role, schema and the current SHA256 and size.");
        require(open.artifacts.size() == 2 && snapshot != before, "Append must add exactly one record.");
        RunDirectory::appendArtifacts(destination, {reportPath, reportPath});
        require(readFile(manifest) == snapshot, "Appending identical data must be byte-idempotent.");
    }

    const auto snapshot = readFile(manifest);
    auto rejected = [&](const QString &path, const std::atomic_bool *stop = nullptr) {
        try {
            RunDirectory::appendArtifacts(destination, {path}, stop);
            return false;
        } catch (const std::exception &) {
            return true;
        }
    };
    const std::atomic_bool stopped{true};
    require(rejected("../escape.json") && rejected("unregistered.json") && rejected(reportPath, &stopped) &&
                readFile(manifest) == snapshot, "Invalid or cancelled append must leave the manifest unchanged.");
}

void ArtifactTests::legacyManifest(const QString &directory) {
    const auto path = QString::fromLatin1(findByRole("imaging.config_resolved")->path);
    const QDir result(directory);
    const QByteArray payload = "{}";
    FileCommit::writeBytes(result.filePath(path), payload);
    const auto basename = QFileInfo(path).completeBaseName();
    const QJsonArray entries{QJsonObject{{"role", basename}, {"path", path}, {"schema", ""},
                                       {"sha256", sha256(payload)}, {"bytes", payload.size()}}};
    ConfigDoc::save(result.filePath(RunDirectory::manifestName()), Type::Run,
                    {{"workflow", "imaging"}, {"status", "completed"}, {"artifacts", entries}});
    const auto open = RunDirectory::open(result.path(), "imaging");
    require(!open.legacy && open.path(path) == result.filePath(path) &&
                open.artifacts[path].toObject()["role"].toString() == basename,
            "Existing manifest roles are display data. The recorded path identifies the file.");
}
