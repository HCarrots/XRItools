#include "ComptonProcessing.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <algorithm>
#include <stdexcept>

namespace {
using namespace ComptonProfile;
[[noreturn]] void fail(const QString &s) {
    throw std::runtime_error(s.toUtf8().constData());
}
void cancel(const std::atomic_bool &stop) {
    if (stop.load())
        fail(QCoreApplication::translate("ComptonProcessing", "已取消谱学分析。"));
}
bool inWindows(double x, const SpectrumWindows &windows) {
    return std::any_of(windows.cbegin(), windows.cend(),
                       [x](auto w) { return x >= w.first && x <= w.second; });
}
void checkWindows(const SpectrumWindows &windows, const QString &name) {
    if (windows.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "请填写%1。").arg(name));
    for (auto w : windows)
        if (!std::isfinite(w.first) || !std::isfinite(w.second) || w.second <= w.first)
            fail(QCoreApplication::translate("ComptonProcessing", "%1的起止值无效。").arg(name));
}

QMap<QString, HfShellInfo> shellInfo(const QVector<Shell> &shells) {
    QMap<QString, HfShellInfo> info;
    for (const auto &shell : shells)
        info.insert(shell.name, {shell.binding, shell.edge});
    return info;
}

QStringList edgeComponents(const QString &edge) {
    if (edge.size() == 3)
        return {edge.left(2), edge.left(1) + edge.last(1)};
    return {edge};
}

double interpolate(const QVector<double> &axis, const QVector<double> &values, double point,
                   double outside = NAN) {
    if (axis.isEmpty() || point < axis.first() || point > axis.last())
        return outside;
    const auto b = std::lower_bound(axis.cbegin(), axis.cend(), point);
    const auto i = b - axis.cbegin();
    if (i == 0 || *b == point)
        return values[i];
    const double t = (point - axis[i - 1]) / (axis[i] - axis[i - 1]);
    return (1 - t) * values[i - 1] + t * values[i];
}

bool coveredBySamples(const QVector<double> &axis, const QVector<double> &values, double point) {
    if (axis.isEmpty() || values.size() != axis.size() || point < axis.first() || point > axis.last())
        return false;
    const auto hi = std::lower_bound(axis.cbegin(), axis.cend(), point);
    const auto i = hi - axis.cbegin();
    return std::isfinite(values[i]) && (*hi == point || (i > 0 && std::isfinite(values[i - 1])));
}

