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

enum class SeriesPalette { BlueRed, TealViolet, BlueOrange, Classic };
enum class LegendPosition { Below, Right, TopLeft, TopRight, Hidden };

struct FigureOptions {
    double heightMm = 0; // 0 follows the width at the original 7:10 ratio
    double fontPt = 10;
    double lineScale = 1;
    int dpi = 300;
    LegendPosition legend = LegendPosition::Below;
    bool caption = false;
    QString title; // Empty follows the energy group name, independently of the normalization caption.

    bool valid() const {
        return (heightMm == 0 || (heightMm >= 30 && heightMm <= 400))
            && fontPt >= 6 && fontPt <= 24 && lineScale >= .25 && lineScale <= 4
            && dpi >= 72 && dpi <= 600;
    }
    bool operator==(const FigureOptions &other) const {
        return heightMm == other.heightMm && fontPt == other.fontPt && lineScale == other.lineScale
            && dpi == other.dpi && legend == other.legend && caption == other.caption && title == other.title;
    }
};

struct EnergyGroup {
    QString id;
    QString name;
    Range window;
    bool autoWindow = false;
    Normalization normalization;
    Comparison comparison;
    PlotOptions plot;
    double widthMm = 177.8;
    FigureOptions figure;
    SeriesPalette palette = SeriesPalette::BlueRed;
    QVector<SpectrumSeries> series;
    bool unclassified = false;
};

struct ProjectDefaults {
    NormalizationMode normalization = NormalizationMode::Area;
    Range window;
    double widthMm = 177.8;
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
