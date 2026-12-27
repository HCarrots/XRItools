#pragma once

#include "SampleStore.h"
#include "compare/SpectrumImport.h"
#include <QDateTime>
#include <QSet>
#include <atomic>

// The library is a read-only index. Full spectra are loaded on demand.
struct SampleCatalog {
    enum class Kind { Total, NearEdge, Reference, Crystals, Air };
    struct Entry {
        QString sample, measurement, scan, path, variant;
        Kind kind = Kind::Reference;
        QDateTime modified;
        QString issue;
        int channels = 0;
        bool embedded = false;
    };
    QList<Entry> entries;
    QStringList samples, warnings, directories;
    static std::optional<compare::SpectrumFile> readHdf(const QString &path, compare::SourceSnapshot &source);
    static SampleCatalog scan(const QString &root, const QList<SampleStore::Sample> &samples,
                              const std::atomic_bool &cancel);
};
