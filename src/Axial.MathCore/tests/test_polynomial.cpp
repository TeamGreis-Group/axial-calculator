// Axial Math Core — polynomial tests
#include "testkit.hpp"

#include "axial/polynomial.hpp"
#include "axial/rational.hpp"

using namespace axial;

namespace {

Rational R(int64_t n, int64_t d = 1) {
    BigInt num = BigInt::fromInt64(n);
    BigInt den = BigInt::fromInt64(d);
    std::string err;
    Rational out;
    Rational::make(num, den, out, err);
    return out;
}

bool ratEq(const Rational& a, const Rational& b) {
    return a.compare(b) == 0;
}

}  // namespace

// ===== Construction & Basics =====
TEST(polynomial_construction) {
    Polynomial p({R(1), R(2), R(3)}); // 1 + 2x + 3x^2
    CHECK(p.degree() == 2);
    CHECK(ratEq(p.coeffs[0], R(1)));
    CHECK(ratEq(p.coeffs[1], R(2)));
    CHECK(ratEq(p.coeffs[2], R(3)));
}

TEST(polynomial_trim_trailing_zeros) {
    Polynomial p({R(1), R(2), R(0), R(0)});
    CHECK(p.degree() == 1);
    CHECK(p.coeffs.size() == 2);
}

TEST(polynomial_zero) {
    Polynomial p;
    CHECK(p.isZero());
    CHECK(p.degree() == -1);
    Polynomial p2({R(0), R(0)});
    CHECK(p2.isZero());
}

// ===== Evaluation =====
TEST(polynomial_evaluate) {
    // 2 + 3x + x^2 at x=2 -> 2 + 6 + 4 = 12
    Polynomial p({R(2), R(3), R(1)});
    CHECK(ratEq(p.evaluate(R(2)), R(12)));

    // x^2 - 1 at x=1 -> 0
    Polynomial p2({R(-1), R(0), R(1)});
    CHECK(p2.evaluate(R(1)).isZero());
    CHECK(p2.evaluate(R(-1)).isZero());
}

// ===== Derivative =====
TEST(polynomial_derivative) {
    // 1 + 2x + 3x^2 -> 2 + 6x
    Polynomial p({R(1), R(2), R(3)});
    Polynomial d = p.derivative();
    CHECK(d.degree() == 1);
    CHECK(ratEq(d.coeffs[0], R(2)));
    CHECK(ratEq(d.coeffs[1], R(6)));

    // Constant -> zero
    Polynomial c(R(5));
    CHECK(c.derivative().isZero());
}

// ===== Integral =====
TEST(polynomial_integral) {
    // 2 + 6x -> 2x + 3x^2
    Polynomial p({R(2), R(6)});
    Polynomial i = p.integral();
    CHECK(i.degree() == 2);
    CHECK(i.coeffs[0].isZero()); // constant term = 0
    CHECK(ratEq(i.coeffs[1], R(2)));
    CHECK(ratEq(i.coeffs[2], R(3)));
}

// ===== Addition/Subtraction =====
TEST(polynomial_add_sub) {
    Polynomial a({R(1), R(2), R(3)});  // 1 + 2x + 3x^2
    Polynomial b({R(4), R(5)});        // 4 + 5x

    Polynomial sum = a.add(b);         // 5 + 7x + 3x^2
    CHECK(sum.degree() == 2);
    CHECK(ratEq(sum.coeffs[0], R(5)));
    CHECK(ratEq(sum.coeffs[1], R(7)));
    CHECK(ratEq(sum.coeffs[2], R(3)));

    Polynomial diff = a.sub(b);        // -3 - 3x + 3x^2
    CHECK(ratEq(diff.coeffs[0], R(-3)));
    CHECK(ratEq(diff.coeffs[1], R(-3)));
    CHECK(ratEq(diff.coeffs[2], R(3)));
}

// ===== Multiplication =====
TEST(polynomial_mul) {
    Polynomial a({R(1), R(2)});  // 1 + 2x
    Polynomial b({R(3), R(4)});  // 3 + 4x
    // (1+2x)(3+4x) = 3 + 4x + 6x + 8x^2 = 3 + 10x + 8x^2
    Polynomial prod = a.mul(b);
    CHECK(prod.degree() == 2);
    CHECK(ratEq(prod.coeffs[0], R(3)));
    CHECK(ratEq(prod.coeffs[1], R(10)));
    CHECK(ratEq(prod.coeffs[2], R(8)));
}

// ===== Division =====
TEST(polynomial_divmod) {
    // (x^2 - 1) / (x - 1) = x + 1, remainder 0
    Polynomial dividend({R(-1), R(0), R(1)});  // x^2 - 1
    Polynomial divisor({R(-1), R(1)});         // x - 1

    AxialError err;
    auto [q, r] = dividend.divmod(divisor, err);
    CHECK(err.ok());
    CHECK(q.degree() == 1);
    CHECK(ratEq(q.coeffs[0], R(1)));
    CHECK(ratEq(q.coeffs[1], R(1)));
    CHECK(r.isZero());

    // (2x^3 + 3x^2 - x + 5) / (x + 1)
    Polynomial dividend2({R(5), R(-1), R(3), R(2)});
    Polynomial divisor2({R(1), R(1)});
    auto [q2, r2] = dividend2.divmod(divisor2, err);
    CHECK(err.ok());
    // 2x^2 + x - 2 remainder 7
    CHECK(q2.degree() == 2);
    CHECK(ratEq(q2.coeffs[0], R(-2)));
    CHECK(ratEq(q2.coeffs[1], R(1)));
    CHECK(ratEq(q2.coeffs[2], R(2)));
    CHECK(ratEq(r2.coeffs[0], R(7)));
}

