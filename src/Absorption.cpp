#include "Absorption.h"
#include "ImagingIO.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
using ImageUtil::cancel;
using ImageUtil::fail;
struct Coefficients {
    double sampleIn, sampleOut, foilIn, foilOut;
};
using Table = QVector<QPair<double, double>>;

bool positive(double value) {
    return std::isfinite(value) && value > 0.;
}

Table readTable(const QString &path, const std::atomic_bool &stop) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        fail(QCoreApplication::translate("Imaging", "无法打开吸收系数表：%1").arg(path));
    QTextStream input(&file);
    static const QRegularExpression columns("[,\\s]+");
    Table table;
    int line = 0;
    while (!input.atEnd()) {
        if (++line % 128 == 0)
            cancel(stop);
        const auto text = input.readLine().section('#', 0, 0).trimmed();
        if (text.isEmpty())
            continue;
        const auto fields = text.split(columns);
        if (table.isEmpty() && fields == QStringList{"energy_kev", "mu_per_mm"})
            continue;
        bool first = false, second = false;
        const double energy = fields.value(0).toDouble(&first), mu = fields.value(1).toDouble(&second);
        if (fields.size() != 2 || !first || !second || !positive(energy) || !positive(mu) ||
            (!table.isEmpty() && energy <= table.last().first))
            fail(QCoreApplication::translate("Imaging", "吸收系数表第 %1 行无效，能量须严格递增且系数须为正。").arg(line));
        table.append({energy, mu});
    }
    if (table.size() < 2)
        fail(QCoreApplication::translate("Imaging", "吸收系数表至少需要两个能量点。"));
    return table;
}

double interpolate(const Table &table, double e, bool logarithmic = false) {
    if (!std::isfinite(e) || e < table.first().first || e > table.last().first)
        fail(QCoreApplication::translate("Imaging", "能量 %1 keV 超出吸收系数表的范围。").arg(e, 0, 'g', 12));
    const auto high = std::lower_bound(table.cbegin(), table.cend(), e,
        [](const auto &point, double energy) { return point.first < energy; });
    if (high->first == e)
        return high->second;
    const auto &lo = *(high - 1);
    if (logarithmic) {
        const double amount = std::log(e / lo.first) / std::log(high->first / lo.first);
        return lo.second * std::pow(high->second / lo.second, amount);
    }
    const double amount = (e - lo.first) / (high->first - lo.first);
    return (1. - amount) * lo.second + amount * high->second;
}

QVector<Coefficients> coefficients(const QJsonObject &settings, const QVector<double> &energy,
                                   double analyzerKev, const std::atomic_bool &stop) {
    cancel(stop);
    // XCOM total mass attenuation of Kapton in cm²/g. Density 1.42 g/cm³ and cm to mm.
    static const Table kapton{{1., 2730.}, {1.5, 888.}, {2., 390.}, {3., 119.}, {4., 50.1},
                              {5., 25.5}, {6., 14.7}, {8., 6.16}, {10., 3.18}, {15., 1.04},
                              {20., .542}, {30., .288}};
    const bool tabulated = settings["model"] == "table";
    const bool customFoil = !settings["foil_mu_in_per_mm"].isNull();
    if ((tabulated || !customFoil) && !positive(analyzerKev))
        fail(QCoreApplication::translate("Imaging", "吸收表或默认 Kapton 修正需要正且有限的分析器能量。"));
    const auto table = tabulated ? readTable(settings["mu_table"].toString(), stop) : Table{};
    const double sampleOut = tabulated ? interpolate(table, analyzerKev) : settings["mu_out_per_mm"].toDouble();
    const double foilOut = customFoil ? settings["foil_mu_out_per_mm"].toDouble()
                                     : .142 * interpolate(kapton, analyzerKev, true);
    QVector<Coefficients> result;
    result.reserve(energy.size());
    for (qsizetype i = 0; i < energy.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        result.append({tabulated ? interpolate(table, energy[i]) : settings["mu_in_per_mm"].toDouble(),
                       sampleOut, customFoil ? settings["foil_mu_in_per_mm"].toDouble()
                                            : .142 * interpolate(kapton, energy[i], true), foilOut});
    }
    return result;
}
} // namespace

QJsonObject Absorption::configure(QJsonObject settings, const QString &directory) {
    if (!settings["enabled"].isBool())
        fail(QCoreApplication::translate("Imaging", "吸收修正的启用值须为布尔值。"));
    if (!settings["enabled"].toBool())
        return settings;
    const auto valid = [&](const QString &key) { return positive(settings[key].toDouble(NAN)); };
    if (settings["incidence_deg"].toDouble(NAN) != 0.)
        fail(QCoreApplication::translate("Imaging", "吸收修正只支持法入射，入射角须为 0°。"));
    if (!valid("sample_thickness_mm") || !valid("warn_factor") ||
        (!settings["entry_x_mm"].isNull() && !std::isfinite(settings["entry_x_mm"].toDouble(NAN))))
        fail(QCoreApplication::translate("Imaging", "样品厚度和告警阈值须为正且有限，入口坐标须为有限值。"));
    if (!settings["analyzer_kev"].isNull() && !valid("analyzer_kev"))
        fail(QCoreApplication::translate("Imaging", "分析器能量须为正且有限。"));
    if ((!settings["foil_mu_in_per_mm"].isNull() || !settings["foil_mu_out_per_mm"].isNull()) &&
        !(valid("foil_mu_in_per_mm") && valid("foil_mu_out_per_mm")))
        fail(QCoreApplication::translate("Imaging", "两项薄膜吸收系数须同时填写，并为正且有限。"));
    if (settings["model"] == "constant") {
        if (!valid("mu_in_per_mm") || !valid("mu_out_per_mm"))
            fail(QCoreApplication::translate("Imaging", "入射和出射吸收系数须为正且有限。"));
    } else if (settings["model"] == "table") {
        const auto path = settings["mu_table"].toString().trimmed();
        if (path.isEmpty() || !QFileInfo(QDir(directory), path).isFile())
            fail(QCoreApplication::translate("Imaging", "请选择有效的吸收系数表。"));
        settings["mu_table"] = QFileInfo(QDir(directory), path).absoluteFilePath();
    } else {
        fail(QCoreApplication::translate("Imaging", "吸收模型须为常数或能量表。"));
    }
    if (!settings["crystal_angles_deg"].isObject())
        fail(QCoreApplication::translate("Imaging", "晶体散射角须为以晶体键索引的 JSON 对象。"));
    return settings;
}

