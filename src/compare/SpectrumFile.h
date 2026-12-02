#pragma once

#include <QStringList>
#include <QVector>

namespace compare {
struct SpectrumFile {
    QVector<double> energy;
    QVector<QVector<double>> values;
    QStringList channels;
    QStringList warnings;
    QString error;
    QString defaultChannel;
    double step = 0;
    qsizetype skipped = 0;

    static SpectrumFile read(const QString &path);
    static bool hasHeader(const QString &path);
    static QString displayName(const QString &path);
};

double interpolate(const QVector<double> &x, const QVector<double> &y, double position);
} // namespace compare