struct Prepared {
    QVector<double> pz, q, normalizedWide, core, coreEnergy, coreProfile;
    double scale = 1.;
};
Prepared prepare(const QVector<double> &energy, const QVector<double> &wide,
                 SpectrumGeometry geometry, const QVector<Shell> &shells, const ComptonSettings &settings,
                 const std::atomic_bool &stop) {
    Scattering scattering(geometry);
    const double e0 = geometry.analyzerKev;
    auto profiles = hfProfiles(scattering, shells, settings.valenceCutoffEv, stop);
    const auto &eGrid = profiles.energy;
    Prepared out;
    QVector<double> hf;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        const double incident = e0 + energy[i] / 1000.;
        if (!(incident > 0))
            fail(QCoreApplication::translate("ComptonProcessing", "入射能量无效。"));
        const double factor = scattering.correction(incident);
        if (!(factor > 0 && std::isfinite(factor)))
            fail(QCoreApplication::translate("ComptonProcessing", "康普顿截面修正无效。"));
        out.pz.append(scattering.pz(incident));
        out.q.append(scattering.qKev(incident) / (electronKev * alpha));
        out.normalizedWide.append(wide[i] * factor);
        out.core.append(interpolate(eGrid, profiles.core, energy[i], energy[i] < 0 ? 0. : NAN));
        hf.append(interpolate(eGrid, profiles.total, energy[i], energy[i] < 0 ? 0. : NAN));
    }
    double observed = 0, expected = 0;
    for (qsizetype i = 1; i < energy.size(); ++i) {
        if (!inWindows(energy[i - 1], settings.normalization) ||
            !inWindows(energy[i], settings.normalization) || !std::isfinite(hf[i - 1]) ||
            !std::isfinite(hf[i]) || !std::isfinite(out.normalizedWide[i - 1]) ||
            !std::isfinite(out.normalizedWide[i]))
            continue;
        double step = (energy[i] - energy[i - 1]) / 2;
        observed += step * (out.normalizedWide[i - 1] + out.normalizedWide[i]);
        expected += step * (hf[i - 1] + hf[i]);
    }
    if (!(observed > 0 && expected > 0))
        fail(QCoreApplication::translate("ComptonProcessing", "宽谱归一化区间缺少正的实验或 HF 面积。"));
    out.scale = expected / observed;
    if (!std::isfinite(out.scale))
        fail(QCoreApplication::translate("ComptonProcessing", "HF 归一化系数无效。"));
    for (auto &v : out.normalizedWide)
        v *= out.scale;
    out.coreEnergy = std::move(profiles.energy);
    out.coreProfile = std::move(profiles.core);
    return out;
}
struct Reference {
    QVector<double> pz, j, clean;
};
Reference referenceFor(const QVector<double> &e, const Prepared &data, const ComptonSettings &settings,
                       const std::atomic_bool &stop) {
    auto residual = data.normalizedWide;
    for (qsizetype i = 0; i < residual.size(); ++i)
        residual[i] -= data.core[i] * settings.coreScale;
    auto fit = SpectrumProcessing::fit(e, residual, {false, settings.coreTail}, stop);
    Reference out;
    for (qsizetype i = e.size(); i-- > 0;) {
        if (!out.pz.isEmpty() && data.pz[i] <= out.pz.last())
            fail(QCoreApplication::translate("ComptonProcessing", "该晶体的电子动量轴不单调。"));
        out.pz.append(data.pz[i]);
        out.j.append(data.q[i] * fit.corrected[i]);
        out.clean.append(inWindows(e[i], settings.cleanReference) ? out.j.last() : NAN);
    }
    return out;
}
double median(QVector<double> &values, qsizetype required) {
    if (values.size() < required)
        return NAN;
    std::sort(values.begin(), values.end());
    return (values[(values.size() - 1) / 2] + values[values.size() / 2]) / 2;
}
QJsonArray ranges(const SpectrumWindows &windows) {
    QJsonArray result;
    for (auto range : windows)
        result.append(QJsonArray{range.first, range.second});
    return result;
}

