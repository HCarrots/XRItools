#include "BondVolume.h"
#include "AnalyzerGeometry.h"
#include "Compute.h"
#include <QCoreApplication>
#include "ImagingIO.h"
#include <Eigen/QR>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>

using namespace ImageUtil;
namespace {
constexpr qsizetype maxSamples = 16000000;
const QString fieldPath = QStringLiteral("/entry/bond/intensity");
const QString diagnosticsPath = QStringLiteral("/entry/bond/diagnostics_json");
const QStringList axisPaths{"/entry/bond/incident_energy_kev", "/entry/bond/x_mm", "/entry/bond/y_mm",
                            "/entry/bond/z_mm"};

qsizetype checkedSize(const QVector<quint64> &shape) {
    qsizetype count = 1;
    if (shape.size() != 4)
        fail(QCoreApplication::translate("BondVolume", "结果数组的维数与格式不一致。"));
    for (auto n : shape) {
        if (n < 2 || n > quint64(maxSamples / count))
            fail(QCoreApplication::translate("BondVolume", "结果尺寸无效或超过 1600 万采样点。"));
        count *= qsizetype(n);
    }
    return count;
}

void checkAxis(const QVector<double> &axis) {
    if (axis.size() < 2)
        fail(QCoreApplication::translate("BondVolume", "各轴至少需要两个坐标。"));
    for (qsizetype i = 0; i < axis.size(); ++i)
        if (!std::isfinite(axis[i]) || (i && axis[i] <= axis[i - 1]))
            fail(QCoreApplication::translate("BondVolume", "坐标轴必须有限且严格递增。"));
}

struct Bracket {
    int first, last;
    double fraction;
};
Bracket bracket(const QVector<double> &axis, double at) {
    constexpr double epsilon = 1e-9;
    if (!std::isfinite(at) || at < axis.first() - epsilon || at > axis.last() + epsilon)
        fail(QCoreApplication::translate("BondVolume", "指定能量超出实测范围。"));
    int hi = int(std::lower_bound(axis.cbegin(), axis.cend(), at) - axis.cbegin());
    if (hi == axis.size())
        hi--;
    if (hi == 0 || std::abs(axis[hi] - at) <= epsilon)
        return {hi, hi, 0};
    if (std::abs(axis[hi - 1] - at) <= epsilon)
        return {hi - 1, hi - 1, 0};
    return {hi - 1, hi, (at - axis[hi - 1]) / (axis[hi] - axis[hi - 1])};
}

template <class T> double valueAt(const T *data, qsizetype stride, Bracket b) {
    const double first = data[b.first * stride];
    return b.first == b.last ? first : first + b.fraction * (double(data[b.last * stride]) - first);
}

struct SpectralIntegral {
    QVector<double> energy;
    QVector<Bracket> points;

    SpectralIntegral(const QVector<double> &axis, QPair<double, double> range) {
        const auto [lo, hi] = range;
        if (!(lo < hi))
            fail(QCoreApplication::translate("BondVolume", "积分区间必须递增。"));
        energy.append(lo);
        for (double e : axis)
            if (lo < e && e < hi)
                energy.append(e);
        energy.append(hi);
        for (double e : energy)
            points.append(bracket(axis, e));
    }

    bool coveredBy(const QVector<bool> &usable) const {
        return std::all_of(points.cbegin(), points.cend(), [&](Bracket b) {
            return usable[b.first] && usable[b.last];
        });
    }

    double area(const double *data, qsizetype stride = 1) const {
        double sum = 0, prev = valueAt(data, stride, points.first());
        for (qsizetype i = 1; i < points.size(); ++i) {
            const double current = valueAt(data, stride, points[i]);
            sum += .5 * (prev + current) * (energy[i] - energy[i - 1]);
            prev = current;
        }
        return sum;
    }
};

bool supported(const BondVolume &v, qsizetype voxel) {
    const auto yz = v.axes[2].size() * v.axes[3].size();
    return v.sensitivity[voxel / yz] > v.diagnostics.value("x_sensitivity_floor").toDouble();
}

// Gaussian on X only, with the same four-sigma truncation and reflected edges as gaussian_filter1d.
void smoothDepth(QVector<double> &field, qsizetype nx, double sigmaBins) {
    const qsizetype radius = qsizetype(4. * sigmaBins + .5);
    if (!radius)
        return;
    QVector<double> kernel(2 * radius + 1);
    for (qsizetype k = -radius; k <= radius; ++k)
        kernel[k + radius] = std::exp(-.5 * k * k / (sigmaBins * sigmaBins));
    const auto total = std::accumulate(kernel.cbegin(), kernel.cend(), 0.);
    for (auto &weight : kernel)
        weight /= total;
    const auto *weights = kernel.constData();
    const auto yz = field.size() / nx;
    auto *values = field.data();
    tbb::parallel_for(tbb::blocked_range<qsizetype>(0, yz), [&](const auto &range) {
        QVector<double> profile(nx + 2 * radius);
        for (auto cell = range.begin(); cell < range.end(); ++cell) {
            for (qsizetype i = 0; i < profile.size(); ++i) {
                const auto j = (i - radius + 4 * nx) % (2 * nx);
                profile[i] = values[(j < nx ? j : 2 * nx - 1 - j) * yz + cell];
            }
            for (qsizetype i = 0; i < nx; ++i)
                values[i * yz + cell] = std::inner_product(weights, weights + kernel.size(), profile.constData() + i, 0.);
        }
    });
}
} // namespace

