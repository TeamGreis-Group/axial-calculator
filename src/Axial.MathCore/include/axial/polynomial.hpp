// Axial Math Core — exact polynomial arithmetic (rational coefficients)
#pragma once

#include <string>
#include <vector>

#include "axial/rational.hpp"
#include "axial/errors.hpp"

namespace axial {

// Polynomial with rational coefficients: p(x) = c0 + c1*x + c2*x^2 + ...
struct Polynomial {
    std::vector<Rational> coeffs;  // coeffs[i] = coefficient of x^i

    Polynomial() = default;
    explicit Polynomial(const std::vector<Rational>& c) : coeffs(trim(c)) {}
    explicit Polynomial(const Rational& c) : coeffs(trim({c})) {}

    static std::vector<Rational> trim(const std::vector<Rational>& c) {
        size_t i = c.size();
        while (i > 0 && c[i - 1].isZero()) --i;
        return std::vector<Rational>(c.begin(), c.begin() + i);
    }

    int degree() const { return (int)coeffs.size() - 1; }
    bool isZero() const { return coeffs.empty(); }
    bool isConstant() const { return degree() <= 0; }
    const Rational& leading() const { return coeffs.empty() ? Rational::zero() : coeffs.back(); }
    const Rational& constant() const { return coeffs.empty() ? Rational::zero() : coeffs[0]; }

    // Evaluation at a point (exact rational)
    Rational evaluate(const Rational& x) const;

    // Derivative
    Polynomial derivative() const;

    // Integral (antiderivative with constant term = 0)
    Polynomial integral() const;

    // Polynomial arithmetic
    Polynomial add(const Polynomial& other) const;
    Polynomial sub(const Polynomial& other) const;
    Polynomial mul(const Polynomial& other) const;

    // Division: this = q * divisor + r, returns (quotient, remainder)
    // Both exact rational arithmetic
    std::pair<Polynomial, Polynomial> divmod(const Polynomial& divisor, AxialError& err) const;

    // GCD of polynomials (Euclidean algorithm, exact)
    static Polynomial gcd(Polynomial a, Polynomial b);

    // Normalize: make leading coefficient 1 (monic)
    Polynomial monic() const;

    // Square-free factorization
    std::vector<std::pair<Polynomial, int>> squareFreeFactorization() const;

    // Rational root theorem: find all rational roots
    std::vector<Rational> rationalRoots() const;

    // Exact roots for degree <= 2
    std::vector<std::pair<Rational, int>> exactRoots() const; // (root, multiplicity)

    // All roots (exact for rational, approximate for others)
    struct RootInfo {
        Rational exact;           // exact if rational
        double approxReal;        // approximate real part
        double approxImag;        // approximate imag part (0 for real)
        bool isExactRational;
        int multiplicity;
    };
    std::vector<RootInfo> allRoots() const;

    std::string toString(const std::string& var = "x") const;
};

// Companion functions
Polynomial polyFromCoeffs(const std::vector<Rational>& c);
Polynomial polyFromRoots(const std::vector<Rational>& roots); // (x - r1)(x - r2)...

// Discriminant for quadratic: b^2 - 4ac
Rational discriminant(const Rational& a, const Rational& b, const Rational& c);

}  // namespace axial
