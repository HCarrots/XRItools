#pragma once
#include <Eigen/Core>

namespace SpectrumFit {
inline Eigen::MatrixXd polynomialBasis(const double *energy, qsizetype count, int order, double center, double scale) {
    Eigen::MatrixXd basis(count, order + 1);
    basis.col(0).setOnes();
    const Eigen::ArrayXd x = (Eigen::Map<const Eigen::ArrayXd>(energy, count) - center) / scale;
    for (int degree = 1; degree <= order; ++degree)
        basis.col(degree) = basis.col(degree - 1).array() * x;
    return basis;
}
inline double polynomialValue(const Eigen::VectorXd &coefficients, double x) {
    double value = 0.;
    for (auto degree = coefficients.size(); degree > 0; --degree)
        value = value * x + coefficients[degree - 1];
    return value;
}
} // namespace SpectrumFit