qsizetype BondVolume::voxelCount() const {
    return axes.size() == 4 ? axes[1].size() * axes[2].size() * axes[3].size() : 0;
}

qsizetype BondVolume::voxel(int x, int y, int z) const {
    return (qsizetype(x) * axes[2].size() + y) * axes[3].size() + z;
}

BondSpectralMean::BondSpectralMean(const DirectVolume &volume, const QString &module) {
    if (volume.axes.size() != 4 || volume.axes[0].size() < 2 ||
        volume.channelCovered.size() != volume.axes[0].size() || volume.rate.size() != volume.crystals.size())
        return;
    const auto &incident = volume.axes[0];
    const auto voxels = volume.voxelCount();
    double lo = -INFINITY, hi = INFINITY, gridReference = NAN;
    for (qsizetype i = 0; i < volume.crystals.size(); ++i) {
        const auto &crystal = volume.crystals[i];
        if (!module.isEmpty() && AnalyzerGeometry::moduleForCrystal(crystal.label) != module)
            continue;
        ++m_total;
        const double analyzer = crystal.analyzerKev;
        if (!std::isfinite(analyzer) || analyzer <= 0. || volume.rate[i].size() != incident.size() * voxels)
            continue;
        m_crystals.append(i);
        const double first = 1000. * (incident.first() - analyzer);
        if (first > lo) {
            lo = first;
            gridReference = analyzer;
        }
        hi = std::min(hi, 1000. * (incident.last() - analyzer));
    }
    if (!(hi > lo))
        return;
    // Use native sampling from the crystal at the lower edge of the shared energy-loss range.
    constexpr double roundoffEv = 1e-9;
    m_energy.append(lo);
    for (double value : incident) {
        const double loss = 1000. * (value - gridReference);
        if (loss - lo > roundoffEv && hi - loss > roundoffEv)
            m_energy.append(loss);
    }
    m_energy.append(hi);
    m_samples.reserve(m_energy.size());
    for (const double loss : std::as_const(m_energy)) {
        QVector<Sample> row;
        row.reserve(m_crystals.size());
        for (const auto crystal : std::as_const(m_crystals)) {
            const auto interval = bracket(incident, volume.crystals[crystal].analyzerKev + loss / 1000.);
            if (!volume.channelCovered[interval.first] || !volume.channelCovered[interval.last]) {
                row.clear();
                break;
            }
            row.append({interval.first, interval.last, interval.fraction});
        }
        m_samples.append(std::move(row));
    }
}

QVector<bool> BondSpectralMean::coverage(const QVector<BondSpectralProcessor> &processors) const {
    QVector<bool> covered;
    covered.reserve(m_samples.size());
    for (const auto &row : m_samples) {
        bool valid = !row.isEmpty();
        for (qsizetype i = 0; valid && !processors.isEmpty() && i < row.size(); ++i) {
            const auto &member = processors[i].coverage();
            valid = member[row[i].first] && member[row[i].last];
        }
        covered.append(valid);
    }
    return covered;
}

QVector<double> BondSpectralMean::spectrum(const DirectVolume &volume, qsizetype voxel,
                                           const QVector<qsizetype> &indices,
                                           const QVector<BondSpectralProcessor> &processors) const {
    const auto voxels = volume.voxelCount();
    QVector<double> result;
    if (voxel < 0 || voxel >= voxels)
        return result;
    const auto count = indices.isEmpty() ? m_samples.size() : indices.size();
    QVector<QVector<double>> corrected;
    for (qsizetype member = 0; member < processors.size(); ++member) {
        const auto *rates = volume.rate[m_crystals[member]].constData() + voxel;
        QVector<double> row(volume.axes[0].size());
        for (qsizetype i = 0; i < row.size(); ++i)
            row[i] = rates[i * voxels];
        if (!processors[member].apply(row))
            return QVector<double>(count, NAN);
        corrected.append(std::move(row));
    }
    result.reserve(count);
    for (qsizetype i = 0; i < count; ++i) {
        const auto &row = m_samples[indices.isEmpty() ? i : indices[i]];
        if (row.isEmpty()) {
            result.append(NAN);
            continue;
        }
        double total = 0.;
        for (qsizetype member = 0; member < row.size(); ++member) {
            const auto &point = row[member];
            const Bracket interval{point.first, point.last, point.fraction};
            if (corrected.isEmpty()) {
                const auto *rates = volume.rate[m_crystals[member]].constData() + voxel;
                total += valueAt(rates, voxels, interval);
            } else
                total += valueAt(corrected[member].constData(), 1, interval);
        }
        result.append(total / row.size());
    }
    return result;
}

