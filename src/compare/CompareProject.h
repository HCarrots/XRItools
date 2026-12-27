#pragma once

#include "SpectrumSeries.h"
#include <QHash>
#include <QJsonObject>

namespace compare {
enum class ComparisonMode { Overlay, Waterfall, Ratio, Difference };

inline bool usesReference(ComparisonMode mode) {
    return mode == ComparisonMode::Ratio || mode == ComparisonMode::Difference;
}

struct Comparison {
    ComparisonMode mode = ComparisonMode::Overlay;
    double offset = .05;
    QString reference;
    bool reverse = false;
};

struct PlotOptions {
    std::optional<Range> xRange;
    std::optional<Range> yRange;
    bool logY = false;
    bool grid = false;
    bool invertX = false;
};

struct EnergyGroup {
    QString id;
    QString name;
    Range window;
    bool autoWindow = false;
    Normalization normalization;
    Comparison comparison;
    PlotOptions plot;
    double widthMm = 86.36;
    QVector<SpectrumSeries> series;
    bool unclassified = false;
};

struct ProjectDefaults {
    NormalizationMode normalization = NormalizationMode::Area;
    Range window;
    double widthMm = 86.36;
};

struct CompareProject {
    QString name;
    ProjectDefaults defaults;
    QString activeGroup;
    QVector<EnergyGroup> groups;
    QVector<SourceSnapshot> attachments;
    QHash<QString, SpectrumFile> sourceCache;

    static CompareProject create(const QString &name);
    EnergyGroup &addGroup();
    static bool load(const QString &path, CompareProject &project, QString &error);
    bool save(const QString &path, QString &error) const;
    QJsonObject state() const;
    static bool fromState(const QJsonObject &state, CompareProject &project, QString &error);

private:
    QJsonObject encode(const QString &path) const;
    static bool decode(const QJsonObject &value, const QString &path, CompareProject &project, QString &error);
};

QString newId();
QString comparisonKey(ComparisonMode mode);
} // namespace compare
