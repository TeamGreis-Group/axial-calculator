// Axial Math Core — linear equation system solving methods
#include "axial/linear_system.hpp"

namespace axial {

namespace {

void setLinearError(AxialError& error, const char* token,
                    const char* message, const char* hint) {
    error.kind = ErrorKind::Syntax;
    error.pos = -1;
    error.token = token;
    error.message = message;
    error.hint = hint;
}

void addStep(std::vector<SolutionStep>& steps, int num,
             const std::string& desc, const std::string& math,
             const std::string& method) {
    steps.push_back({num, desc, math, method});
}

std::string ratToStr(const Rational& r) {
    return r.toString();
}

std::string formatEquation(const Rational& a, const Rational& b, const Rational& c,
                           const std::string& xVar, const std::string& yVar) {
    std::string lhs;
    if (!a.isZero()) {
        lhs = ratToStr(a) + xVar;
    }
    if (!b.isZero()) {
        if (!lhs.empty() && b.sign() > 0) lhs += " + ";
        else if (!lhs.empty()) lhs += " - ";
        lhs += ratToStr(b.negated().isZero() ? b : Rational::fromMagOrExact(b.num(), b.den())) + yVar;
        // Use absolute value for display
        Rational bAbs = b;
        if (b.sign() < 0) bAbs = b.negated();
        if (!lhs.empty() && b.sign() < 0) {
            // Already handled by the - above
        }
        lhs = ratToStr(bAbs) + yVar; // This is not right, need to rethink
    }
    if (lhs.empty()) lhs = "0";
    return lhs + " = " + ratToStr(c);
}

}  // namespace

// Helper for absolute value rational
static Rational ratAbs(const Rational& r) {
    return r.sign() < 0 ? r.negated() : r;
}

bool normalizeLinearEquation(Rational a, Rational b, Rational c,
                             LinearEquation& out, AxialError& error) {
    error = AxialError{};

    if (a.isZero() && b.isZero() && c.isZero()) {
        setLinearError(error, "0 = 0", "Entartete Gleichung",
                       "Mindestens einen Koeffizienten ungleich null angeben.");
        return false;
    }

    if (a.isZero() && b.isZero()) {
        setLinearError(error, "0 = c", "Widersprüchliche Gleichung",
                       "Eine Gleichung 0 = c mit c ungleich null ist ungültig.");
        return false;
    }

    out.a = a;
    out.b = b;
    out.c = c;
    return true;
}

bool normalizeLinearSystem(const LinearEquation& first,
                           const LinearEquation& second,
                           LinearSystem& out,
                           AxialError& error) {
    error = AxialError{};

    if (!normalizeLinearEquation(first.a, first.b, first.c, out.first, error)) {
        return false;
    }
    if (!normalizeLinearEquation(second.a, second.b, second.c, out.second, error)) {
        return false;
    }

    out.variables = LinearVariables{};
    out.inputMode = LinearInputMode::Exact;
    return true;
}

// ============================================================
// EINSETZUNGSVERFAHREN (Substitution Method)
// ============================================================
bool solveBySubstitution(const LinearSystem& sys, LinearSystemResult& out) {
    out = LinearSystemResult{};
    const auto& eq1 = sys.first;
    const auto& eq2 = sys.second;
    const std::string xVar = sys.variables.first;
    const std::string yVar = sys.variables.second;
    int step = 0;

    // Determinante: a1*b2 - a2*b1
    Rational det = eq1.a.mul(eq2.b).sub(eq2.a.mul(eq1.b));

    if (det.isZero()) {
        Rational detX = eq1.c.mul(eq2.b).sub(eq2.c.mul(eq1.b));
        if (detX.isZero()) {
            out.status = LinearSystemStatus::InfiniteSolutions;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Unendlich viele Loesungen (Gleichungen linear abhaengig)";
            out.error.hint = "Die Gleichungen beschreiben dieselbe Gerade.";
        } else {
            out.status = LinearSystemStatus::NoSolution;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Keine Loesung (parallele Geraden)";
            out.error.hint = "Die Geraden schneiden sich nicht.";
        }
        return false;
    }

    out.status = LinearSystemStatus::Unique;

    if (!eq1.a.isZero()) {
        // x = (c1 - b1*y) / a1
        addStep(out.steps, ++step,
            "Erste Gleichung nach " + xVar + " aufloesen",
            xVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + yVar + ") / " + ratToStr(eq1.a),
            "substitution");

        // In zweite einsetzen: a2*x + b2*y = c2
        addStep(out.steps, ++step,
            "In zweite Gleichung einsetzen",
            ratToStr(eq2.a) + "*(" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + yVar + ")/" + ratToStr(eq1.a) + " + " + ratToStr(eq2.b) + yVar + " = " + ratToStr(eq2.c),
            "substitution");

        // y = (a1*c2 - a2*c1) / (a1*b2 - a2*b1)
        Rational yNum = eq1.a.mul(eq2.c).sub(eq2.a.mul(eq1.c));
        Rational yDen = eq1.a.mul(eq2.b).sub(eq2.a.mul(eq1.b));
        std::string divErr;
        if (!Rational::div(yNum, yDen, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei y-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            yVar + " berechnen",
            yVar + " = " + ratToStr(yNum) + " / " + ratToStr(yDen) + " = " + ratToStr(out.y),
            "substitution");

        // x = (c1 - b1*y) / a1
        Rational xNum = eq1.c.sub(eq1.b.mul(out.y));
        if (!Rational::div(xNum, eq1.a, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei x-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " durch Rueckeinsetzen berechnen",
            xVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + "*" + ratToStr(out.y) + ") / " + ratToStr(eq1.a) + " = " + ratToStr(out.x),
            "substitution");
    } else {
        // eq1: b1*y = c1 -> y = c1/b1
        std::string divErr;
        if (!Rational::div(eq1.c, eq1.b, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null (b1=0)", "");
            return false;
        }
        addStep(out.steps, ++step,
            yVar + " direkt berechnen",
            yVar + " = " + ratToStr(eq1.c) + " / " + ratToStr(eq1.b) + " = " + ratToStr(out.y),
            "substitution");

        // x = (c2 - b2*y) / a2
        Rational xNum = eq2.c.sub(eq2.b.mul(out.y));
        if (!Rational::div(xNum, eq2.a, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null (a2=0)", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " durch Einsetzen in zweite Gleichung berechnen",
            xVar + " = (" + ratToStr(eq2.c) + " - " + ratToStr(eq2.b) + "*" + ratToStr(out.y) + ") / " + ratToStr(eq2.a) + " = " + ratToStr(out.x),
            "substitution");
    }

    out.ok = true;
    return true;
}

// ============================================================
// GLEICHSETZUNGSVERFAHREN (Equating Method)
// ============================================================
bool solveByEquating(const LinearSystem& sys, LinearSystemResult& out) {
    out = LinearSystemResult{};
    const auto& eq1 = sys.first;
    const auto& eq2 = sys.second;
    const std::string xVar = sys.variables.first;
    const std::string yVar = sys.variables.second;
    int step = 0;

    Rational det = eq1.a.mul(eq2.b).sub(eq2.a.mul(eq1.b));

    if (det.isZero()) {
        Rational detX = eq1.c.mul(eq2.b).sub(eq2.c.mul(eq1.b));
        if (detX.isZero()) {
            out.status = LinearSystemStatus::InfiniteSolutions;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Unendlich viele Loesungen (Gleichungen linear abhaengig)";
            out.error.hint = "Die Gleichungen beschreiben dieselbe Gerade.";
        } else {
            out.status = LinearSystemStatus::NoSolution;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Keine Loesung (parallele Geraden)";
            out.error.hint = "Die Geraden schneiden sich nicht.";
        }
        return false;
    }

    out.status = LinearSystemStatus::Unique;

    if (!eq1.b.isZero() && !eq2.b.isZero()) {
        // Beide nach y auflösen
        addStep(out.steps, ++step,
            "Beide Gleichungen nach " + yVar + " aufloesen",
            yVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.a) + xVar + ") / " + ratToStr(eq1.b),
            "equating");
        addStep(out.steps, ++step,
            "",
            yVar + " = (" + ratToStr(eq2.c) + " - " + ratToStr(eq2.a) + xVar + ") / " + ratToStr(eq2.b),
            "equating");

        addStep(out.steps, ++step,
            "Rechte Seiten gleichsetzen",
            "(" + ratToStr(eq1.c) + " - " + ratToStr(eq1.a) + xVar + ") / " + ratToStr(eq1.b) + " = " +
            "(" + ratToStr(eq2.c) + " - " + ratToStr(eq2.a) + xVar + ") / " + ratToStr(eq2.b),
            "equating");

        // x = (b1*c2 - b2*c1) / (b1*a2 - b2*a1)
        Rational xNum = eq1.b.mul(eq2.c).sub(eq2.b.mul(eq1.c));
        Rational xDen = eq1.b.mul(eq2.a).sub(eq2.b.mul(eq1.a));
        std::string divErr;
        if (!Rational::div(xNum, xDen, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei x-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " berechnen",
            xVar + " = " + ratToStr(xNum) + " / " + ratToStr(xDen) + " = " + ratToStr(out.x),
            "equating");

        // y = (c1 - a1*x) / b1
        Rational yNum = eq1.c.sub(eq1.a.mul(out.x));
        if (!Rational::div(yNum, eq1.b, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei y-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            yVar + " durch Einsetzen berechnen",
            yVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.a) + "*" + ratToStr(out.x) + ") / " + ratToStr(eq1.b) + " = " + ratToStr(out.y),
            "equating");
    }
    else if (!eq1.a.isZero() && !eq2.a.isZero()) {
        // Beide nach x auflösen
        addStep(out.steps, ++step,
            "Beide Gleichungen nach " + xVar + " aufloesen (da y-Koeffizient null)",
            xVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + yVar + ") / " + ratToStr(eq1.a),
            "equating");
        addStep(out.steps, ++step,
            "",
            xVar + " = (" + ratToStr(eq2.c) + " - " + ratToStr(eq2.b) + yVar + ") / " + ratToStr(eq2.a),
            "equating");

        addStep(out.steps, ++step,
            "Rechte Seiten gleichsetzen",
            "(" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + yVar + ") / " + ratToStr(eq1.a) + " = " +
            "(" + ratToStr(eq2.c) + " - " + ratToStr(eq2.b) + yVar + ") / " + ratToStr(eq2.a),
            "equating");

        Rational yNum = eq1.a.mul(eq2.c).sub(eq2.a.mul(eq1.c));
        Rational yDen = eq1.a.mul(eq2.b).sub(eq2.a.mul(eq1.b));
        std::string divErr;
        if (!Rational::div(yNum, yDen, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei y-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            yVar + " berechnen",
            yVar + " = " + ratToStr(yNum) + " / " + ratToStr(yDen) + " = " + ratToStr(out.y),
            "equating");

        Rational xNum = eq1.c.sub(eq1.b.mul(out.y));
        if (!Rational::div(xNum, eq1.a, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei x-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " durch Einsetzen berechnen",
            xVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + "*" + ratToStr(out.y) + ") / " + ratToStr(eq1.a) + " = " + ratToStr(out.x),
            "equating");
    } else {
        setLinearError(out.error, "", "Unerwarteter degenerierter Fall", "");
        return false;
    }

    out.ok = true;
    return true;
}

// ============================================================
// ADDITIONSVERFAHREN / ELIMINATIONSVERFAHREN (Addition/Elimination Method)
// ============================================================
bool solveByAddition(const LinearSystem& sys, LinearSystemResult& out) {
    out = LinearSystemResult{};
    const auto& eq1 = sys.first;
    const auto& eq2 = sys.second;
    const std::string xVar = sys.variables.first;
    const std::string yVar = sys.variables.second;
    int step = 0;

    Rational det = eq1.a.mul(eq2.b).sub(eq2.a.mul(eq1.b));

    if (det.isZero()) {
        Rational detX = eq1.c.mul(eq2.b).sub(eq2.c.mul(eq1.b));
        if (detX.isZero()) {
            out.status = LinearSystemStatus::InfiniteSolutions;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Unendlich viele Loesungen (Gleichungen linear abhaengig)";
            out.error.hint = "Die Gleichungen beschreiben dieselbe Gerade.";
        } else {
            out.status = LinearSystemStatus::NoSolution;
            out.error.kind = ErrorKind::Domain;
            out.error.message = "Keine Loesung (parallele Geraden)";
            out.error.hint = "Die Geraden schneiden sich nicht.";
        }
        return false;
    }

    out.status = LinearSystemStatus::Unique;

    if (!eq1.b.isZero() && !eq2.b.isZero()) {
        // Multipliziere eq1 mit b2, eq2 mit b1
        Rational mult1 = eq2.b;
        Rational mult2 = eq1.b;

        addStep(out.steps, ++step,
            "Gleichungen multiplizieren, um " + yVar + " zu eliminieren",
            "(" + ratToStr(mult1) + ")*(" + ratToStr(eq1.a) + xVar + " + " + ratToStr(eq1.b) + yVar + " = " + ratToStr(eq1.c) + ")",
            "addition");
        addStep(out.steps, ++step,
            "",
            "(" + ratToStr(mult2) + ")*(" + ratToStr(eq2.a) + xVar + " + " + ratToStr(eq2.b) + yVar + " = " + ratToStr(eq2.c) + ")",
            "addition");

        // Subtraktion: (b2*a1 - b1*a2)*x = b2*c1 - b1*c2
        Rational xCoeff = mult1.mul(eq1.a).sub(mult2.mul(eq2.a));
        Rational xConst = mult1.mul(eq1.c).sub(mult2.mul(eq2.c));

        addStep(out.steps, ++step,
            "Gleichungen subtrahieren (" + yVar + " faellt weg)",
            ratToStr(xCoeff) + xVar + " = " + ratToStr(xConst),
            "addition");

        std::string divErr;
        if (!Rational::div(xConst, xCoeff, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei x-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " berechnen",
            xVar + " = " + ratToStr(xConst) + " / " + ratToStr(xCoeff) + " = " + ratToStr(out.x),
            "addition");

        // y = (c1 - a1*x) / b1
        Rational yNum = eq1.c.sub(eq1.a.mul(out.x));
        if (!Rational::div(yNum, eq1.b, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei y-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            yVar + " durch Rueckeinsetzen in erste Gleichung berechnen",
            yVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.a) + "*" + ratToStr(out.x) + ") / " + ratToStr(eq1.b) + " = " + ratToStr(out.y),
            "addition");
    }
    else if (!eq1.a.isZero() && !eq2.a.isZero()) {
        // x eliminieren
        Rational mult1 = eq2.a;
        Rational mult2 = eq1.a;

        addStep(out.steps, ++step,
            "Gleichungen multiplizieren, um " + xVar + " zu eliminieren",
            "(" + ratToStr(mult1) + ")*(" + ratToStr(eq1.a) + xVar + " + " + ratToStr(eq1.b) + yVar + " = " + ratToStr(eq1.c) + ")",
            "addition");
        addStep(out.steps, ++step,
            "",
            "(" + ratToStr(mult2) + ")*(" + ratToStr(eq2.a) + xVar + " + " + ratToStr(eq2.b) + yVar + " = " + ratToStr(eq2.c) + ")",
            "addition");

        Rational yCoeff = mult1.mul(eq1.b).sub(mult2.mul(eq2.b));
        Rational yConst = mult1.mul(eq1.c).sub(mult2.mul(eq2.c));

        addStep(out.steps, ++step,
            "Gleichungen subtrahieren (" + xVar + " faellt weg)",
            ratToStr(yCoeff) + yVar + " = " + ratToStr(yConst),
            "addition");

        std::string divErr;
        if (!Rational::div(yConst, yCoeff, out.y, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei y-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            yVar + " berechnen",
            yVar + " = " + ratToStr(yConst) + " / " + ratToStr(yCoeff) + " = " + ratToStr(out.y),
            "addition");

        Rational xNum = eq1.c.sub(eq1.b.mul(out.y));
        if (!Rational::div(xNum, eq1.a, out.x, divErr)) {
            setLinearError(out.error, "", "Division durch Null bei x-Berechnung", "");
            return false;
        }

        addStep(out.steps, ++step,
            xVar + " durch Rueckeinsetzen berechnen",
            xVar + " = (" + ratToStr(eq1.c) + " - " + ratToStr(eq1.b) + "*" + ratToStr(out.y) + ") / " + ratToStr(eq1.a) + " = " + ratToStr(out.x),
            "addition");
    } else {
        setLinearError(out.error, "", "Unerwarteter degenerierter Fall", "");
        return false;
    }

    out.ok = true;
    return true;
}

bool solveLinearSystem(const LinearSystem& sys, LinearSystemResult& out) {
    if (sys.first.a.isZero() || sys.first.b.isZero() ||
        sys.second.a.isZero() || sys.second.b.isZero()) {
        return solveBySubstitution(sys, out);
    }
    if (!sys.first.b.isZero() && !sys.second.b.isZero()) {
        return solveByEquating(sys, out);
    }
    return solveByAddition(sys, out);
}

}  // namespace axial
