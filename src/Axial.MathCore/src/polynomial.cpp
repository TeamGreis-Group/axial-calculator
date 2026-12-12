// Axial Math Core — exact polynomial arithmetic (rational coefficients)
#include "axial/polynomial.hpp"

#include <algorithm>
#include <cmath>

namespace axial {

namespace {

// Helper: create Rational from int64
static Rational R(int64_t n, int64_t d = 1) {
    BigInt num = BigInt::fromInt64(n);
    BigInt den = BigInt::fromInt64(d);
    std::string err;
    Rational out;
    if (!Rational::make(num, den, out, err)) return Rational::zero();
    return out;
}

}  // namespace

// ============================================================
// EVALUATION
// ============================================================
Rational Polynomial::evaluate(const Rational& x) const {
    if (coeffs.empty()) return Rational::zero();
    // Horner's method
    Rational result = coeffs.back();
    for (int i = (int)coeffs.size() - 2; i >= 0; --i) {
        result = result.mul(x).add(coeffs[i]);
    }
    return result;
}

// ============================================================
// DERIVATIVE / INTEGRAL
// ============================================================
Polynomial Polynomial::derivative() const {
    if (degree() <= 0) return Polynomial::zero();
    std::vector<Rational> d;
    d.reserve(coeffs.size() - 1);
    for (size_t i = 1; i < coeffs.size(); ++i) {
        Rational term = coeffs[i];
        // Multiply by i
        BigInt mult = BigInt::fromInt64((int64_t)i);
        std::string err;
        Rational r;
        if (!Rational::make(term.num().mul(mult), term.den(), r, err)) {
            r = term; // fallback
        }
        d.push_back(r);
    }
    return Polynomial(d);
}

Polynomial Polynomial::integral() const {
    std::vector<Rational> d;
    d.push_back(Rational::zero()); // constant term = 0
    d.reserve(coeffs.size() + 1);
    for (size_t i = 0; i < coeffs.size(); ++i) {
        // Divide by (i+1)
        BigInt den = BigInt::fromInt64((int64_t)(i + 1));
        std::string err;
        Rational r;
        if (!Rational::make(coeffs[i].num(), coeffs[i].den().mul(den), r, err)) {
            r = coeffs[i]; // fallback
        }
        d.push_back(r);
    }
    return Polynomial(d);
}

// ============================================================
// ARITHMETIC
// ============================================================
Polynomial Polynomial::add(const Polynomial& other) const {
    size_t n = std::max(coeffs.size(), other.coeffs.size());
    std::vector<Rational> result(n, Rational::zero());
    for (size_t i = 0; i < coeffs.size(); ++i) result[i] = result[i].add(coeffs[i]);
    for (size_t i = 0; i < other.coeffs.size(); ++i) result[i] = result[i].add(other.coeffs[i]);
    return Polynomial(result);
}

Polynomial Polynomial::sub(const Polynomial& other) const {
    size_t n = std::max(coeffs.size(), other.coeffs.size());
    std::vector<Rational> result(n, Rational::zero());
    for (size_t i = 0; i < coeffs.size(); ++i) result[i] = result[i].add(coeffs[i]);
    for (size_t i = 0; i < other.coeffs.size(); ++i) result[i] = result[i].sub(other.coeffs[i]);
    return Polynomial(result);
}

Polynomial Polynomial::mul(const Polynomial& other) const {
    if (isZero() || other.isZero()) return Polynomial::zero();
    std::vector<Rational> result(coeffs.size() + other.coeffs.size() - 1, Rational::zero());
    for (size_t i = 0; i < coeffs.size(); ++i) {
        for (size_t j = 0; j < other.coeffs.size(); ++j) {
            std::string err;
            Rational prod;
            if (!Rational::mul(coeffs[i], other.coeffs[j], prod, err)) continue;
            result[i + j] = result[i + j].add(prod);
        }
    }
    return Polynomial(result);
}

// Polynomial long division (exact rational)
std::pair<Polynomial, Polynomial> Polynomial::divmod(const Polynomial& divisor, AxialError& err) const {
    err = AxialError{};
    if (divisor.isZero()) {
        err.kind = ErrorKind::DivideByZero;
        err.message = "Division durch Nullpolynom";
        return {Polynomial::zero(), Polynomial::zero()};
    }

    int n = degree();
    int m = divisor.degree();
    if (n < m) {
        return {Polynomial::zero(), *this};
    }

    std::vector<Rational> rem = coeffs;
    std::vector<Rational> quot(n - m + 1, Rational::zero());
    Rational invLeadDiv;
    {
        std::string derr;
        if (!Rational::div(Rational::one(), divisor.leading(), invLeadDiv, derr)) {
            err.kind = ErrorKind::Domain;
            err.message = "Fuehrender Koeffizient nicht invertierbar";
            return {Polynomial::zero(), Polynomial::zero()};
        }
    }

    for (int i = n - m; i >= 0; --i) {
        if ((int)rem.size() - 1 < i + m) continue;
        Rational leadRem = rem[i + m];
        std::string derr;
        Rational q;
        if (!Rational::div(leadRem.mul(invLeadDiv), Rational::one(), q, derr)) {
            err.kind = ErrorKind::Domain;
            err.message = "Divisionsfehler im Polynomquotienten";
            return {Polynomial::zero(), Polynomial::zero()};
        }
        quot[i] = q;

        // Subtract q * divisor * x^i from rem
        for (int j = 0; j <= m; ++j) {
            std::string merr;
            Rational term;
            if (!Rational::mul(q, divisor.coeffs[j], term, merr)) continue;
            if (i + j < (int)rem.size()) {
                rem[i + j] = rem[i + j].sub(term);
            }
        }
    }

    return {Polynomial(quot), Polynomial(rem)};
}

// ============================================================
// GCD (Euclidean algorithm)
// ============================================================
Polynomial Polynomial::gcd(Polynomial a, Polynomial b) {
    // Make monic for stability
    while (!b.isZero()) {
        AxialError err;
        auto [q, r] = a.divmod(b, err);
        if (!err.ok()) break;
        a = b;
        b = r.monic();
    }
    return a.monic();
}

Polynomial Polynomial::monic() const {
    if (isZero()) return *this;
    Rational lc = leading();
    if (lc.isInteger() && lc.num() == BigInt::fromInt64(1)) return *this;
    std::vector<Rational> result;
    result.reserve(coeffs.size());
    for (const auto& c : coeffs) {
        std::string err;
        Rational r;
        Rational::div(c, lc, r, err);
        result.push_back(r);
    }
    return Polynomial(result);
}

// ============================================================
// SQUARE-FREE FACTORIZATION (Yun's algorithm)
// ============================================================
std::vector<std::pair<Polynomial, int>> Polynomial::squareFreeFactorization() const {
    std::vector<std::pair<Polynomial, int>> factors;
    if (isZero()) return factors;

    Polynomial f = *this;
    Polynomial f_prime = f.derivative();
    AxialError err;

    Polynomial g = gcd(f, f_prime);
    Polynomial w = f;
    if (!g.isZero()) {
        auto [q, r] = w.divmod(g, err);
        if (err.ok() && r.isZero()) w = q;
    }

    int i = 1;
    while (!w.isZero()) {
        Polynomial y = g;
        if (!g.isZero()) {
            auto [q2, r2] = g.divmod(w, err);
            if (err.ok() && r2.isZero()) y = q2;
        }
        Polynomial z = w;
        if (!y.isZero()) {
            auto [q3, r3] = z.divmod(y, err);
            if (err.ok() && r3.isZero()) z = q3;
        }
        if (!z.isZero()) {
            factors.emplace_back(z, i);
        }
        f = g;
        g = y;
        w = z;
        ++i;
    }
    return factors;
}

// ============================================================
// RATIONAL ROOT THEOREM
// ============================================================
std::vector<Rational> Polynomial::rationalRoots() const {
    std::vector<Rational> roots;
    if (degree() < 1) return roots;
    if (degree() == 1) {
        // c0 + c1*x = 0 -> x = -c0/c1
        std::string err;
        Rational r;
        if (Rational::div(constant().negated(), leading(), r, err)) {
            roots.push_back(r);
        }
        return roots;
    }

    // For higher degrees: test divisors of constant / leading
    const Rational& a0 = constant();
    const Rational& an = leading();

    // Get integer divisors of a0.num and an.num
    auto getDivisors = [](const BigInt& n) -> std::vector<BigInt> {
        std::vector<BigInt> divs;
        int64_t val;
        if (!n.fitsInt64(val)) return divs;
        val = std::llabs(val);
        for (int64_t d = 1; d * d <= val; ++d) {
            if (val % d == 0) {
                divs.push_back(BigInt::fromInt64(d));
                if (d * d != val) divs.push_back(BigInt::fromInt64(val / d));
            }
        }
        return divs;
    };

    auto divsA0 = getDivisors(a0.num());
    auto divsAn = getDivisors(an.num());

    if (divsA0.empty() || divsAn.empty()) return roots;

    for (const auto& p : divsA0) {
        for (const auto& q : divsAn) {
            // Test p/q and -p/q
            for (int sign = -1; sign <= 1; sign += 2) {
                BigInt num = BigInt::fromInt64(sign) * p;
                std::string err;
                Rational cand;
                if (!Rational::make(num, q, cand, err)) continue;
                if (evaluate(cand).isZero()) {
                    roots.push_back(cand);
                }
            }
        }
    }
    // Deduplicate
    std::sort(roots.begin(), roots.end(), [](const Rational& a, const Rational& b) {
        return a.compare(b) < 0;
    });
    roots.erase(std::unique(roots.begin(), roots.end(), [](const Rational& a, const Rational& b) {
        return a.compare(b) == 0;
    }), roots.end());

    return roots;
}

// ============================================================
// EXACT ROOTS (degree <= 2)
// ============================================================
std::vector<std::pair<Rational, int>> Polynomial::exactRoots() const {
    std::vector<std::pair<Rational, int>> roots;
    if (degree() == 1) {
        std::string err;
        Rational r;
        if (Rational::div(constant().negated(), leading(), r, err)) {
            roots.emplace_back(r, 1);
        }
        return roots;
    }
    if (degree() == 2) {
        // a*x^2 + b*x + c = 0
        const Rational& a = coeffs[2];
        const Rational& b = coeffs[1];
        const Rational& c = coeffs[0];

        // Discriminant: D = b^2 - 4ac
        Rational b2 = b.mul(b);
        Rational four = R(4);
        Rational ac = a.mul(c);
        Rational fourac = four.mul(ac);
        Rational D = b2.sub(fourac);

        // Check if D is a perfect square of a rational
        Rational sqrtD;
        if (Rational::sqrtExact(D, sqrtD)) {
            // Roots: (-b ± sqrtD) / (2a)
            Rational twoa = R(2).mul(a);
            std::string err;
            Rational r1, r2;
            if (Rational::div(b.negated().add(sqrtD), twoa, r1, err) &&
                Rational::div(b.negated().sub(sqrtD), twoa, r2, err)) {
                if (r1.compare(r2) == 0) {
                    roots.emplace_back(r1, 2);
                } else {
                    roots.emplace_back(r1, 1);
                    roots.emplace_back(r2, 1);
                }
            }
        }
        return roots;
    }
    return roots;
}

// ============================================================
// ALL ROOTS (with approximations for higher degrees)
// ============================================================
Polynomial::RootInfo::RootInfo() : exact(Rational::zero()), approxReal(0), approxImag(0),
    isExactRational(false), multiplicity(1) {}

std::vector<Polynomial::RootInfo> Polynomial::allRoots() const {
    std::vector<RootInfo> result;
    if (degree() < 1) return result;

    // Get exact rational roots with multiplicities via factoring
    auto exactR = exactRoots();
    for (auto& [r, mult] : exactR) {
        RootInfo ri;
        ri.exact = r;
        ri.approxReal = r.toDouble();
        ri.approxImag = 0.0;
        ri.isExactRational = true;
        ri.multiplicity = mult;
        result.push_back(ri);
    }

    // For remaining degree, use numerical approximation
    // Factor out found roots
    Polynomial remaining = *this;
    for (const auto& [r, mult] : exactR) {
        for (int m = 0; m < mult; ++m) {
            AxialError err;
            Polynomial factor({r.negated(), R(1)}); // x - r
            auto [q, rem] = remaining.divmod(factor, err);
            if (err.ok() && rem.isZero()) {
                remaining = q;
            }
        }
    }

    // If quadratic remains, solve exactly
    if (remaining.degree() == 2) {
        auto remRoots = remaining.exactRoots();
        for (auto& [r, mult] : remRoots) {
            RootInfo ri;
            ri.exact = r;
            ri.approxReal = r.toDouble();
            ri.approxImag = 0.0;
            ri.isExactRational = true;
            ri.multiplicity = mult;
            result.push_back(ri);
        }
    } else if (remaining.degree() > 2) {
        // Numerical approximation for higher degrees (placeholder: simple real root finding)
        // In production: use Aberth/Ehrlich or companion matrix eigenvalues
        // For now: just return what we have
    }

    return result;
}

// ============================================================
// TO STRING
// ============================================================
std::string Polynomial::toString(const std::string& var) const {
    if (isZero()) return "0";
    std::string s;
    for (int i = degree(); i >= 0; --i) {
        const Rational& c = coeffs[i];
        if (c.isZero()) continue;
        if (!s.empty()) {
            s += (c.sign() < 0) ? " - " : " + ";
        } else if (c.sign() < 0) {
            s += "-";
        }
        Rational absC = c.sign() < 0 ? c.negated() : c;
        if (i == 0 || !absC.isInteger() || absC.num() != BigInt::fromInt64(1)) {
            s += absC.toString();
            if (i > 0) s += "*";
        }
        if (i > 0) {
            s += var;
            if (i > 1) s += "^" + std::to_string(i);
        }
    }
    return s;
}

// ============================================================
// COMPANIONS
// ============================================================
Polynomial polyFromCoeffs(const std::vector<Rational>& c) {
    return Polynomial(c);
}

Polynomial polyFromRoots(const std::vector<Rational>& roots) {
    Polynomial p(R(1));
    for (const auto& r : roots) {
        Polynomial factor({r.negated(), R(1)});
        p = p.mul(factor);
    }
    return p;
}

Rational discriminant(const Rational& a, const Rational& b, const Rational& c) {
    Rational b2 = b.mul(b);
    Rational four = R(4);
    Rational ac = a.mul(c);
    Rational fourac = four.mul(ac);
    return b2.sub(fourac);
}

}  // namespace axial
