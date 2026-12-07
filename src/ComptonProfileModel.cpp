#include "ComptonProfileModel.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#include <stdexcept>

namespace {
[[noreturn]] void fail(const QString &s) {
    throw std::runtime_error(s.toUtf8().constData());
}
void cancel(const std::atomic_bool &stop) {
    if (stop.load())
        fail(QCoreApplication::translate("ComptonProcessing", "已取消谱学分析。"));
}
const QMap<QString, QStringList> &standardShellColumns() {
    static const auto columns = [] {
        QMap<QString, QStringList> result;
        QFile file(":/dabax/ComptonShellMap.tsv");
        if (!file.open(QIODevice::ReadOnly))
            return result;
        QTextStream stream(&file);
        while (!stream.atEnd()) {
            const auto line = stream.readLine().split('\t');
            if (line.size() > 1 && !line.first().startsWith('#'))
                result.insert(line.first(), line.mid(1));
        }
        return result;
    }();
    return columns;
}

} // namespace

namespace ComptonProfile {
Scattering::Scattering(SpectrumGeometry g)
    : e0(g.analyzerKev),
      halfAngleFactor(2 * std::pow(std::sin(g.angleDeg * 3.14159265358979323846 / 360.), 2)) {
    if (!(e0 > 0 && std::isfinite(e0) && g.angleDeg > 0 && g.angleDeg <= 180))
        fail(QCoreApplication::translate("ComptonProcessing", "缺少有效的分析器能量或散射角。"));
}
double Scattering::qKev(double e1) const {
    return std::sqrt(std::pow(e1 - e0, 2) + 2 * e1 * e0 * halfAngleFactor);
}
double Scattering::pz(double e1) const {
    return (.5 * qKev(e1) -
            (e1 - e0) * std::sqrt(.25 + electronKev * electronKev / (2 * e1 * e0 * halfAngleFactor))) /
           (electronKev * alpha);
}
double Scattering::correction(double e1) const {
    const double p = pz(e1) * electronKev * alpha, q = qKev(e1), mass2 = electronKev * electronKev;
    const double electron = std::sqrt(mass2 + p * p);
    const double a = ((e1 - e0) * electron - e1 * e0 * halfAngleFactor) / q;
    const double d = (e1 - e0 + e0 * halfAngleFactor) * a / q;
    const double r = e1 * (electron - d), r2 = r - e1 * e0 * halfAngleFactor;
    const double delta = mass2 * (1 / r - 1 / r2);
    const double chi = r / r2 + r2 / r + 2 * delta + delta * delta;
    return 2 * e1 * q * electron / (mass2 * electronRadius * electronRadius * e0 * chi) *
           (1e-28 * electronKev * alpha);
}
double Scattering::energyAt(double p, double lo, double hi) const {
    for (int i = 0; i < 38; ++i) {
        double mid = (lo + hi) / 2;
        if (pz(mid) > p)
            lo = mid;
        else
            hi = mid;
    }
    return ((lo + hi) / 2 - e0) * 1000;
}

void Shell::prepare() {
    if (momentum.size() < 2 || momentum.size() != profile.size() || momentum.first() != 0)
        fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层动量网格无效。"));
    momentum.append(10000.);
    profile.append(0.);
    derivative.fill(0., profile.size());
    QVector<double> step, slope;
    for (qsizetype i = 1; i < momentum.size(); ++i) {
        auto h = momentum[i] - momentum[i - 1];
        if (!(h > 0))
            fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层动量网格须递增。"));
        step.append(h);
        slope.append((profile[i] - profile[i - 1]) / h);
    }
    // The positive half is mirrored at pz=0, where the derivative is zero.
    for (qsizetype i = 1; i < profile.size() - 1; ++i) {
        if (slope[i - 1] * slope[i] <= 0)
            continue;
        const double a = 2 * step[i] + step[i - 1], b = step[i] + 2 * step[i - 1];
        derivative[i] = (a + b) / (a / slope[i - 1] + b / slope[i]);
    }
}
double Shell::value(double pz) const {
    const double p = std::abs(pz);
    const auto b = std::upper_bound(momentum.cbegin(), momentum.cend(), p);
    if (b == momentum.cend())
        return 0.;
    const auto i = b - momentum.cbegin() - 1;
    const double h = momentum[i + 1] - momentum[i], t = (p - momentum[i]) / h;
    const double t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * profile[i] + (t3 - 2 * t2 + t) * h * derivative[i] +
           (-2 * t3 + 3 * t2) * profile[i + 1] + (t3 - t2) * h * derivative[i + 1];
}

QVector<Shell> readShells(const QString &table, const QString &composition) {
    QMap<QString, double> weights;
    for (const auto &item :
         composition.split(QRegularExpression("[,，;；\\s]+"), Qt::SkipEmptyParts)) {
        const auto parts = item.split(':');
        bool ok = true;
        double weight = parts.size() == 1 ? 1. : parts.value(1).toDouble(&ok);
        if (parts.size() > 2 || !ok || !std::isfinite(weight) || weight <= 0 || parts[0].isEmpty())
            fail(QCoreApplication::translate("ComptonProcessing", "组分格式示例 Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2。"));
        weights[parts[0]] += weight;
    }
    if (weights.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "请填写样品元素与原子计量数。"));
    QFile file(table);
    if (!file.open(QIODevice::ReadOnly))
        fail(QCoreApplication::translate("ComptonProcessing", "请选择可读取的 DABAX ComptonProfiles.dat。"));
    QTextStream stream(&file);
    const QRegularExpression space("\\s+");
    QVector<Shell> shells, element;
    QString symbol;
    QStringList shellColumns;
    QVector<double> occupations;
    auto commit = [&] {
        if (!weights.contains(symbol))
            return;
        if (element.isEmpty())
            fail(QCoreApplication::translate("ComptonProcessing", "HF 表缺少 %1 的壳层数据。").arg(symbol));
        const auto standard = standardShellColumns().value(symbol);
        bool standardOrder = standard.size() == element.size();
        for (qsizetype i = 0; standardOrder && i < standard.size(); ++i)
            standardOrder = standard[i].section(':', 1).toDouble() == occupations[i];
        static const QRegularExpression edgeName("^(?:K|[LMNOPQ][1-7]{1,2})$");
        for (qsizetype i = 0; i < element.size(); ++i) {
            auto &shell = element[i];
            shell.name = symbol + ':' + QString::number(i + 1);
            const auto label = shellColumns.value(i).toUpper().remove(',');
            if (edgeName.match(label).hasMatch())
                shell.edge = label;
            else if (standardOrder && label == "SHELL_" + QString::number(i + 1))
                shell.edge = standard[i].section(':', 0, 0);
            shell.prepare();
            shells.append(std::move(shell));
        }
        weights.remove(symbol);
    };
    while (!stream.atEnd()) {
        auto line = stream.readLine().trimmed();
        if (line.isEmpty())
            continue;
        auto fields = line.split(space, Qt::SkipEmptyParts);
        const auto tag = fields.first();
        if (tag == "#S") {
            commit();
            element.clear();
            shellColumns.clear();
            occupations.clear();
            symbol = fields.last();
        } else if (weights.contains(symbol)) {
            if (tag == "#UOCCUP") {
                element.resize(fields.size() - 1);
                occupations.resize(element.size());
                for (qsizetype i = 0; i < element.size(); ++i) {
                    bool ok;
                    const double n = fields[i + 1].toDouble(&ok);
                    if (!ok || !std::isfinite(n) || n < 0)
                        fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层占据数无效。"));
                    occupations[i] = n;
                    element[i].electrons = n * weights[symbol];
                }
            } else if (tag == "#UBIND") {
                if (fields.size() != element.size() + 1)
                    fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层结合能列数无效。"));
                for (qsizetype i = 0; i < element.size(); ++i) {
                    bool ok;
                    element[i].binding = fields[i + 1].toDouble(&ok);
                    if (!ok || !std::isfinite(element[i].binding) || element[i].binding < 0)
                        fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层结合能无效。"));
                }
            } else if (tag == "#L") {
                shellColumns = fields.mid(3);
            } else if (!tag.startsWith('#')) {
                if (fields.size() != element.size() + 2)
                    fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层强度列数无效。"));
                bool pOk;
                double p = fields[0].toDouble(&pOk);
                if (!pOk || !std::isfinite(p))
                    fail(QCoreApplication::translate("ComptonProcessing", "HF 动量数据无效。"));
                for (qsizetype i = 0; i < element.size(); ++i) {
                    bool ok;
                    double v = fields[i + 2].toDouble(&ok);
                    if (!ok || !std::isfinite(v) || v < 0)
                        fail(QCoreApplication::translate("ComptonProcessing", "HF 壳层强度无效。"));
                    element[i].momentum.append(p);
                    element[i].profile.append(v);
                }
            }
        }
    }
    commit();
    if (!weights.isEmpty())
        fail(QCoreApplication::translate("ComptonProcessing", "HF 表缺少元素 %1。").arg(weights.keys().join(", ")));
    return shells;
}

