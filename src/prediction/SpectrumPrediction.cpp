#include "SpectrumPrediction.h"
#include "Save.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace prediction {
namespace {
QString message(const char *text) {
    return QCoreApplication::translate("SpectrumPrediction", text);
}

struct Product {
    // Keep large and small factors from overflowing or rounding to zero before they cancel.
    double mantissa = 1.;
    int exponent = 0;

    void multiply(double value) {
        int shift = 0;
        mantissa *= std::frexp(value, &shift);
        exponent += shift;
    }
    double value() const { return std::ldexp(mantissa, exponent); }
};
}

CrossSection readCrossSection(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        throw file.errorString();
    QTextStream stream(&file);
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    static const QRegularExpression energyHeader(QStringLiteral(
        "^energy(?:[ _]*(?:transfer|loss))?(?:[ _]*(?:\\(ev\\)|ev))?$"),
        QRegularExpression::CaseInsensitiveOption);
    CrossSection data;
    bool firstRow = true;
    qsizetype row = 0;
    while (!stream.atEnd()) {
        const auto line = stream.readLine().section(QLatin1Char('#'), 0, 0).trimmed();
        ++row;
        if (line.isEmpty())
            continue;
        const auto fields = line.contains(QLatin1Char('\t')) ? line.split(QLatin1Char('\t'))
                           : line.contains(QLatin1Char(',')) ? line.split(QLatin1Char(','))
                           : line.split(whitespace, Qt::SkipEmptyParts);
        const bool header = firstRow && fields.size() == 2 && energyHeader.match(fields[0].trimmed()).hasMatch();
        firstRow = false;
        if (header)
            continue;
        bool energyOk = false, valueOk = false;
        const double energy = fields.value(0).toDouble(&energyOk);
        const double value = fields.value(1).toDouble(&valueOk);
        if (fields.size() != 2 || !energyOk || !valueOk || !std::isfinite(energy) || !std::isfinite(value) || value < 0.)
            throw message("第 %1 行需要有限的能量和非负截面两列。").arg(row);
        if (!data.energyEv.isEmpty() && !(energy > data.energyEv.last()))
            throw message("第 %1 行的能量未严格递增。").arg(row);
        data.energyEv.append(energy);
        data.values.append(value);
    }
    if (file.error() != QFileDevice::NoError)
        throw file.errorString();
    if (data.energyEv.size() < 2 || !std::isfinite(data.energyEv.last() - data.energyEv.first()))
        throw message("截面文件需要至少两个能量点，且能量跨度必须有限。");
    return data;
}

QVector<double> predict(const CrossSection &crossSection, const Factors &factors, CrossSectionUnit unit) {
    if (crossSection.values.size() != crossSection.energyEv.size() || crossSection.values.size() < 2)
        throw message("截面谱至少需要两个能量点。");
    if (std::any_of(factors.begin(), factors.end(), [](double value) { return !std::isfinite(value) || value < 0.; })
        || !(factors[Bandwidth] > 0.))
        throw message("预测参数必须为非负有限数，且 Δω₂ 必须大于零。");

    Product scale;
    if (unit == CrossSectionUnit::Barn)
        scale.multiply(1e-24);
    for (double factor : factors)
        scale.multiply(factor);

    QVector<double> rate;
    rate.reserve(crossSection.values.size());
    for (qsizetype i = 0; i < crossSection.values.size(); ++i) {
        const double section = crossSection.values[i];
        if (!std::isfinite(section) || section < 0.)
            throw message("第 %1 个截面值必须为非负有限数。").arg(i + 1);
        auto point = scale;
        point.multiply(section);
        const double value = point.value();
        if (!std::isfinite(value) || (value == 0. && point.mantissa != 0.))
            throw message("第 %1 个能量点的预测强度超出数值范围。").arg(i + 1);
        rate.append(value);
    }
    return rate;
}

void writeSpectrum(const QString &path, const QVector<double> &energyEv, const QVector<double> &countsPerSecond) {
    if (energyEv.size() != countsPerSecond.size() || energyEv.size() < 2)
        throw message("没有可导出的预测谱。");
    try {
        FileCommit::replaceFile(path, [&](QIODevice &output) {
            QTextStream stream(&output);
            stream.setRealNumberPrecision(std::numeric_limits<double>::max_digits10);
            stream << "Energy(eV)\tIntensity\n";
            for (qsizetype i = 0; i < energyEv.size(); ++i)
                stream << energyEv[i] << '\t' << countsPerSecond[i] << '\n';
            stream.flush();
            if (stream.status() != QTextStream::Ok)
                throw output.errorString();
        });
    } catch (const std::runtime_error &error) {
        throw QString::fromUtf8(error.what());
    }
}
} // namespace prediction