QVector<double> BondSpectralMean::field(const DirectVolume &volume, double firstEv, std::optional<double> secondEv,
                                        bool integrate, const QVector<BondSpectralProcessor> &processors,
                                        const std::optional<BondSpectralProcessor> &postprocess) const {
    checkAxis(m_energy);
    if ((!processors.isEmpty() && processors.size() != m_crystals.size()) ||
        std::any_of(processors.cbegin(), processors.cend(), [&](const auto &processor) {
            return processor.coverage().size() != volume.axes[0].size();
        }) || (postprocess && postprocess->coverage().size() != m_energy.size()))
        fail(QCoreApplication::translate("BondVolume", "处理能量轴与四维结果不一致。"));
    if (integrate && !secondEv)
        fail(QCoreApplication::translate("BondVolume", "积分区间必须递增。"));
    if (!integrate && secondEv && firstEv == *secondEv)
        fail(QCoreApplication::translate("BondVolume", "请选择两个不同的能量。"));

    const auto covered = coverage(processors);
    // A fit or normalization on the mean needs the full spectrum. Otherwise pack just the
    // grid points contributing to the requested field, including off-grid endpoint neighbors.
    QVector<qsizetype> indices;
    QVector<int> offsets(m_energy.size(), -1);
    auto prepare = [&](Bracket &point) {
        for (auto *index : {&point.first, &point.last}) {
            if (!covered[*index] || (postprocess && !postprocess->coverage()[*index]))
                fail(QCoreApplication::translate("BondVolume", "指定能量所需的通道未收敛，请选择已收敛通道。"));
            if (postprocess)
                continue;
            auto &offset = offsets[*index];
            if (offset < 0) {
                offset = int(indices.size());
                indices.append(*index);
            }
            *index = offset;
        }
    };
    std::optional<SpectralIntegral> integral;
    Bracket first{}, second{};
    if (integrate) {
        integral.emplace(m_energy, qMakePair(firstEv, *secondEv));
        for (auto &point : integral->points)
            prepare(point);
    } else {
        first = bracket(m_energy, firstEv);
        prepare(first);
        if (secondEv) {
            second = bracket(m_energy, *secondEv);
            prepare(second);
        }
    }

    QVector<double> out(volume.voxelCount(), NAN);
    auto *result = out.data();
    tbb::parallel_for(tbb::blocked_range<qsizetype>(0, out.size(), 128), [&](const auto &range) {
        for (auto voxel = range.begin(); voxel < range.end(); ++voxel) {
            auto row = spectrum(volume, voxel, indices, processors);
            if (postprocess && !postprocess->apply(row))
                continue;
            const auto *data = row.constData();
            double value = integral ? integral->area(data) : valueAt(data, 1, first);
            if (secondEv && !integral)
                value = valueAt(data, 1, second) - value;
            if (std::isfinite(value))
                result[voxel] = value;
        }
    });
    return out;
}

