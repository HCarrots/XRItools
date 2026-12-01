#include "ImagingIO.h"
#include "Compute.h"
#include <Eigen/Eigenvalues>
#include <algorithm>
#include <cmath>
using namespace ImageUtil;
namespace {
struct Resolved {
    ImageMatrix matrix, basis, target;
    Eigen::VectorXd spectrum;
    double lipschitz;
    bool reduced;
    QVector<std::array<int, 3>> pairs;
    Resolved(const ImageMatrix &h, const ImageMatrix &b) {
        // Weighted data have a distinct symmetric Hessian at each YZ position.
        if (b.rows() > 1 && h.rows() == b.rows() * (b.rows() + 1) / 2 && h.cols() == b.cols()) {
            if (!h.allFinite() || !b.allFinite())
                fail("Nonfinite weighted normal equations");
            ImageMatrix sums = ImageMatrix::Zero(b.rows(), b.cols());
            for (int i = 0, k = 0; i < b.rows(); ++i)
                for (int j = i; j < b.rows(); ++j, ++k) {
                    if (h.row(k).isZero(0.))
                        continue;
                    pairs.append({i, j, k});
                    sums.row(i) += h.row(k).cwiseAbs();
                    if (i != j)
                        sums.row(j) += h.row(k).cwiseAbs();
                }
            lipschitz = sums.maxCoeff(); // row-sum upper bound on every block's spectral radius
            if (!(lipschitz > 0.))
                fail("Zero weighted response operator");
            reduced = false;
            matrix = h / lipschitz;
            target = b / lipschitz;
            return;
        }
        if (h.rows() != h.cols() || h.rows() != b.rows() || !h.allFinite() || !b.allFinite())
            fail("Invalid finite NNLS sufficient statistics");
        Eigen::SelfAdjointEigenSolver<ImageMatrix> eigen(h);
        if (eigen.info() != Eigen::Success)
            fail("Gram eigensolver failed");
        lipschitz = eigen.eigenvalues().maxCoeff();
        if (!(lipschitz > 0))
            fail("Zero response operator");
        int count = 0;
        for (auto v : eigen.eigenvalues())
            if (v > lipschitz * 1e-14)
                ++count;
        basis.resize(h.rows(), count);
        spectrum.resize(count);
        int k = 0;
        for (int i = 0; i < h.rows(); ++i)
            if (eigen.eigenvalues()[i] > lipschitz * 1e-14) {
                basis.col(k) = eigen.eigenvectors().col(i);
                spectrum[k++] = eigen.eigenvalues()[i] / lipschitz;
            }
        matrix.noalias() = basis * spectrum.asDiagonal() * basis.transpose();
        target.noalias() = basis * (basis.transpose() * b);
        target /= lipschitz;
        reduced = count * 2 < h.rows();
    }
    void product(ImageMatrix &out, const ImageMatrix &value, ImageMatrix &small) const {
        if (!pairs.isEmpty()) {
            const auto cols = value.cols();
            const auto blocks = (cols + 63) / 64;
            // Row-pair additions retain their original order within every disjoint set of sites.
            Compute::forBlocks(blocks, [&](qsizetype block) {
                const auto start = Eigen::Index(block) * 64;
                const auto width = std::min<Eigen::Index>(64, cols - start);
                auto dest = out.middleCols(start, width);
                dest.setZero();
                for (const auto &[i, j, k] : pairs) {
                    const auto coefficients = matrix.row(k).segment(start, width).array();
                    dest.row(i).array() += coefficients * value.row(j).segment(start, width).array();
                    if (i != j)
                        dest.row(j).array() += coefficients * value.row(i).segment(start, width).array();
                }
            });
        } else if (reduced) {
            small.noalias() = basis.transpose() * value;
            small.array().colwise() *= spectrum.array();
            out.noalias() = basis * small;
        } else
            out.noalias() = matrix * value;
    }
};
} // namespace
ImageMatrix Imaging::nnls(const ImageMatrix &h, const ImageMatrix &b, int maxIterations, double tolerance,
                          const std::atomic_bool &stop, ImagingSolverInfo *info, const ImageMatrix &initial) {
    if (maxIterations < 1 || !std::isfinite(tolerance) || tolerance <= 0)
        fail("Invalid NNLS stopping parameters");
    Resolved terms(h, b);
    ImageMatrix current = initial.size() ? initial : ImageMatrix::Zero(b.rows(), b.cols());
    if (current.rows() != b.rows() || current.cols() != b.cols() || !current.allFinite() ||
        current.minCoeff() < 0)
        fail("Invalid initial NNLS density");
    ImageMatrix extrapolated = current;
    ImageMatrix product(b.rows(), b.cols()), small;
    double acceleration = 1;
    *info = {};
    double targetNorm = terms.target.norm();
    for (int iteration = 1; iteration <= maxIterations; ++iteration) {
        if (iteration % 20 == 1)
            cancel(stop);
        terms.product(product, extrapolated, small);
        ImageMatrix updated = (extrapolated - product + terms.target).cwiseMax(0.);
        info->iterations = iteration;
        if (iteration % 20 == 0 || iteration == 1 || iteration == maxIterations) {
            terms.product(product, updated, small);
            ImageMatrix g = product - terms.target;
            ImageMatrix projected = updated - (updated - g).cwiseMax(0.);
            info->kkt = projected.norm() / std::max({updated.norm(), targetNorm, 1e-15});
            if (info->kkt < tolerance) {
                current = updated;
                info->converged = true;
                break;
            }
        }
        double next = (1 + std::sqrt(1 + 4 * acceleration * acceleration)) / 2;
        ImageMatrix nextExtrapolated = updated + ((acceleration - 1) / next) * (updated - current);
        if (((extrapolated - updated).array() * (updated - current).array()).sum() > 0) {
            next = 1;
            nextExtrapolated = updated;
        }
        current = std::move(updated);
        extrapolated = std::move(nextExtrapolated);
        acceleration = next;
    }
    return current;
}
std::array<ImageMatrix, 3> Imaging::gradient(const ImageMatrix &rho, int ny, int nz,
                                             const std::array<double, 3> &spacing) {
    if (rho.cols() != ny * nz)
        fail("Volume shape does not match gradient axes");
    std::array<ImageMatrix, 3> g;
    for (auto &m : g)
        m = ImageMatrix::Zero(rho.rows(), rho.cols());
    Compute::forBlocks((rho.rows() + 7) / 8, [&](qsizetype block) {
        const Eigen::Index last = std::min<Eigen::Index>(rho.rows(), block * 8 + 8);
        for (Eigen::Index x = block * 8; x < last; ++x)
            for (int y = 0; y < ny; ++y)
                for (int z = 0; z < nz; ++z) {
                    const int c = y * nz + z;
                    if (x + 1 < rho.rows())
                        g[0](x, c) = (rho(x + 1, c) - rho(x, c)) / spacing[0];
                    if (y + 1 < ny)
                        g[1](x, c) = (rho(x, c + nz) - rho(x, c)) / spacing[1];
                    if (z + 1 < nz)
                        g[2](x, c) = (rho(x, c + 1) - rho(x, c)) / spacing[2];
                }
    });
    return g;
}
ImageMatrix Imaging::adjoint(const std::array<ImageMatrix, 3> &g, int ny, int nz,
                             const std::array<double, 3> &spacing) {
    ImageMatrix out = ImageMatrix::Zero(g[0].rows(), g[0].cols());
    Compute::forBlocks((out.rows() + 7) / 8, [&](qsizetype block) {
        const Eigen::Index first = block * 8, last = std::min<Eigen::Index>(out.rows(), first + 8);
        // The preceding slab's X contribution arrived first in the original scatter.
        // Gather only that boundary, then scatter inside this slab in the old order.
        if (first > 0)
            for (int c = 0; c < ny * nz; ++c)
                out(first, c) += g[0](first - 1, c) / spacing[0];
        for (Eigen::Index x = first; x < last; ++x)
            for (int y = 0; y < ny; ++y)
                for (int z = 0; z < nz; ++z) {
                    const int c = y * nz + z;
                    if (x + 1 < out.rows()) {
                        const double value = g[0](x, c) / spacing[0];
                        out(x, c) -= value;
                        if (x + 1 < last)
                            out(x + 1, c) += value;
                    }
                    if (y + 1 < ny) {
                        const double value = g[1](x, c) / spacing[1];
                        out(x, c) -= value;
                        out(x, c + nz) += value;
                    }
                    if (z + 1 < nz) {
                        const double value = g[2](x, c) / spacing[2];
                        out(x, c) -= value;
                        out(x, c + 1) += value;
                    }
                }
    });
    return out;
}
ImageMatrix Imaging::tv(const ImageMatrix &h, const ImageMatrix &b, int ny, int nz,
                        const std::array<double, 3> &spacing, double lambda, int maxIterations,
                        double tolerance, const ImageMatrix &initial, const std::atomic_bool &stop,
                        ImagingSolverInfo *info, Progress progress) {
    if (lambda < 0 || !std::isfinite(lambda) || maxIterations < 1 || tolerance <= 0 || b.cols() != ny * nz)
        fail("Invalid TV parameters");
    for (auto step : spacing)
        if (!std::isfinite(step) || step <= 0)
            fail("TV requires positive physical spacing");
    Resolved terms(h, b);
    double lam = lambda / terms.lipschitz, norm = 0;
    int dims[] = {int(b.rows()), ny, nz};
    for (int axis = 0; axis < 3; ++axis)
        if (dims[axis] > 1)
            norm += 4 / (spacing[axis] * spacing[axis]);
    double tau = .9, sigma = norm > 0 ? .45 / norm : 1;
    ImageMatrix rho = initial;
    if (rho.rows() != b.rows() || rho.cols() != b.cols() || !rho.allFinite() || rho.minCoeff() < 0)
        fail("Invalid initial TV density");
    std::array<ImageMatrix, 3> dual;
    for (auto &m : dual)
        m = ImageMatrix::Zero(b.rows(), b.cols());
    ImageMatrix product(b.rows(), b.cols()), small;
    *info = {};
    for (int iteration = 1; iteration <= maxIterations; ++iteration) {
        if (iteration % 20 == 1)
            cancel(stop);
        terms.product(product, rho, small);
        ImageMatrix next =
            (rho - tau * (product - terms.target + adjoint(dual, ny, nz, spacing))).cwiseMax(0.);
        auto g = gradient(2 * next - rho, ny, nz, spacing);
        std::array<ImageMatrix, 3> newDual;
        for (int a = 0; a < 3; ++a)
            newDual[a] = dual[a] + sigma * g[a];
        if (lam == 0) {
            for (auto &m : newDual)
                m.setZero();
        } else
            for (Eigen::Index i = 0; i < rho.size(); ++i) {
                double length = std::sqrt(newDual[0].data()[i] * newDual[0].data()[i] +
                                          newDual[1].data()[i] * newDual[1].data()[i] +
                                          newDual[2].data()[i] * newDual[2].data()[i]),
                       scale = std::max(1., length / lam);
                for (auto &m : newDual)
                    m.data()[i] /= scale;
            }
        info->primal = (next - rho).norm() / std::max(next.norm(), 1e-15);
        double delta = 0, size = 0;
        for (int a = 0; a < 3; ++a) {
            delta += (newDual[a] - dual[a]).squaredNorm();
            size += newDual[a].squaredNorm();
        }
        info->dual = std::sqrt(delta) / std::max(std::sqrt(size), 1e-15);
        rho = std::move(next);
        dual = std::move(newDual);
        info->iterations = iteration;
        if (progress && iteration % 1000 == 0)
            progress(QString("TV %1 · primal=%2 · dual=%3")
                         .arg(iteration)
                         .arg(info->primal, 0, 'g', 5)
                         .arg(info->dual, 0, 'g', 5),
                     75 + iteration * 20 / maxIterations);
        if (iteration > 10 && std::max(info->primal, info->dual) < tolerance) {
            info->converged = true;
            break;
        }
    }
    return rho;
}
