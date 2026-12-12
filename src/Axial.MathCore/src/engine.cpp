// Axial Math Core — engine implementation (C++ + C ABI)
#include "axial/engine.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>

#include "axial/axial_config.hpp"
#include "axial/tokenizer.hpp"
#include "axial/linear_system.hpp"

namespace axial {

namespace {

bool toAngle(const std::string& s, AngleMode& out) {
    if (s == "deg") out = AngleMode::Deg;
    else if (s == "rad") out = AngleMode::Rad;
    else if (s == "gon") out = AngleMode::Gon;
    else return false;
    return true;
}

std::string numberToJson(double v) {
    if (!std::isfinite(v)) return "0";
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    return std::string(buf);
}

bool parseRational(const std::string& s, Rational& out) {
    size_t slash = s.find('/');
    if (slash == std::string::npos) {
        BigInt n;
        if (!BigInt::fromDecimal(s, n)) return false;
        Rational r;
        std::string err;
        if (!Rational::make(n, BigInt::fromInt64(1), r, err)) return false;
        out = r;
        return true;
    }
    BigInt num, den;
    if (!BigInt::fromDecimal(s.substr(0, slash), num)) return false;
    if (!BigInt::fromDecimal(s.substr(slash + 1), den)) return false;
    if (den.isZero()) return false;
    std::string err;
    if (!Rational::make(num, den, out, err)) return false;
    return true;
}

bool parseEquation(const std::string& s, Rational& a, Rational& b, Rational& c) {
    size_t p1 = s.find(',');
    size_t p2 = s.find(',', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos) return false;
    return parseRational(s.substr(0, p1), a) &&
           parseRational(s.substr(p1 + 1, p2 - p1 - 1), b) &&
           parseRational(s.substr(p2 + 1), c);
}

std::string stepsToJson(const std::vector<SolutionStep>& steps) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < steps.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"step\":" << steps[i].stepNumber
            << ",\"desc\":\"" << steps[i].description << "\""
            << ",\"math\":\"" << steps[i].mathExpression << "\""
            << ",\"method\":\"" << steps[i].method << "\"}";
    }
    oss << "]";
    return oss.str();
}

char* makeLinearResult(const LinearSystemResult& r) {
    std::ostringstream oss;
    oss << "{\"ok\":" << (r.ok ? "true" : "false")
        << ",\"status\":" << static_cast<int>(r.status)
        << ",\"x\":\"" << (r.ok ? r.x.toString() : "") << "\""
        << ",\"y\":\"" << (r.ok ? r.y.toString() : "") << "\""
        << ",\"steps\":" << stepsToJson(r.steps);
    if (!r.error.message.empty()) {
        oss << ",\"error\":{\"kind\":\"" << errorKindName(r.error.kind) << "\""
            << ",\"pos\":" << r.error.pos
            << ",\"token\":\"" << r.error.token << "\""
            << ",\"message\":\"" << r.error.message << "\""
            << ",\"hint\":\"" << r.error.hint << "\"}";
    }
    oss << "}";
    return dupString(oss.str());
}

}  // namespace

EvalResult engineEval(const std::string& src, const EvalOptions& opts) {
    EvalResult res;
    std::string trimmed = src;
    size_t a = trimmed.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) {
        res.err.kind = ErrorKind::Syntax;
        res.err.pos = -1;
        res.err.message = "Leerer Ausdruck";
        res.err.hint = "Einen Term eingeben, z. B. 2+3*4.";
        return res;
    }
    size_t b = trimmed.find_last_not_of(" \t\r\n");
    trimmed = trimmed.substr(a, b - a + 1);

    ParseResult pr = Parser::parse(trimmed);
    if (!pr.ok()) {
        res.err = pr.err;
        return res;
    }
    res.parensFixed = pr.parensFixed;

    Program prog;
    AxialError cerr;
    if (!Compiler::compile(*pr.root, prog, cerr)) {
        res.err = cerr;
        return res;
    }

    Environment env;
    env.angle = opts.angle;
    env.vars = opts.vars;

    Value out;
    AxialError rerr;
    if (!vmRun(prog, env, out, rerr)) {
        res.err = rerr;
        return res;
    }

    res.ok = true;
    res.value = out;
    res.exact = out.kind == ValueKind::Rational || out.kind == ValueKind::Integer;
    res.text = valueToString(out);
    return res;
}

}  // namespace axial

// ---------------------------------------------------------------- C ABI

using namespace axial;

extern "C" AXIAL_API const char* axial_version(void) {
    return AXIAL_VERSION_STRING;
}

extern "C" AXIAL_API void axial_free(char* p) {
    std::free(p);
}