BondCarbonContrast BondImaging::carbonContrast(const DirectVolume &volume, const QVector<qsizetype> &candidates,
                                               double maxFwhmMm, double minRateHz, double sigmaMm, double supportPercent) {
    const auto invalid = [] {
        fail(QCoreApplication::translate("BondVolume", "碳 K 边衬度参数或晶体选择无效。"));
    };
    const auto n = volume.voxelCount();
    if (!n || volume.crystals.size() != volume.rate.size() || volume.channelCovered.size() != volume.axes[0].size() ||
        !std::isfinite(maxFwhmMm) || maxFwhmMm < 0. || !std::isfinite(minRateHz) || minRateHz < 0. ||
        !std::isfinite(sigmaMm) || sigmaMm < 0. || !(supportPercent >= 0. && supportPercent < 100.))
        invalid();
    const auto &incident = volume.axes[0], &x = volume.axes[1];
    checkAxis(incident);
    checkAxis(x);
    const auto dx = (x.last() - x.first()) / (x.size() - 1);
    if (sigmaMm > 0.)
        for (qsizetype i = 1; i < x.size(); ++i)
            if (sigmaMm > x.last() - x.first() || std::abs(x[i] - x[i - 1] - dx) > 1e-9 * std::max(1., dx))
                fail(QCoreApplication::translate("BondVolume", "X 轴须等间距，且平滑宽度不能超过测量范围。"));

    // Sample each analyzer on the requested half-eV grid before summing. Only four
    // spatial fields are needed, independent of the number of crystals and energy points.
    struct Sample {
        const float *rate;
        Bracket interval;
        double weight;
    };
    enum Band { Mid, Side, Pi, Reference };
    std::array<QVector<Sample>, 4> plan;
    BondCarbonContrast out;
    QVector<bool> seen(volume.crystals.size(), false);
    for (const auto i : candidates) {
        if (i < 0 || i >= seen.size() || seen[i])
            invalid();
        seen[i] = true;
        const auto &g = volume.crystals[i];
        if (!(std::isfinite(g.analyzerKev) && g.analyzerKev > 0.) ||
            (maxFwhmMm > 0. && !(g.fwhmMm > 0. && g.fwhmMm <= maxFwhmMm)))
            continue;
        const auto &rate = volume.rate[i];
        if (rate.size() % n || rate.size() / n != incident.size())
            invalid();
        if (minRateHz > 0.) {
            const auto hz = std::accumulate(rate.cbegin(), rate.cend(), 0.) / (rate.size() / x.size());
            if (!(hz > minRateHz))
                continue;
        }
        auto loss = incident;
        for (auto &e : loss)
            e = (e - g.analyzerKev) * 1000.;
        if (loss.first() > 284.5 + 1e-9 || loss.last() < 306. - 1e-9)
            fail(QCoreApplication::translate("BondVolume", "晶体 %1 的能损范围未覆盖碳 K 边所需的 284.5 至 306 eV。").arg(g.label));
        const auto window = [&](Band band, double lo, double hi, double weight = 1.) {
            const auto count = int((hi - lo) * 2) + 1;
            for (int k = 0; k < count; ++k) {
                const auto b = bracket(loss, lo + .5 * k);
                if (!volume.channelCovered[b.first] || !volume.channelCovered[b.last])
                    fail(QCoreApplication::translate("BondVolume", "晶体 %1 的碳 K 边能窗包含未覆盖通道。").arg(g.label));
                plan[band].append(Sample{rate.constData(), b, weight / count});
            }
        };
        window(Mid, 301., 303.);
        window(Side, 298., 300., .5);
        window(Side, 304., 306., .5);
        window(Pi, 284.5, 286.);
        window(Reference, 291.5, 293.);
        out.labels.append(g.label);
    }
    if (out.labels.isEmpty())
        fail(QCoreApplication::translate("BondVolume", "没有符合筛选条件且已标定能量零点的晶体。缺少空间分辨率时，可将最大 FWHM 设为 0。"));

    const auto sumBand = [&](const QVector<Sample> &samples) {
        QVector<double> field(n, 0.);
        auto *data = field.data();
        tbb::parallel_for(tbb::blocked_range<qsizetype>(0, n, 1024), [&](const auto &range) {
            for (const auto &s : samples)
                for (auto v = range.begin(); v < range.end(); ++v)
                    data[v] += s.weight * valueAt(s.rate + v, n, s.interval);
        });
        smoothDepth(field, x.size(), sigmaMm / dx);
        return field;
    };
    const auto side = sumBand(plan[Side]), ref = sumBand(plan[Reference]);
    const double minSide = *std::max_element(side.cbegin(), side.cend()) * supportPercent / 100.;
    const double minRef = *std::max_element(ref.cbegin(), ref.cend()) * supportPercent / 100.;
    out.dipPercent = sumBand(plan[Mid]);
    out.piPercent = sumBand(plan[Pi]);
    bool valid = false;
    for (qsizetype v = 0; v < n; ++v) {
        auto &dip = out.dipPercent[v], &pi = out.piPercent[v];
        if (side[v] > minSide && ref[v] > minRef) {
            dip = 100. * (1. - dip / side[v]);
            pi = 100. * pi / ref[v];
            if (std::isfinite(dip) && std::isfinite(pi)) {
                valid = true;
                continue;
            }
        }
        dip = pi = NAN;
    }
    if (!valid)
        fail(QCoreApplication::translate("BondVolume", "碳 K 边衬度没有有效体素，请检查计数率和强度门槛。"));
    return out;
}

