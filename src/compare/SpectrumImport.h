#pragma once

#include "Normalization.h"
#include "SpectrumFile.h"
#include <QDateTime>
#include <functional>
#include <optional>

namespace compare {
enum class Product { Stack, NearEdge, Attachment, Unknown };
enum class MetadataLevel { Complete, Partial, Inferred };

struct SourceSnapshot {
    QString path;
    QDateTime modified;
    qint64 size = 0;
    QByteArray sha256;
    QByteArray contentSha256;
    QString edge, sample, detectorGroup, quantity;
    std::optional<double> step;
    std::optional<bool> normalizeXrs, normalizeElastic;
    QStringList modules;
    MetadataLevel level = MetadataLevel::Inferred;
    bool edgeConfirmed = false;
};

struct ImportRow {
    Product product = Product::Unknown;
    QString name, error;
    SourceSnapshot source;
    SpectrumFile spectrum;
    QStringList columns;
    QString column;
    QString edgeHint, sampleHint;

    std::optional<Range> range() const;
};

QVector<ImportRow> inspectImports(const QStringList &paths, const std::function<void(int, int)> &progress = {});
SourceSnapshot sourceSnapshot(const QString &path);
QByteArray fingerprint(const SpectrumFile &spectrum, const QString &channel);
QString quantityFor(const QString &channel);
QString groupFor(const QString &channel);
QString metadataLabel(MetadataLevel level);
QString i0Warning();
bool mixedI0(const QVector<SourceSnapshot> &sources);
} // namespace compare