void subtractLinear(ComptonResult &out, const ProcessedSpectrum &spectrum, const QStringList &labels,
                    const SpectrumWindows &windows, const QString &method, const std::atomic_bool &stop) {
    for (const auto &label : labels) {
        cancel(stop);
        try {
            ComptonCrystal item;
            item.input = spectrum.crystals.value(label);
            item.fit = SpectrumProcessing::fit(spectrum.energyEv, item.input, {false, windows}, stop);
            item.fit.method = method;
            out.crystals.insert(label, std::move(item));
        } catch (const std::exception &ex) {
            out.failures[label] = QString::fromUtf8(ex.what());
        }
    }
    cancel(stop);
}
QMap<QString, Prepared> fitReference(const ProcessedSpectrum &wide,
                                     const QStringList &high, const ComptonSettings &settings,
                                     ComptonResult &out, const std::atomic_bool &stop) {
    checkWindows(settings.normalization, QCoreApplication::translate("ComptonProcessing", "HF 归一化区间"));
    if (settings.normalization.size() != 1)
        fail(QCoreApplication::translate("ComptonProcessing", "HF 归一化使用一个连续区间。"));
    checkWindows(settings.coreTail, QCoreApplication::translate("ComptonProcessing", "HF 芯谱尾部区间"));
    checkWindows(settings.cleanReference, QCoreApplication::translate("ComptonProcessing", "价电子轮廓拟合区间"));
    if (!std::isfinite(settings.coreScale) || settings.coreScale < 0 ||
        !std::isfinite(settings.valenceCutoffEv) || settings.valenceCutoffEv <= 0)
        fail(QCoreApplication::translate("ComptonProcessing", "HF 芯谱比例或价电子截止能量无效。"));
    const auto shells = readShells(settings.hfTable, settings.composition);
    QMap<QString, Prepared> prepared;
    QVector<Reference> refs;
    for (const auto &label : high) {
        cancel(stop);
        try {
            const auto &e = wide.energyForCrystal(label);
            auto data = prepare(e, wide.crystals.value(label),
                                wide.geometry.value(label), shells, settings, stop);
            try {
                refs.append(referenceFor(e, data, settings, stop));
                out.references.append(label);
            } catch (const std::exception &ex) {
                out.referenceFailures[label] = QString::fromUtf8(ex.what());
            }
            prepared.insert(label, std::move(data));
        } catch (const std::exception &ex) {
            out.failures[label] = QString::fromUtf8(ex.what());
        }
    }
    if (refs.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "没有可用于提取价电子轮廓的高 q 宽谱。"));
    QVector<double> clean;
    const auto required = (2 * refs.size() + 2) / 3;
    // As in xrs_ana, take the median across crystals with at least 2/3 reference coverage.
    for (int i = -1600; i < 1000; ++i) {
        if (i % 128 == 0)
            cancel(stop);
        const double p = i * .005;
        QVector<double> measured, selected;
        for (const auto &ref : refs) {
            double raw = interpolate(ref.pz, ref.j, p);
            double fit = interpolate(ref.pz, ref.clean, p);
            if (std::isfinite(raw))
                measured.append(raw);
            if (std::isfinite(fit))
                selected.append(fit);
        }
        out.pz.append(p);
        out.measuredJ.append(median(measured, required));
        clean.append(median(selected, required));
    }
    out.referenceFit =
        SpectrumProcessing::fit(out.pz, clean, {true, {{out.pz.first(), out.pz.last()}}}, stop);
    const auto &peak = out.referenceFit;
    out.parameters["pearson_pz"] = QJsonObject{{"center_au", peak.centerEv},
                                               {"fwhm_au", peak.fwhmEv},
                                               {"exponent", peak.exponent},
                                               {"height", peak.peakHeight},
                                               {"r_squared", peak.rSquared}};
    out.parameters["reference_crystals"] = QJsonArray::fromStringList(out.references);
    for (qsizetype i = 0; i < out.pz.size(); ++i) {
        double u = 2 * (out.pz[i] - peak.centerEv) / peak.fwhmEv;
        out.fittedJ.append(
            std::isfinite(out.measuredJ[i])
                ? peak.peakHeight *
                      std::pow(1 + std::expm1(std::log(2.) / peak.exponent) * u * u, -peak.exponent)
                : NAN);
    }
    return prepared;
}

double valenceAt(const ComptonResult &reference, double pz, double q) {
    return interpolate(reference.pz, reference.fittedJ, pz) / q;
}
} // namespace

QString backgroundComponentKey(BackgroundComponent component) {
    static const QStringList keys{"polynomial", "hf_core", "compton_peak", "asymmetry"};
    return keys.value(int(component));
}

QStringList backgroundHfShellSelection(const QString &text) {
    auto shells = text.split(QRegularExpression("[,，;；\\s]+"), Qt::SkipEmptyParts);
    shells.removeDuplicates();
    return shells;
}

QMap<QString, HfShellInfo> backgroundHfShells(const QString &table, const QString &composition) {
    ComptonSettings settings;
    settings.hfTable = effectiveHfTable(table);
    settings.composition = composition;
    return shellInfo(readShells(settings.hfTable, settings.composition));
}