BondConcentration BondImaging::concentration(const BondVolume &volume, int offChannel, int onChannel,
                                              double floor, const std::atomic_bool &stop) {
    cancel(stop);
    const auto voxels = volume.voxelCount();
    const auto energies = volume.axes.value(0).size();
    if (!voxels || volume.sensitivity.size() != volume.axes[1].size() ||
        volume.intensity.size() % voxels != 0 || volume.intensity.size() / voxels != energies ||
        volume.converged.size() != energies)
        fail(QCoreApplication::translate("BondVolume", "四维体素数据或灵敏度维度不匹配。"));
    if (offChannel < 0 || offChannel >= energies || onChannel < 0 || onChannel >= energies ||
        offChannel == onChannel)
        fail(QCoreApplication::translate("BondVolume", "请选择两个不同且有效的能量通道。"));
    if (!volume.converged[offChannel] || !volume.converged[onChannel])
        fail(QCoreApplication::translate("BondVolume", "所选通道未收敛，无法计算浓度比。"));
    if (!std::isnan(floor) && !(std::isfinite(floor) && floor > 0.))
        fail(QCoreApplication::translate("BondVolume", "分母下限须为正且有限。"));
    const auto *off = volume.intensity.constData() + qsizetype(offChannel) * voxels;
    const auto *on = volume.intensity.constData() + qsizetype(onChannel) * voxels;
    const auto yz = volume.axes[2].size() * volume.axes[3].size();
    const auto supportFloor = volume.diagnostics.value("x_sensitivity_floor").toDouble();
    if (std::isnan(floor)) {
        double mean = 0.;
        qsizetype count = 0;
        for (qsizetype voxel = 0; voxel < voxels; ++voxel) {
            if (voxel % 128 == 0)
                cancel(stop);
            if (volume.sensitivity[voxel / yz] > supportFloor && std::isfinite(off[voxel]) && off[voxel] > 0.)
                mean += (off[voxel] - mean) / ++count;
        }
        floor = std::max(std::numeric_limits<double>::denorm_min(), .01 * mean);
    }
    BondConcentration result;
    result.offChannel = offChannel;
    result.onChannel = onChannel;
    result.floor = floor;
    result.fraction.fill(std::numeric_limits<double>::quiet_NaN(), voxels);
    for (qsizetype voxel = 0; voxel < voxels; ++voxel) {
        if (voxel % 128 == 0)
            cancel(stop);
        if (!(volume.sensitivity[voxel / yz] > supportFloor) || !std::isfinite(off[voxel]) ||
            off[voxel] <= floor || !std::isfinite(on[voxel]))
            continue;
        const double value = on[voxel] / off[voxel] - 1.;
        if (std::isfinite(value)) {
            result.fraction[voxel] = value;
            result.maxAbsolute = std::max(result.maxAbsolute, std::abs(value));
            ++result.valid;
        }
    }
    return result;
}

BondVolume BondImaging::loadLegacyV1(const QString &path) {
    ImagingH5 hdf(path);
    if (!hdf.contains(fieldPath) && hdf.contains("/entry/bond/contrast"))
        fail(QCoreApplication::translate("BondVolume", "此文件是旧版三维差值结果。请在数据浏览器中查看，或选择四维体素 HDF5。"));
    const auto shape = HdfFile::inspect(path, fieldPath).dims;
    checkedSize(shape);
    BondVolume out;
    auto readVector = [&](const QString &name, quint64 expected) {
        if (HdfFile::inspect(path, name).dims != QVector<quint64>{expected})
            fail(QCoreApplication::translate("BondVolume", "四维结果坐标或诊断尺寸不一致。"));
        return hdf.read(name);
    };
    for (int i = 0; i < axisPaths.size(); ++i) {
        auto axis = readVector(axisPaths[i], shape[i]);
        checkAxis(axis);
        out.axes.append(std::move(axis));
    }
    out.sensitivity = readVector("/entry/bond/x_sensitivity", shape[1]);
    for (double value : out.sensitivity)
        if (!std::isfinite(value) || value < 0)
            fail(QCoreApplication::translate("BondVolume", "无效的 X 灵敏度。"));
    for (double value : readVector("/entry/bond/channel_converged", shape[0])) {
        if (value != 0 && value != 1)
            fail(QCoreApplication::translate("BondVolume", "无效的通道收敛标记。"));
        out.converged.append(value == 1);
    }
    out.diagnostics = QJsonDocument::fromJson(hdf.text(diagnosticsPath).toUtf8()).object();
    if (out.diagnostics.value("schema").toString() != ConfigDoc::schema(ConfigDoc::Type::BondV1))
        fail(QCoreApplication::translate("BondVolume", "无法识别四维结果版本。"));
    out.intensity = hdf.read(fieldPath);
    return out;
}

struct BondSpectralProcessor::Prepared {
    QVector<double> energy;
    QVector<bool> usable;
    BondSpectralSettings settings;
    std::optional<SpectralIntegral> match, normalize;
    double referenceArea = 0.;
    QVector<int> fitPoints;
};

const BondSpectralSettings &BondSpectralProcessor::settings() const {
    return m_prepared->settings;
}

