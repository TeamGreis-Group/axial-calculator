// Axial Math Core — linear equation system normalization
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

}  // namespace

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

}  // namespace axial
