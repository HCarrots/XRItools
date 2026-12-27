#pragma once

#include "Normalization.h"
#include "SpectrumFile.h"
#include <QDateTime>
#include <functional>
#include <optional>

namespace compare {
// A spectrum extracted from the host project is stored in source_cache. Its
// identity must outlive the temporary text file used by the import reader.
inline const QString projectSpectrumPrefix = QStringLiteral(":/xri/spectra/");

enum class Product { Stack, Module, Crystal, NearEdge, External, Attachment, Unknown };
enum class MetadataLevel { Complete, Partial, Inferred };

struct SourceSnapshot {
    QString path;
    bool inProject() const { return path.startsWith(projectSpectrumPrefix); }
    QDateTime modified;
    qint64 size = 0;
    QByteArray sha256;
    QByteArray contentSha256;
    QString edge, sample, detectorGroup, quantity;
    QString module, crystal;
    std::optional<double> q, dq;
    std::optional<double> step;
    std::optional<bool> normalizeXrs, normalizeElastic;
    QStringList modules, scans;
    MetadataLevel level = MetadataLevel::Inferred;
    bool edgeConfirmed = false;
    bool crystalConflict = false;
    bool external = false;
    QString description; // Provenance for an in-memory spectrum, independent of its editable label.
};

struct ImportRow {
    Product product = Product::Unknown;
    QString name, error;
    SourceSnapshot source;
    SpectrumFile spectrum;
    QStringList columns;
    QString column;
    QString edgeHint, sampleHint;
    bool defaultChecked = true;

    std::optional<Range> range() const;
};

// The host can read native XRI spectra without making standalone comparison depend on HDF5.
using NativeSpectrumReader = std::function<std::optional<SpectrumFile>(const QString &, SourceSnapshot &)>;
QVector<ImportRow> inspectImports(const QStringList &paths, const std::function<void(int, int)> &progress = {},
                                  const NativeSpectrumReader &nativeReader = {});
SourceSnapshot sourceSnapshot(const QString &path);
// Read the small sidecars once per result directory, without loading a curve.
SourceSnapshot resultMetadata(const QString &directory);
QString sourceWarning(const SourceSnapshot &source);
bool sameMetadata(const SourceSnapshot &previous, const SourceSnapshot &current);
QByteArray fingerprint(const SpectrumFile &spectrum, const QString &channel);
QString moduleFor(const QString &channel);
void selectImportChannel(ImportRow &row, const QString &channel);
QString quantityFor(const QString &channel);
QString groupFor(const QString &channel);
QString metadataLabel(MetadataLevel level);
QString i0Warning();
bool mixedI0(const QVector<SourceSnapshot> &sources);
} // namespace compare