HfProfiles hfProfiles(const Scattering &scattering, const QVector<Shell> &shells, double cutoff,
                     const std::atomic_bool &stop, QVector<double> *shellScales) {
    const double e0 = scattering.e0;
    double hi = e0 * 4;
    while (scattering.pz(hi) >= -100 && hi < e0 * 32)
        hi *= 2;
    if (!(scattering.pz(hi) < -100))
        fail(QCoreApplication::translate("ComptonProcessing", "分析器几何超出 HF 动量反算范围。"));
    // Use the reference program's 0.01 a.u. integration grid and shell f-sum convention.
    QVector<double> eGrid, pGrid, qGrid;
    const int first = std::min(9999, int(std::floor(scattering.pz(e0) * 100)));
    for (int index = first; index >= -10000; --index) {
        if (index % 256 == 0)
            cancel(stop);
        const double p = index / 100., loss = scattering.energyAt(p, e0, hi);
        eGrid.append(loss);
        pGrid.append(p);
        qGrid.append(scattering.qKev(e0 + loss / 1000.) / (electronKev * alpha));
    }
    QVector<double> total(eGrid.size(), 0.), core(eGrid.size(), 0.);
    for (const auto &shell : shells) {
        cancel(stop);
        QVector<double> values(eGrid.size(), 0.);
        double integral = 0;
        for (qsizetype i = 0; i < eGrid.size(); ++i) {
            if (eGrid[i] >= shell.binding)
                values[i] = shell.value(pGrid[i]);
            if (i)
                integral += (values[i - 1] * eGrid[i - 1] + values[i] * eGrid[i]) *
                            (eGrid[i] - eGrid[i - 1]) / (2 * hartreeEv * hartreeEv);
        }
        if (shellScales)
            shellScales->append(integral > 0. ? shell.electrons / (2 * hartreeEv * integral) : 0.);
        if (!(integral > 0))
            continue;
        for (qsizetype i = 0; i < values.size(); ++i) {
            double v = values[i] * shell.electrons * qGrid[i] * qGrid[i] / (2 * hartreeEv * integral);
            total[i] += v;
            if (shell.binding >= cutoff)
                core[i] += v;
        }
    }
    return {std::move(eGrid), std::move(total), std::move(core)};
}

} // namespace ComptonProfile