namespace {

char* dupString(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (p == nullptr) return nullptr;
    std::memcpy(p, s.c_str(), s.size() + 1);
    return p;
}

std::string errorJson(const AxialError& e) {
    std::string s = "{\"ok\":false,\"error\":{";
    s += "\"kind\":\"" + std::string(errorKindName(e.kind)) + "\",";
    s += "\"pos\":" + std::to_string(e.pos) + ",";
    s += "\"token\":\"" + jsonEscape(e.token) + "\",";
    s += "\"message\":\"" + jsonEscape(e.message) + "\",";
    s += "\"hint\":\"" + jsonEscape(e.hint) + "\"}";
    s += "}}";
    return s;
}

std::string resultJson(const EvalResult& r) {
    std::string s = "{\"ok\":true,\"exact\":";
    s += r.exact ? "true" : "false";
    s += ",\"text\":\"" + jsonEscape(r.text) + "\"";
    s += ",\"approx\":" + numberToJson(r.value.toDouble());
    const char* kind = "real";
    if (r.value.kind == ValueKind::Rational) kind = "rational";
    else if (r.value.kind == ValueKind::Integer) kind = "integer";
    else if (r.value.kind == ValueKind::Complex) kind = "complex";
    s += ",\"kind\":\"" + std::string(kind) + "\"";
    if (r.parensFixed > 0) {
        s += ",\"parensFixed\":" + std::to_string(r.parensFixed);
    }
    s += "}";
    return s;
}

char* solveLinearCore(const char* eq1, const char* eq2,
                      const char* xVar, const char* yVar,
                      const char* method,
                      bool (*solver)(const LinearSystem&, LinearSystemResult&)) {
    if (!eq1 || !eq2) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "",
                                              "Fehlende Gleichungen", "Beide Gleichungen angeben."}));
    }

    Rational a1, b1, c1, a2, b2, c2;
    if (!parseEquation(eq1, a1, b1, c1) || !parseEquation(eq2, a2, b2, c2)) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "",
                                              "Ungueltiges Gleichungsformat", "Format: a,b,c fuer a*x + b*y = c"}));
    }

    LinearSystem sys;
    AxialError normErr;
    LinearEquation eq1norm, eq2norm;
    if (!normalizeLinearEquation(a1, b1, c1, eq1norm, normErr) ||
        !normalizeLinearEquation(a2, b2, c2, eq2norm, normErr)) {
        LinearSystemResult failResult;
        failResult.ok = false;
        failResult.status = LinearSystemStatus::NumericalUncertain;
        failResult.error = normErr;
        return dupString(makeLinearResult(failResult));
    }
    sys.first = eq1norm;
    sys.second = eq2norm;
    sys.variables.first = (xVar && xVar[0]) ? xVar : "x";
    sys.variables.second = (yVar && yVar[0]) ? yVar : "y";

    LinearSystemResult result;
    if (!solver(sys, result)) {
        return dupString(makeLinearResult(result));
    }
    return dupString(makeLinearResult(result));
}

}  // namespace

extern "C" AXIAL_API char* axial_eval(const char* text, const char* options_json) {
    if (text == nullptr) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "",
                                              "Kein Ausdruck", ""}));
    }
    EvalOptions opts;
    if (options_json != nullptr && options_json[0] != '\0') {
        std::string jerr;
        int jpos = -1;
        JsonValue root;
        if (jsonParse(options_json, root, jerr, jpos) && root.isObject()) {
            if (const JsonValue* angle = root.find("angle")) {
                if (angle->isString()) {
                    AngleMode m;
                    if (toAngle(angle->string, m)) opts.angle = m;
                }
            }
            if (const JsonValue* vars = root.find("vars")) {
                if (vars->isObject()) {
                    for (const auto& kv : vars->object) {
                        const JsonValue& v = kv.second;
                        if (v.isNumber()) {
                            Value val = Value::real(v.number);
                            Value exact;
                            if (Rational::fromDouble(v.number, exact.q)) {
                                exact.kind = ValueKind::Rational;
                                val = exact;
                            }
                            opts.vars.emplace_back(kv.first, val);
                        } else if (v.isString()) {
                            EvalResult sub = engineEval(v.string, opts);
                            if (sub.ok) opts.vars.emplace_back(kv.first, sub.value);
                        }
                    }
                }
            }
        }
    }
    EvalResult r = engineEval(text, opts);
    return dupString(r.ok ? resultJson(r) : errorJson(r.err));
}

extern "C" AXIAL_API char* axial_solve_linear_system(const char* eq1, const char* eq2,
                                                     const char* xVar, const char* yVar,
                                                     const char* method) {
    const char* m = (method && method[0]) ? method : "auto";
    if (strcmp(m, "substitution") == 0) {
        return solveLinearCore(eq1, eq2, xVar, yVar, m, solveBySubstitution);
    }
    if (strcmp(m, "equating") == 0) {
        return solveLinearCore(eq1, eq2, xVar, yVar, m, solveByEquating);
    }
    if (strcmp(m, "addition") == 0) {
        return solveLinearCore(eq1, eq2, xVar, yVar, m, solveByAddition);
    }
    return solveLinearCore(eq1, eq2, xVar, yVar, m, solveLinearSystem);
}