HfShellSelection resolveHfShellSelection(const QMap<QString, HfShellInfo> &shells, const QStringList &requested) {
    HfShellSelection result;
    for (const auto &token : requested) {
        if (shells.contains(token)) {
            result.identifiers.append(token);
            continue;
        }
        const auto prefix = token.section(':', 0, 0) + ':', edge = token.section(':', 1).toUpper();
        auto match = [&](const QString &component) {
            QString combined;
            if (component.isEmpty())
                return combined;
            for (auto it = shells.cbegin(); it != shells.cend(); ++it) {
                if (!it.key().startsWith(prefix))
                    continue;
                if (it->edge == component)
                    return it.key();
                if (edgeComponents(it->edge).contains(component))
                    combined = it.key();
            }
            return combined;
        };

        const auto direct = match(edge);
        if (!direct.isEmpty()) {
            result.identifiers.append(direct);
            continue;
        }
        const auto components = edgeComponents(edge);
        QStringList joined;
        for (const auto &component : components) {
            const auto identifier = match(component);
            if (!identifier.isEmpty())
                joined.append(identifier);
        }
        if (joined.size() == components.size())
            result.identifiers.append(joined);
        else
            result.missing.append(token);
    }
    result.identifiers.removeDuplicates();
    return result;
}

SpectrumWindows backgroundFitWindows(BackgroundComponent component, const StagedBackgroundSettings &settings) {
    if (!settings.protectedWindows.isEmpty())
        checkWindows(settings.protectedWindows, QCoreApplication::translate("ComptonProcessing", "保护能区"));
    auto windows = settings.windows.at(int(component));
    checkWindows(windows, QCoreApplication::translate("ComptonProcessing", "背景拟合能区"));
    for (const auto &protectedWindow : settings.protectedWindows) {
        SpectrumWindows remaining;
        for (const auto &window : std::as_const(windows)) {
            if (window.second < protectedWindow.first || window.first > protectedWindow.second) {
                remaining.append(window);
                continue;
            }
            const double left = std::nextafter(protectedWindow.first, -INFINITY);
            const double right = std::nextafter(protectedWindow.second, INFINITY);
            if (window.first < left)
                remaining.append({window.first, left});
            if (right < window.second)
                remaining.append({right, window.second});
        }
        windows = std::move(remaining);
    }
    if (windows.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "保护能区覆盖了全部拟合区间。"));
    return windows;
}