void Absorption::validateEnergies(const QJsonObject &settings, const QVector<double> &energy,
                                  double analyzerKev, const std::atomic_bool &stop) {
    coefficients(settings, energy, analyzerKev, stop);
}

double Absorption::analyzerEnergy(const QJsonObject &config) {
    return config["absorption"].toObject()["analyzer_kev"].toDouble(
        config["integration"].toObject()["analyzer_kev"].toDouble(NAN));
}

AbsorptionModel Absorption::build(const QJsonObject &settings, const QVector<double> &x,
                                  const QVector<ImagingRoi> &accepted, const QMap<QString, double> &angles,
                                  double analyzerKev, double foilThicknessMm, const QVector<double> &energy,
                                  const QVector<double> &weights, const std::atomic_bool &stop, bool channelwise) {
    cancel(stop);
    QElapsedTimer timer;
    timer.start();
    if (x.isEmpty() || accepted.isEmpty() || energy.isEmpty() || weights.size() != energy.size() ||
        !positive(foilThicknessMm))
        fail(QCoreApplication::translate("Imaging", "吸收修正需要非空网格、晶体、加权能量点及有效箔厚。"));
    const auto mu = coefficients(settings, energy, analyzerKev, stop);
    const double entry = settings["entry_x_mm"].toDouble(x.first());
    const double thickness = settings["sample_thickness_mm"].toDouble();
    QVector<double> exitMultiplier;
    for (const auto &roi : accepted) {
        cancel(stop);
        const double angle = angles.value(roi.key, NAN);
        if (!std::isfinite(angle) || angle < 0. || angle >= 90.)
            fail(QCoreApplication::translate("Imaging", "晶体 %1 缺少有效的前向散射角（0° ≤ θ < 90°）。").arg(roi.key));
        exitMultiplier.append(1. / std::cos(qDegreesToRadians(angle)));
    }
    AbsorptionModel result;
    result.settings = settings;
    result.settings["entry_x_mm"] = entry;
    result.settings["resolved_analyzer_kev"] = std::isfinite(analyzerKev) ? QJsonValue(analyzerKev) : QJsonValue{};
    result.settings["foil_thickness_mm"] = foilThicknessMm;
    result.x = x;
    result.tRel.fill(QVector<double>(x.size(), 0.), accepted.size());
    double weightSum = 0.;
    result.minimum = std::numeric_limits<double>::infinity();
    result.maximum = 0.;
    for (qsizetype e = 0; e < energy.size(); ++e) {
        cancel(stop);
        weightSum += weights[e];
        QVector<double> minimum(x.size(), std::numeric_limits<double>::infinity()), maximum(x.size(), 0.);
        for (qsizetype a = 0; a < accepted.size(); ++a) {
            const double secant = exitMultiplier[a];
            for (qsizetype j = 0; j < x.size(); ++j) {
                if (j % 128 == 0)
                    cancel(stop);
                // Normal incidence through a slab. The translated calibration foil is evaluated at its midplane.
                // Divide transmissions in log space to avoid underflow from separate exponentials.
                const double in = std::clamp(x[j] - entry, 0., thickness);
                const double out = (thickness - in) * secant;
                const double factor = std::exp(-mu[e].sampleIn * in - mu[e].sampleOut * out +
                    (mu[e].foilIn + mu[e].foilOut * secant) * foilThicknessMm / 2.);
                if (!positive(factor))
                    fail(QCoreApplication::translate("Imaging", "相对吸收因子超出数值范围，无法修正。"));
                result.tRel[a][j] += weights[e] * factor;
                minimum[j] = std::min(minimum[j], factor);
                maximum[j] = std::max(maximum[j], factor);
                result.minimum = std::min(result.minimum, factor);
                result.maximum = std::max(result.maximum, factor);
            }
        }
        if (channelwise) {
            for (qsizetype j = 0; j < x.size(); ++j) {
                if (j % 128 == 0)
                    cancel(stop);
                if (maximum[j] / minimum[j] - 1. > .01)
                    fail(QCoreApplication::translate("Imaging", "四维吸收修正需要逐通道重建 H，当前版本请只保留单晶体或关闭吸收。"));
                minimum[j] += (maximum[j] - minimum[j]) / 2.;
            }
            result.channels.append(std::move(minimum));
        }
    }
    if (!positive(weightSum))
        fail(QCoreApplication::translate("Imaging", "吸收修正需要正的总能量权重。"));
    for (auto &crystal : result.tRel)
        for (qsizetype j = 0; j < crystal.size(); ++j) {
            if (j % 128 == 0)
                cancel(stop);
            crystal[j] /= weightSum;
        }
    result.settings["factor_build_ms"] = double(timer.nsecsElapsed()) / 1e6;
    return result;
}

QJsonObject AbsorptionModel::json() const {
    auto result = settings;
    result["t_rel_min"] = minimum;
    result["t_rel_max"] = maximum;
    result["warning"] = maximum > settings["warn_factor"].toDouble(100.);
    result["fixed_prior"] = true;
    return result;
}
