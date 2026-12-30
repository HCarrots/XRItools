#pragma once

#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <cmath>

namespace QMerge {
// A setting is a single export at one spectrometer geometry. Crystal labels
// are unique only inside a setting, never across settings.
struct Input {
    QString path, geometryPath;
    double scale = 1.;
    bool enabled = true;
    QSet<QString> excluded;
};

struct Crystal {
    QString label, issue;
    double q = NAN, dq = NAN, analyzerKev = NAN, angleDeg = NAN;
    QVector<double> intensity, corrected;
    bool hasGeometry() const;
    double qAt(double lossEv) const;
};

struct Source {
    Input input;
    QString name, sample, edge, measurement, unit, geometryFile, error;
    QStringList scans, warnings;
    QJsonObject angles;
    int summedScans = 0; // Only set for documented sums, not arbitrary file lists.
    bool hasCorrected = false;
    QVector<double> energy;
    QVector<Crystal> crystals;
    bool selected(const Crystal &c) const;
};

enum class Signal { Auto, Input, Corrected };
struct Settings {
    Signal signal = Signal::Auto;
    bool autoRange = true, pointwise = false, equalSettings = true, perScan = false, shiftEdges = false;
    double lower = 0., upper = 10., width = 0.25, energyStep = 0.;
    int maxGap = 0; // Number of consecutive unoccupied q bins. Zero disables estimates.
};

struct Cell {
    double measured = NAN, estimate = NAN, effectiveQ = NAN, spread = NAN;
    int crystals = 0, settings = 0;
    bool occupied = false; // Also true if the crystal is present but the energy sample is missing.
    int status() const {
        return crystals > 1 ? 2 : crystals == 1 ? 1 : std::isfinite(estimate) ? 3 : 0;
    }
};

struct Part {
    QVector<double> profile;
    QSet<int> members;
};

struct Bin {
    double low = NAN, high = NAN;
    double center() const {
        return (low + high) / 2.;
    }
    double meanQ = NAN, minQ = NAN, maxQ = NAN;
    int crystals = 0, measured = 0, estimated = 0, overlaps = 0, crossSetting = 0;
    QMap<int, Part> parts; // Source index -> per-setting mean, for overlap inspection.
    QVector<Cell> cells;
};

struct Gap {
    enum Kind { Uncovered, Invalid, Partial };
    Kind kind;
    int firstBin = 0, lastBin = 0;
    int missing = 0, invalid = 0, estimated = 0;
};

struct Result {
    Settings options; // Actual range and signal after resolving automatic choices.
    QString unit;
    QStringList warnings;
    QVector<Bin> bins;
    QVector<Gap> gaps; // Contiguous bins of the same kind, independent of interpolation.
    QVector<double> energy;
    int usedCrystals = 0, outside = 0, missing = 0, overlapping = 0, estimated = 0;
    int indexOf(double q) const;
};

QString resolvePath(const QString &path);
QString sourceKey(const QString &path);
Source read(const Input &);
Result merge(const QVector<Source> &, Settings, const std::atomic_bool &stop);
QJsonObject parameters(const QVector<Source> &, const Settings &);
void save(const QString &directory, const QVector<Source> &, const Result &, const std::atomic_bool &stop);
} // namespace QMerge