CrystalBackground fitBackgroundComponent(BackgroundComponent component, const StagedBackgroundSettings &settings,
                                         const QVector<double> &energy, const QVector<double> &residual,
                                         SpectrumGeometry geometry, const std::atomic_bool &stop) {
    if (energy.size() != residual.size() || energy.size() < 2)
        fail(QCoreApplication::translate("SpectrumProcessing", "缺少可拟合的晶体谱或能量区间。"));
    const auto windows = backgroundFitWindows(component, settings);
    if (component == BackgroundComponent::Polynomial || component == BackgroundComponent::ComptonPeak) {
        auto result = component == BackgroundComponent::Polynomial
            ? SpectrumProcessing::fitPolynomial(energy, residual, {false, windows}, settings.polynomialOrder, stop)
            : SpectrumProcessing::fit(energy, residual, {true, windows, true}, stop);
        result.method = backgroundComponentKey(component);
        return result;
    }

    const bool core = component == BackgroundComponent::HfCore;
    if (!core && !(settings.asymmetryRise > 0 && settings.asymmetryDecay > 0 &&
                  std::isfinite(settings.asymmetryRise) && std::isfinite(settings.asymmetryDecay)))
        fail(QCoreApplication::translate("ComptonProcessing", "非对称修正的宽度须为有限正数。"));
    const Scattering scattering(geometry);
    HfProfiles profiles;
    QJsonObject resolvedShells;
    if (core) {
        if (settings.hfShells.isEmpty())
            fail(QCoreApplication::translate("ComptonProcessing", "请选择要扣除的 HF 背景壳层。"));
        ComptonSettings source;
        source.hfTable = effectiveHfTable(settings.hfTable);
        source.composition = settings.composition;
        auto shells = readShells(source.hfTable, source.composition);
        const auto selection = resolveHfShellSelection(shellInfo(shells), settings.hfShells);
        if (!selection.missing.isEmpty())
            fail(QCoreApplication::translate("ComptonProcessing", "HF 表或样品组分中没有壳层 %1。")
                     .arg(selection.missing.join(", ")));
        shells.removeIf([&](const Shell &s) { return !selection.identifiers.contains(s.name); });
        for (const auto &shell : shells)
            resolvedShells[shell.name] = shell.edge;
        profiles = hfProfiles(scattering, shells, 0., stop);
    }

    QVector<double> basis(energy.size(), NAN);
    long double xx = 0., xy = 0., y = 0., yy = 0.;
    qsizetype count = 0;
    bool left = false, right = false;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        if ((i & 255) == 0)
            cancel(stop);
        if (!std::isfinite(residual[i]))
            continue;
        const double incident = scattering.e0 + energy[i] / 1000.;
        const double correction = scattering.correction(incident), p = scattering.pz(incident);
        if (!(incident > 0 && correction > 0 && std::isfinite(correction) && std::isfinite(p)))
            fail(QCoreApplication::translate("ComptonProcessing", "康普顿截面修正无效。"));
        const double q = scattering.qKev(incident) / (electronKev * alpha);
        const double reference = core
            ? interpolate(profiles.energy, profiles.core, energy[i],
                          energy[i] < profiles.energy.first() ? 0. : NAN)
            : std::tanh(p / settings.asymmetryRise) * std::exp(-std::pow(p / settings.asymmetryDecay, 4)) / q;
        basis[i] = reference / correction;
        if (!std::isfinite(basis[i]))
            fail(QCoreApplication::translate("ComptonProcessing", "背景模型未覆盖全部实测能量点。"));
        if (basis[i] == 0. || !inWindows(energy[i], windows))
            continue;
        xx += static_cast<long double>(basis[i]) * basis[i];
        xy += static_cast<long double>(basis[i]) * residual[i];
        y += residual[i];
        yy += static_cast<long double>(residual[i]) * residual[i];
        ++count;
        left |= p < 0;
        right |= p > 0;
    }
    if (count < 2 || !(xx > 0.))
        fail(QCoreApplication::translate("ComptonProcessing", "拟合能区至少需要两个可约束该背景的实测点。"));
    if (!core && !(left && right))
        fail(QCoreApplication::translate("ComptonProcessing", "非对称修正的拟合能区须覆盖 pz = 0 两侧。"));
    const double scale = core ? std::max(0., double(xy / xx)) : double(xy / xx);
    if (!std::isfinite(scale))
        fail(QCoreApplication::translate("ComptonProcessing", "背景拟合比例无效。"));
    CrystalBackground out;
    out.settings.windows = windows;
    out.method = backgroundComponentKey(component);
    out.parameters["scale"] = scale;
    out.parameters["analyzer_kev"] = geometry.analyzerKev;
    out.parameters["scattering_angle_deg"] = geometry.angleDeg;
    if (core) {
        out.parameters["resolved_shells"] = resolvedShells;
        out.parameters["hf_table"] = QFileInfo(effectiveHfTable(settings.hfTable)).fileName();
        out.parameters["composition"] = settings.composition;
    } else {
        out.parameters["rise_au"] = settings.asymmetryRise;
        out.parameters["decay_au"] = settings.asymmetryDecay;
    }
    const long double variance = yy - y * y / count;
    const long double error = yy - 2 * scale * xy + scale * scale * xx;
    out.rSquared = variance > 0 ? double(1 - error / variance) : NAN;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        out.background.append(basis[i] * scale);
        out.corrected.append(residual[i] - out.background.last());
    }
    return out;
}

CrystalBackground sumBackground(const QVector<double> &input,
                                const QMap<BackgroundComponent, CrystalBackground> &terms) {
    CrystalBackground out;
    out.method = QStringLiteral("staged_background");
    out.background.fill(0., input.size());
    for (const auto &term : terms)
        for (qsizetype i = 0; i < input.size(); ++i)
            out.background[i] += term.background[i];
    out.corrected.reserve(input.size());
    for (qsizetype i = 0; i < input.size(); ++i)
        out.corrected.append(input[i] - out.background[i]);
    return out;
}