extern "C" AXIAL_API char* axial_solve_substitution(const char* eq1, const char* eq2,
                                                    const char* xVar, const char* yVar) {
    return solveLinearCore(eq1, eq2, xVar, yVar, "substitution", solveBySubstitution);
}

extern "C" AXIAL_API char* axial_solve_equating(const char* eq1, const char* eq2,
                                                const char* xVar, const char* yVar) {
    return solveLinearCore(eq1, eq2, xVar, yVar, "equating", solveByEquating);
}

extern "C" AXIAL_API char* axial_solve_addition(const char* eq1, const char* eq2,
                                                const char* xVar, const char* yVar) {
    return solveLinearCore(eq1, eq2, xVar, yVar, "addition", solveByAddition);
}

extern "C" AXIAL_API char* axial_solve_linear_system_json(const char* input_json) {
    return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "",
                                          "JSON-Eingabe noch nicht implementiert", "Nutze die einzelnen Parameter-Funktionen."}));
}

// ============================================================
// POLYNOMIAL C ABI
// ============================================================

namespace {

std::string parseCoeffsJson(const char* json, std::vector<Rational>& out) {
    if (!json || json[0] == '\0') {
        return "Leere Koeffizienten-Liste";
    }
    std::string jerr;
    int jpos = -1;
    JsonValue root;
    if (!jsonParse(json, root, jerr, jpos) || !root.isArray()) {
        return "Ungueltiges JSON-Array erwartet";
    }
    out.clear();
    out.reserve(root.array.size());
    for (const auto& v : root.array) {
        Rational r;
        if (v.isString()) {
            if (!parseRational(v.string, r)) {
                return "Ungueltiger Koeffizient: " + v.string;
            }
        } else if (v.isNumber()) {
            // Parse as rational from double
            if (!Rational::fromDouble(v.number, r.q)) {
                r = Rational::zero();
            } else {
                r.kind = ValueKind::Rational;
            }
        } else {
            return "Array-Element muss String oder Zahl sein";
        }
        out.push_back(r);
    }
    return "";
}

char* makePolyRootsResult(const Polynomial& p) {
    std::ostringstream oss;
    auto roots = p.allRoots();
    oss << "{\"ok\":true,\"roots\":[";
    for (size_t i = 0; i < roots.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& ri = roots[i];
        oss << "{\"exact\":\"" << ri.exact.toString() << "\""
            << ",\"approxReal\":" << ri.approxReal
            << ",\"approxImag\":" << ri.approxImag
            << ",\"isExactRational\":" << (ri.isExactRational ? "true" : "false")
            << ",\"multiplicity\":" << ri.multiplicity << "}";
    }
    oss << "]}";
    return dupString(oss.str());
}

char* makePolyExprResult(const Polynomial& p, const char* var) {
    std::ostringstream oss;
    oss << "{\"ok\":true,\"expr\":\"" << p.toString(var ? var : "x") << "\"}";
    return dupString(oss.str());
}

char* makePolyFactorResult(const std::vector<std::pair<Polynomial, int>>& factors, const char* var) {
    std::ostringstream oss;
    oss << "{\"ok\":true,\"factors\":[";
    for (size_t i = 0; i < factors.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& [poly, mult] = factors[i];
        oss << "{\"expr\":\"" << poly.toString(var ? var : "x") << "\",\"multiplicity\":" << mult << "}";
    }
    oss << "]}";
    return dupString(oss.str());
}

}  // namespace

extern "C" AXIAL_API char* axial_poly_roots(const char* coeffsJson, const char* var) {
    std::vector<Rational> coeffs;
    std::string err = parseCoeffsJson(coeffsJson, coeffs);
    if (!err.empty()) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "", err, ""}));
    }
    Polynomial p(coeffs);
    return makePolyRootsResult(p);
}

extern "C" AXIAL_API char* axial_poly_derivative(const char* coeffsJson, const char* var) {
    std::vector<Rational> coeffs;
    std::string err = parseCoeffsJson(coeffsJson, coeffs);
    if (!err.empty()) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "", err, ""}));
    }
    Polynomial p(coeffs);
    Polynomial d = p.derivative();
    return makePolyExprResult(d, var);
}

extern "C" AXIAL_API char* axial_poly_integral(const char* coeffsJson, const char* var) {
    std::vector<Rational> coeffs;
    std::string err = parseCoeffsJson(coeffsJson, coeffs);
    if (!err.empty()) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "", err, ""}));
    }
    Polynomial p(coeffs);
    Polynomial i = p.integral();
    return makePolyExprResult(i, var);
}

extern "C" AXIAL_API char* axial_poly_factor_squarefree(const char* coeffsJson, const char* var) {
    std::vector<Rational> coeffs;
    std::string err = parseCoeffsJson(coeffsJson, coeffs);
    if (!err.empty()) {
        return dupString(errorJson(AxialError{ErrorKind::Syntax, -1, "", err, ""}));
    }
    Polynomial p(coeffs);
    auto factors = p.squareFreeFactorization();
    return makePolyFactorResult(factors, var);
}
