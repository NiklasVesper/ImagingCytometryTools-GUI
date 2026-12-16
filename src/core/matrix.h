#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace ict {

// Minimal dense row-major matrix used for spillover compensation and
// small linear algebra. Kept dependency-free so the core builds anywhere.
class Matrix {
public:
    Matrix() = default;
    Matrix(std::size_t rows, std::size_t cols, double value = 0.0)
        : rows_(rows), cols_(cols), data_(rows * cols, value) {}

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }

    double& operator()(std::size_t r, std::size_t c) { return data_[r * cols_ + c]; }
    double  operator()(std::size_t r, std::size_t c) const { return data_[r * cols_ + c]; }

    double* data() { return data_.data(); }
    const double* data() const { return data_.data(); }

    // out = A * x  (A: m x n, x: n, out: m)
    static std::vector<double> multiply(const Matrix& A, const std::vector<double>& x) {
        if (A.cols() != x.size())
            throw std::invalid_argument("Matrix::multiply dimension mismatch");
        std::vector<double> out(A.rows(), 0.0);
        for (std::size_t i = 0; i < A.rows(); ++i)
            for (std::size_t j = 0; j < A.cols(); ++j)
                out[i] += A(i, j) * x[j];
        return out;
    }

    // out = A * B
    static Matrix multiply(const Matrix& A, const Matrix& B) {
        if (A.cols() != B.rows())
            throw std::invalid_argument("Matrix::multiply dimension mismatch");
        Matrix out(A.rows(), B.cols(), 0.0);
        for (std::size_t i = 0; i < A.rows(); ++i)
            for (std::size_t k = 0; k < A.cols(); ++k) {
                const double a = A(i, k);
                if (a == 0.0) continue;
                for (std::size_t j = 0; j < B.cols(); ++j)
                    out(i, j) += a * B(k, j);
            }
        return out;
    }

    // Gauss-Jordan inverse (square matrices only).
    static Matrix inverse(const Matrix& A) {
        const std::size_t n = A.rows();
        if (A.cols() != n) throw std::invalid_argument("inverse of non-square matrix");
        Matrix m(n, 2 * n, 0.0);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) m(i, j) = A(i, j);
            m(i, n + i) = 1.0;
        }
        for (std::size_t col = 0; col < n; ++col) {
            std::size_t pivot = col;
            for (std::size_t r = col + 1; r < n; ++r)
                if (std::abs(m(r, col)) > std::abs(m(pivot, col))) pivot = r;
            if (m(pivot, col) == 0.0) throw std::invalid_argument("singular matrix");
            if (pivot != col)
                for (std::size_t j = 0; j < 2 * n; ++j) std::swap(m(col, j), m(pivot, j));
            const double d = m(col, col);
            for (std::size_t j = 0; j < 2 * n; ++j) m(col, j) /= d;
            for (std::size_t r = 0; r < n; ++r) {
                if (r == col) continue;
                const double f = m(r, col);
                for (std::size_t j = 0; j < 2 * n; ++j) m(r, j) -= f * m(col, j);
            }
        }
        Matrix inv(n, n);
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) inv(i, j) = m(i, n + j);
        return inv;
    }

private:
    std::size_t rows_ = 0, cols_ = 0;
    std::vector<double> data_;
};

using Vector = std::vector<double>;

} // namespace ict