QString effectiveHfTable(const QString &path) {
    const auto selected = path.trimmed();
    return selected.isEmpty() ? QStringLiteral(":/dabax/ComptonProfiles.dat") : selected;
}

DabaxResponse dabaxResponse(const QString &composition, SpectrumGeometry geometry, const QVector<double> &lossEv) {
    using namespace ComptonProfile;
    const Scattering scattering(geometry);
    const auto shells = readShells(effectiveHfTable({}), composition);
    const std::atomic_bool stop{false};
    QVector<double> scales;
    const auto normalization = hfProfiles(scattering, shells, 0., stop, &scales);
    DabaxResponse response;
    QVector<double> pz;
    for (double loss : lossEv) {
        if (!std::isfinite(loss) || loss < 0. || loss > normalization.energy.last())
            fail(QCoreApplication::translate("ComptonProcessing", "能损超出 DABAX 轮廓范围。"));
        const double e1 = scattering.e0 + loss / 1000.;
        pz.append(scattering.pz(e1));
        response.momentumAu.append(scattering.qKev(e1) / (electronKev * alpha));
    }
    for (qsizetype shellIndex = 0; shellIndex < shells.size(); ++shellIndex) {
        const auto &shell = shells[shellIndex];
        DabaxShellSpectrum spectrum{shell.name, {shell.binding, shell.edge}, {}};
        spectrum.structureFactor.reserve(lossEv.size());
        for (qsizetype i = 0; i < lossEv.size(); ++i) {
            const double q = response.momentumAu[i];
            spectrum.structureFactor.append(lossEv[i] >= shell.binding ? shell.value(pz[i]) * q * q * scales[shellIndex] : 0.);
        }
        response.shells.append(std::move(spectrum));
    }
    return response;
}