BondSpectralProcessor::BondSpectralProcessor(const QVector<double> &energy, const QVector<bool> &covered,
                                             BondSpectralSettings settings) {
    checkAxis(energy);
    if (energy.size() != covered.size())
        fail(QCoreApplication::translate("BondVolume", "处理能量轴与四维结果不一致。"));
    auto plan = std::make_shared<Prepared>();
    plan->energy = energy;
    plan->usable = covered;
    plan->settings = std::move(settings);
    for (const auto &range : plan->settings.background) {
        if (!(range.first < range.second))
            fail(QCoreApplication::translate("BondVolume", "拟合或归一化能区必须递增。"));
        bracket(energy, range.first);
        bracket(energy, range.second);
    }
    auto &usable = plan->usable;
    auto prepareIntegral = [&](QPair<double, double> range) {
        SpectralIntegral integral(energy, range);
        if (!integral.coveredBy(usable))
            fail(QCoreApplication::translate("BondVolume", "积分区间包含未收敛通道或超出参考轮廓覆盖。"));
        return integral;
    };
    if (const auto &compton = plan->settings.compton) {
        if (compton->reference.size() != energy.size() || compton->valence.size() != energy.size() ||
            compton->correction.size() != energy.size())
            fail(QCoreApplication::translate("BondVolume", "康普顿参考与重建能量轴不一致。"));
        for (qsizetype e = 0; e < energy.size(); ++e) {
            if (!(std::isfinite(compton->correction[e]) && compton->correction[e] > 0))
                fail(QCoreApplication::translate("BondVolume", "康普顿截面修正无效。"));
            usable[e] = usable[e] && std::isfinite(compton->valence[e]);
        }
        plan->match = prepareIntegral(compton->matchWindow);
        plan->referenceArea = plan->match->area(compton->reference.constData());
        if (!(std::isfinite(plan->referenceArea) && plan->referenceArea > 0))
            fail(QCoreApplication::translate("BondVolume", "幅度匹配区间需要完整覆盖和正的宽谱积分。"));
    }
    if (plan->settings.normalization)
        plan->normalize = prepareIntegral(*plan->settings.normalization);
    const auto &background = plan->settings.background;
    for (int e = 0; e < energy.size(); ++e)
        if (usable[e] && std::any_of(background.cbegin(), background.cend(),
                                    [&](auto range) { return energy[e] >= range.first - 1e-9 &&
                                                            energy[e] <= range.second + 1e-9; }))
            plan->fitPoints.append(e);
    if (!background.isEmpty() && plan->fitPoints.size() < 2)
        fail(QCoreApplication::translate("BondVolume", "背底能区至少需要两个已收敛且有参考覆盖的能量点。"));
    m_prepared = std::move(plan);
}

const QVector<bool> &BondSpectralProcessor::coverage() const {
    return m_prepared->usable;
}

bool BondSpectralProcessor::apply(QVector<double> &row) const {
    const auto &plan = *m_prepared;
    const auto &energy = plan.energy;
    if (row.size() != energy.size())
        return false;
    for (qsizetype e = 0; e < row.size(); ++e)
        if (!plan.usable[e])
            row[e] = NAN;
    const auto &compton = plan.settings.compton;
    if (compton) {
        for (qsizetype e = 0; e < energy.size(); ++e)
            row[e] *= compton->correction[e];
        const double scale = plan.match->area(row.constData()) / plan.referenceArea;
        if (!(std::isfinite(scale) && scale > 0))
            return false;
        for (qsizetype e = 0; e < energy.size(); ++e)
            row[e] -= scale * compton->valence[e];
    }
    const auto &fitPoints = plan.fitPoints;
    if (!fitPoints.isEmpty()) {
        double meanX = 0, meanY = 0;
        int count = 0;
        for (int e : fitPoints)
            if (std::isfinite(row[e])) {
                meanX += energy[e];
                meanY += row[e];
                ++count;
            }
        if (count < 2)
            return false;
        meanX /= count;
        meanY /= count;
        double xx = 0, xy = 0;
        for (int e : fitPoints)
            if (std::isfinite(row[e])) {
                const double dx = energy[e] - meanX;
                xx += dx * dx;
                xy += dx * (row[e] - meanY);
            }
        for (qsizetype e = 0; e < energy.size(); ++e)
            row[e] -= meanY + (xy / xx) * (energy[e] - meanX);
    }
    // Return to the reconstruction's intensity scale before any optional area normalization.
    if (compton)
        for (qsizetype e = 0; e < energy.size(); ++e)
            row[e] /= compton->correction[e];
    const double area = plan.normalize ? plan.normalize->area(row.constData()) : 1.;
    if (!(std::isfinite(area) && area > 0))
        return false;
    for (auto &value : row)
        value /= area;
    return true;
}