StagedSpectrumFit fitBackgroundStages(const StagedBackgroundSettings &settings, const QVector<double> &energy,
                                      const QVector<double> &input, SpectrumGeometry geometry,
                                      const std::atomic_bool &stop) {
    StagedSpectrumFit out;
    auto residual = input;
    for (int i = 0; i < backgroundComponentCount; ++i) {
        if (settings.windows[i].isEmpty())
            continue;
        const auto component = BackgroundComponent(i);
        auto term = fitBackgroundComponent(component, settings, energy, residual, geometry, stop);
        residual = std::move(term.corrected);
        out.terms.insert(component, std::move(term));
    }
    out.total = sumBackground(input, out.terms);
    return out;
}

ComptonResult analyzeLinear(const ProcessedSpectrum &spectrum, const SpectrumWindows &windows,
                            const std::atomic_bool &stop) {
    if (spectrum.crystals.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "请先选择逐晶体谱。"));
    checkWindows(windows, QCoreApplication::translate("ComptonProcessing", "线性拟合区间"));
    ComptonResult out;
    out.parameters = {{"background_mode", "linear_only"}, {"linear_ev", ranges(windows)}};
    subtractLinear(out, spectrum, spectrum.crystals.keys(), windows, QStringLiteral("Linear"), stop);
    return out;
}

ComptonResult analyzeCompton(const ProcessedSpectrum &wide, const ProcessedSpectrum &target,
                             const ComptonSettings &settings, const std::atomic_bool &stop) {
    if (wide.crystals.isEmpty() || !std::isfinite(settings.highQMin) ||
        settings.highQMin < 0)
        fail(QCoreApplication::translate("ComptonProcessing", "请载入宽谱并填写有效的高 q 阈值。"));
    ComptonResult out;
    out.parameters = {{"background_mode", "momentum_split"},
                      {"high_q_min_inv_angstrom", settings.highQMin},
                      {"hf_table", QFileInfo(settings.hfTable).fileName()},
                      {"composition", settings.composition},
                      {"hf_core_scale", settings.coreScale},
                      {"valence_cutoff_ev", settings.valenceCutoffEv},
                      {"hf_normalization_ev", ranges(settings.normalization)},
                      {"core_tail_ev", ranges(settings.coreTail)},
                      {"clean_reference_ev", ranges(settings.cleanReference)},
                      {"high_residual_ev", ranges(settings.highResidual)},
                      {"low_linear_ev", ranges(settings.lowLinear)},
                      {"compton_reference_sources", QJsonArray::fromStringList(wide.sources)}};
    QStringList high, low;
    const auto &e = target.energyEv;
    for (auto it = target.crystals.cbegin(); it != target.crystals.cend(); ++it) {
        const auto &label = it.key();
        const double q = wide.geometry.value(label, target.geometry.value(label)).qMean;
        if (!std::isfinite(q) || q <= 0) {
            out.failures[label] = QCoreApplication::translate("ComptonProcessing", "缺少唯一、有效的晶体 q 值。");
        } else if (q < settings.highQMin) {
            low.append(label);
        } else if (wide.intensityUnit != target.intensityUnit) {
            out.failures[label] = QCoreApplication::translate("ComptonProcessing", "宽谱和目标谱的强度单位不一致。");
        } else {
            const auto &wideRow = wide.crystals.value(label);
            if (std::any_of(e.cbegin(), e.cend(), [&](double energy) {
                    return coveredBySamples(wide.energyForCrystal(label), wideRow, energy);
                }))
                high.append(label);
            else
                out.failures[label] = QCoreApplication::translate("ComptonProcessing", "目标谱缺少同名晶体的宽谱覆盖。");
        }
    }
    if (!low.isEmpty())
        checkWindows(settings.lowLinear, QCoreApplication::translate("ComptonProcessing", "低 q 线性区间"));
    subtractLinear(out, target, low, settings.lowLinear, QStringLiteral("Low q linear"), stop);
    if (high.isEmpty())
        return out;
    try {
        checkWindows(settings.highResidual, QCoreApplication::translate("ComptonProcessing", "高 q 残余直线区间"));
        const auto prepared = fitReference(wide, high, settings, out, stop);
        for (auto it = prepared.cbegin(); it != prepared.cend(); ++it) {
            cancel(stop);
            try {
                ComptonCrystal item;
                item.high = true;
                item.scale = it->scale;
                const auto geometry = wide.geometry.value(it.key());
                const Scattering scattering(geometry);
                const auto &samples = target.crystals.value(it.key());
                const auto &wideEnergy = wide.energyForCrystal(it.key());
                QVector<double> residual;
                for (qsizetype i = 0; i < e.size(); ++i) {
                    const double incident = geometry.analyzerKev + e[i] / 1000.;
                    const double correction = scattering.correction(incident);
                    const bool covered = coveredBySamples(wideEnergy, it->normalizedWide, e[i]);
                    const double valence = covered ? valenceAt(out, scattering.pz(incident),
                        scattering.qKev(incident) / (electronKev * alpha)) : NAN;
                    item.valence.append(valence);
                    item.hfCore.append(covered ? interpolate(it->coreEnergy, it->coreProfile, e[i],
                                                            e[i] < 0 ? 0. : NAN) : NAN);
                    const double observed = std::isfinite(correction) && correction > 0
                        ? samples[i] * correction * item.scale : NAN;
                    item.input.append(observed);
                    residual.append(observed - valence);
                }
                item.fit = SpectrumProcessing::fit(e, residual, {false, settings.highResidual}, stop);
                for (qsizetype i = 0; i < e.size(); ++i)
                    item.fit.background[i] += item.valence[i];
                item.fit.method = "High q HF-normalized Compton valence + residual linear";
                out.crystals.insert(it.key(), std::move(item));
            } catch (const std::exception &ex) {
                out.failures[it.key()] = QString::fromUtf8(ex.what());
            }
        }
    } catch (const std::exception &ex) {
        for (const auto &label : high)
            if (!out.crystals.contains(label) && !out.failures.contains(label))
                out.failures[label] = QString::fromUtf8(ex.what());
    }
    cancel(stop);
    return out;
}