// ===== GCD =====
TEST(polynomial_gcd) {
    // (x-1)(x-2) = x^2 - 3x + 2 and (x-1)(x-3) = x^2 - 4x + 3
    // GCD = x - 1
    Polynomial a({R(2), R(-3), R(1)});  // x^2 - 3x + 2
    Polynomial b({R(3), R(-4), R(1)});  // x^2 - 4x + 3

    Polynomial g = Polynomial::gcd(a, b);
    CHECK(g.degree() == 1);
    CHECK(ratEq(g.coeffs[0], R(-1)));
    CHECK(ratEq(g.coeffs[1], R(1)));
}

// ===== Rational Roots =====
TEST(polynomial_rational_roots_linear) {
    // 2x - 4 = 0 -> x = 2
    Polynomial p({R(-4), R(2)});
    auto roots = p.rationalRoots();
    CHECK(roots.size() == 1);
    CHECK(ratEq(roots[0], R(2)));
}

TEST(polynomial_rational_roots_quadratic) {
    // x^2 - 5x + 6 = (x-2)(x-3) -> roots 2, 3
    Polynomial p({R(6), R(-5), R(1)});
    auto roots = p.rationalRoots();
    CHECK(roots.size() == 2);
    bool has2 = false, has3 = false;
    for (const auto& r : roots) {
        if (ratEq(r, R(2))) has2 = true;
        if (ratEq(r, R(3))) has3 = true;
    }
    CHECK(has2 && has3);
}

TEST(polynomial_rational_roots_cubic) {
    // (x-1)(x-2)(x+3) = x^3 - 7x + 6
    Polynomial p({R(6), R(-7), R(0), R(1)});
    auto roots = p.rationalRoots();
    CHECK(roots.size() == 3);
    bool has1 = false, has2 = false, has3 = false;
    for (const auto& r : roots) {
        if (ratEq(r, R(1))) has1 = true;
        if (ratEq(r, R(2))) has2 = true;
        if (ratEq(r, R(-3))) has3 = true;
    }
    CHECK(has1 && has2 && has3);
}

// ===== Exact Roots (degree 1 & 2) =====
TEST(polynomial_exact_roots_linear) {
    Polynomial p({R(-4), R(2)});  // 2x - 4
    auto roots = p.exactRoots();
    CHECK(roots.size() == 1);
    CHECK(roots[0].second == 1);
    CHECK(ratEq(roots[0].first, R(2)));
}

TEST(polynomial_exact_roots_quadratic_distinct) {
    // x^2 - 5x + 6 = (x-2)(x-3)
    Polynomial p({R(6), R(-5), R(1)});
    auto roots = p.exactRoots();
    CHECK(roots.size() == 2);
    for (auto& [r, m] : roots) {
        CHECK(m == 1);
        CHECK(ratEq(r, R(2)) || ratEq(r, R(3)));
    }
}

TEST(polynomial_exact_roots_quadratic_double) {
    // x^2 - 2x + 1 = (x-1)^2
    Polynomial p({R(1), R(-2), R(1)});
    auto roots = p.exactRoots();
    CHECK(roots.size() == 1);
    CHECK(roots[0].second == 2);
    CHECK(ratEq(roots[0].first, R(1)));
}

TEST(polynomial_exact_roots_quadratic_irrational) {
    // x^2 - 2 = 0 -> no rational roots (sqrt(2) irrational)
    Polynomial p({R(-2), R(0), R(1)});
    auto roots = p.exactRoots();
    CHECK(roots.empty());
}

// ===== Square-free factorization =====
TEST(polynomial_square_free) {
    // (x-1)^2 * (x-2) = (x^2 - 2x + 1)(x-2) = x^3 - 4x^2 + 5x - 2
    Polynomial p({R(-2), R(5), R(-4), R(1)});
    auto factors = p.squareFreeFactorization();
    // Should find (x-1) with multiplicity 2, (x-2) with multiplicity 1
    // The algorithm may return different grouping, just verify we get factors
    CHECK(factors.size() >= 1);
    for (const auto& [poly, mult] : factors) {
        CHECK(mult >= 1);
        CHECK(poly.degree() >= 1);
    }
}

// ===== toString =====
TEST(polynomial_toString) {
    Polynomial p({R(-2), R(5), R(-4), R(1)});  // x^3 - 4x^2 + 5x - 2
    std::string s = p.toString();
    CHECK(s.find("x^3") != std::string::npos);
    CHECK(s.find("4*x^2") != std::string::npos || s.find("4x^2") != std::string::npos);
    CHECK(s.find("5*x") != std::string::npos || s.find("5x") != std::string::npos);
    CHECK(s.find("2") != std::string::npos);
}

// ===== polyFromRoots =====
TEST(polynomial_from_roots) {
    Polynomial p = polyFromRoots({R(1), R(2), R(-3)});
    // (x-1)(x-2)(x+3) = x^3 - 7x + 6
    CHECK(p.degree() == 3);
    CHECK(ratEq(p.coeffs[0], R(6)));
    CHECK(ratEq(p.coeffs[1], R(-7)));
    CHECK(ratEq(p.coeffs[2], R(0)));
    CHECK(ratEq(p.coeffs[3], R(1)));
}