QVector<double> BondImaging::process(const BondVolume &v, const QVector<double> &energy,
                                     const BondSpectralSettings &settings, const std::atomic_bool &stop) {
    if (energy.size() != v.axes[0].size())
        fail(QCoreApplication::translate("BondVolume", "处理能量轴与四维结果不一致。"));
    const BondSpectralProcessor plan(energy, v.converged, settings);
    const auto n = v.voxelCount();
    QVector<double> out(v.intensity.size(), NAN), row(energy.size());
    const auto *input = v.intensity.constData();
    auto *result = out.data();
    for (qsizetype i = 0; i < n; ++i) {
        if (i % 128 == 0)
            cancel(stop);
        if (!supported(v, i))
            continue;
        for (qsizetype e = 0; e < energy.size(); ++e)
            row[e] = input[e * n + i];
        if (plan.apply(row))
            for (qsizetype e = 0; e < energy.size(); ++e)
                result[e * n + i] = row[e];
    }
    cancel(stop);
    if (std::none_of(out.cbegin(), out.cend(), [](double value) { return std::isfinite(value); }))
        fail(QCoreApplication::translate("BondVolume", "所选参数未生成有效体素谱，请检查能区、参考覆盖和积分面积。"));
    return out;
}

QVector<double> BondImaging::energySlice(const BondVolume &v, const QVector<double> &data,
                                         const QVector<double> &energy, double at, bool requireConvergence) {
    checkAxis(energy);
    if (energy.size() != v.axes[0].size() || data.size() != v.intensity.size())
        fail(QCoreApplication::translate("BondVolume", "能量轴与四维结果不一致。"));
    const auto b = bracket(energy, at);
    if (requireConvergence && (!v.converged[b.first] || !v.converged[b.last]))
        fail(QCoreApplication::translate("BondVolume", "指定能量所需的通道未收敛，请选择已收敛通道。"));
    const auto n = v.voxelCount();
    QVector<double> out(n, NAN);
    for (qsizetype i = 0; i < n; ++i)
        if (!requireConvergence || supported(v, i))
            out[i] = valueAt(data.constData() + i, n, b);
    return out;
}

QVector<double> BondImaging::energyIntegral(const BondVolume &v, const QVector<double> &data,
                                           QPair<double, double> boundsKev) {
    const auto n = v.voxelCount();
    if (!n || v.converged.size() != v.axes[0].size() || v.sensitivity.size() != v.axes[1].size() ||
        data.size() != n * v.axes[0].size())
        fail(QCoreApplication::translate("BondVolume", "能量轴与四维结果不一致。"));
    const auto &energy = v.axes[0];
    checkAxis(energy);
    const SpectralIntegral integral(energy, boundsKev);
    if (!integral.coveredBy(v.converged))
        fail(QCoreApplication::translate("BondVolume", "积分区间包含未收敛通道，请选择连续的已收敛能区。"));

    QVector<double> out(n, NAN);
    const auto *input = data.constData();
    for (qsizetype i = 0; i < n; ++i) {
        if (!supported(v, i))
            continue;
        const double area = integral.area(input + i, n);
        if (std::isfinite(area))
            out[i] = area;
    }
    return out;
}

QVector<BondTriangle> BondImaging::surface(const BondVolume &v, const QVector<double> &field, double level,
                                           const std::atomic_bool &stop) {
    if (v.axes.size() != 4)
        fail(QCoreApplication::translate("BondVolume", "等值面输入无效。"));
    return Isosurface::extract(v.axes.sliced(1), field.constData(), field.size(), level, stop);
}

