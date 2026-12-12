// Axial Math Core — value formatting
#include "axial/value.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "axial/polynomial.hpp"

namespace axial {

std::string formatDouble(double x) {
    if (!std::isfinite(x)) return "∞";  // ∞
    if (x == 0.0) return "0";
    if (std::floor(x) == x && std::fabs(x) < 1e15) {
        int64_t v = (int64_t)x;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%lld", (long long)v);
        return buf;
    }
    if (std::fabs(x) >= 1e15) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.8e", x);
        std::string s(buf);
        size_t epos = s.find('e');
        if (epos != std::string::npos) {
            std::string mant = s.substr(0, epos);
            std::string exp = s.substr(epos);
            if (mant.find('.') != std::string::npos) {
                size_t last = mant.find_last_not_of('0');
                if (mant[last] == '.') --last;
                mant = mant.substr(0, last + 1);
            }
            return mant + exp;
        }
        return s;
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.12g", x);
    std::string s(buf);
    if (s.find('.') != std::string::npos && s.find('e') == std::string::npos) {
        size_t last = s.find_last_not_of('0');
        if (s[last] == '.') --last;
        s = s.substr(0, last + 1);
    }
    if (s == "-0") s = "0";
    return s;
}

static std::string formatComplex(const Value& v) {
    double re = v.re, im = v.im;
    if (re == 0.0) {
        return (im < 0 ? "-" : "") + formatDouble(std::fabs(im)) + "i";
    }
    std::string s = formatDouble(re);
    if (im == 0.0) return s;
    s += (im < 0) ? " − " : " + ";
    s += formatDouble(std::fabs(im)) + "i";
    return s;
}

std::string formatInteger(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.0f", v);
    return std::string(buf);
}

static std::string formatPolynomial(const Value& v) {
    if (v.poly.empty()) return "0";
    std::string s;
    for (int i = (int)v.poly.size() - 1; i >= 0; --i) {
        const Rational& c = v.poly[i];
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
            s += "x";
            if (i > 1) s += "^" + std::to_string(i);
        }
    }
    return s;
}

std::string valueToString(const Value& v) {
    if (v.kind == ValueKind::Rational) return v.q.toString();
    if (v.kind == ValueKind::Integer) return formatInteger(v.re);
    if (v.kind == ValueKind::Complex) return formatComplex(v);
    if (v.kind == ValueKind::Polynomial) return formatPolynomial(v);
    return formatDouble(v.re);
}

std::string valueToStringPretty(const Value& v) {
    return valueToString(v);
}

}  // namespace axial