QMap<QString, ComptonTransfer> transferCompton(const ProcessedSpectrum &wide, const QStringList &labels,
                                                const QVector<double> &incidentKev, const ComptonSettings &settings,
                                                const std::atomic_bool &stop) {
    QStringList high;
    for (auto it = wide.crystals.cbegin(); it != wide.crystals.cend(); ++it) {
        const double q = wide.geometry.value(it.key()).qMean;
        if (std::isfinite(q) && q > 0 && q >= settings.highQMin)
            high.append(it.key());
    }
    ComptonResult reference;
    const auto prepared = fitReference(wide, high, settings, reference, stop);
    QMap<QString, ComptonTransfer> transfers;
    for (const auto &label : labels) {
        const auto geometry = wide.geometry.value(label);
        const Scattering scattering(geometry);
        if (!prepared.contains(label))
            fail(QCoreApplication::translate("ComptonProcessing", "晶体 %1 的宽谱不可用。%2").arg(label, reference.failures.value(label)));

        ComptonTransfer out;
        out.analyzerKev = geometry.analyzerKev;
        const auto &source = prepared.constFind(label)->normalizedWide;
        const auto &energy = wide.energyForCrystal(label);
        for (double incident : incidentKev) {
            cancel(stop);
            if (!(std::isfinite(incident) && incident > 0))
                fail(QCoreApplication::translate("ComptonProcessing", "重建通道的入射能量无效。"));
            const double loss = 1000 * (incident - geometry.analyzerKev);
            const double factor = scattering.correction(incident);
            if (!(std::isfinite(factor) && factor > 0))
                fail(QCoreApplication::translate("ComptonProcessing", "重建通道的康普顿截面修正无效。"));
            out.correction.append(factor);
            out.reference.append(interpolate(energy, source, loss));
            out.valence.append(valenceAt(reference, scattering.pz(incident),
                                         scattering.qKev(incident) / (electronKev * alpha)));
        }
        transfers.insert(label, std::move(out));
    }
    return transfers;
}

ComptonTransfer transferCompton(const ProcessedSpectrum &wide, const QString &label,
                                const QVector<double> &incidentKev, const ComptonSettings &settings,
                                const std::atomic_bool &stop) {
    return transferCompton(wide, QStringList{label}, incidentKev, settings, stop).value(label);
}