BondReferenceSlice BondImaging::fitReferenceSlice(
    const BondVolume &v, int z, double analyzerKev, const BondReferenceSpectrum &matrix,
    const BondReferenceSpectrum &target, std::optional<QPair<double, double>> window, double threshold,
    const std::atomic_bool &stop) {
    if (v.axes.size() != 4 || z < 0 || z >= v.axes[3].size() || !(analyzerKev > 0) ||
        !std::isfinite(analyzerKev) || !std::isfinite(threshold) || threshold < 0)
        fail(QCoreApplication::translate("BondVolume", "请检查 Z 切片、分析器能量和系数阈值。"));
    for (const auto *ref : {&matrix, &target}) {
        checkAxis(ref->energyEv);
        if (ref->intensity.size() != ref->energyEv.size())
            fail(QCoreApplication::translate("BondVolume", "参考谱的能量与强度长度不一致。"));
    }
    BondReferenceSlice out;
    out.z = z;
    out.threshold = threshold;
    QVector<qsizetype> channels;
    const double lo = std::max(matrix.energyEv.first(), target.energyEv.first());
    const double hi = std::min(matrix.energyEv.last(), target.energyEv.last());
    if (window && (!(window->first < window->second) || window->first < lo || window->second > hi))
        fail(QCoreApplication::translate("BondVolume", "拟合能区须位于两条参考谱共同覆盖的能量范围内。"));
    const auto &incident = v.axes[0];
    for (qsizetype i = 0; i < incident.size(); ++i) {
        const double e = 1000 * (incident[i] - analyzerKev);
        if (!v.converged[i] || e < lo - 1e-9 || e > hi + 1e-9 ||
            (window && (e < window->first - 1e-9 || e > window->second + 1e-9)))
            continue;
        const double a = valueAt(matrix.intensity.constData(), 1, bracket(matrix.energyEv, e));
        const double b = valueAt(target.intensity.constData(), 1, bracket(target.energyEv, e));
        if (!std::isfinite(a) || !std::isfinite(b))
            fail(QCoreApplication::translate("BondVolume", "拟合能区的参考谱含缺失强度。"));
        channels.append(i);
        out.energyEv.append(e);
        out.matrixReference.append(a);
        out.targetReference.append(b);
    }
    if (channels.size() < 5)
        fail(QCoreApplication::translate("BondVolume", "两条参考谱与样品的共同拟合能区内至少需要五个已收敛通道。"));
    for (auto *ref : {&out.matrixReference, &out.targetReference}) {
        double scale = 0.;
        for (double value : std::as_const(*ref))
            scale = std::max(scale, std::abs(value));
        if (!(scale > 0.))
            fail(QCoreApplication::translate("BondVolume", "参考谱在拟合能区内没有有效强度。"));
        for (double &value : *ref)
            value /= scale;
    }

    const auto n = channels.size();
    const double span = out.energyEv.last() - out.energyEv.first();
    const double center = out.energyEv.first() + .5 * span;
    Eigen::MatrixXd design(n, 4);
    for (qsizetype i = 0; i < n; ++i)
        design.row(i) << 1., (out.energyEv[i] - center) / span, out.matrixReference[i], out.targetReference[i];
    const Eigen::MatrixXd matrixOnly = design.leftCols(3);
    const auto matrixFit = matrixOnly.colPivHouseholderQr();
    auto fullFit = design.colPivHouseholderQr();
    fullFit.setThreshold(1e-8);
    if (fullFit.rank() < 4)
        fail(QCoreApplication::translate("BondVolume", "参考谱和线性背底在所选能区内无法独立区分。"));

    const auto nx = v.axes[1].size(), ny = v.axes[2].size(), voxels = v.voxelCount();
    out.total.fill(NAN, nx * ny);
    out.residual.fill(NAN, nx * ny);
    out.coefficient.fill(NAN, nx * ny);
    out.positiveMean.fill(0., n);
    out.negativeMean.fill(0., n);
    Eigen::VectorXd row(n), corrected(n);
    qsizetype fitted = 0;
    for (qsizetype y = 0; y < ny; ++y) {
        for (qsizetype x = 0; x < nx; ++x) {
            const auto pixel = y * nx + x;
            if (pixel % 128 == 0)
                cancel(stop);
            const auto voxel = v.voxel(int(x), int(y), z);
            if (!supported(v, voxel))
                continue;
            for (qsizetype i = 0; i < n; ++i)
                row[i] = v.intensity[channels[i] * voxels + voxel];
            if (!row.allFinite())
                continue;
            const Eigen::Vector3d backgroundFit = matrixFit.solve(row);
            const Eigen::Vector4d coefficients = fullFit.solve(row);
            ++fitted;
            out.total[pixel] = row.sum();
            out.residual[pixel] = (row - matrixOnly * backgroundFit).squaredNorm();
            out.coefficient[pixel] = coefficients[3];
            if (std::abs(coefficients[3]) <= threshold)
                continue;
            corrected = row - design.leftCols(2) * coefficients.head<2>();
            const double peak = corrected.cwiseAbs().maxCoeff();
            if (!(peak > 0.))
                continue;
            auto &mean = coefficients[3] > 0. ? out.positiveMean : out.negativeMean;
            auto &count = coefficients[3] > 0. ? out.positiveCount : out.negativeCount;
            ++count;
            for (qsizetype i = 0; i < n; ++i)
                mean[i] += corrected[i] / peak;
        }
    }
    if (!fitted)
        fail(QCoreApplication::translate("BondVolume", "当前切片没有覆盖完整拟合能区的有效体素。"));
    for (auto [curve, count] : {std::pair{&out.positiveMean, out.positiveCount},
                               std::pair{&out.negativeMean, out.negativeCount}}) {
        if (count == 0)
            curve->clear();
        else
            for (double &value : *curve)
                value /= count;
    }
    cancel(stop);
    return out;
}
