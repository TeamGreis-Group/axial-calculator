// Axial Math Core — linear equation system data model
#pragma once

#include <string>

#include "axial/errors.hpp"
#include "axial/rational.hpp"

namespace axial {

enum class LinearInputMode {
    Exact,
    Numerical,
};

struct LinearEquation {
    Rational a;
    Rational b;
    Rational c;

    bool isDegenerate() const { return a.isZero() && b.isZero(); }
};

struct LinearVariables {
    std::string first = "x";
    std::string second = "y";
};

struct LinearSystem {
    LinearEquation first;
    LinearEquation second;
    LinearVariables variables;
    LinearInputMode inputMode = LinearInputMode::Exact;
};

enum class LinearSystemStatus {
    Unique,
    NoSolution,
    InfiniteSolutions,
    NumericalUncertain,
};

struct LinearSystemResult {
    bool ok = false;
    LinearSystemStatus status = LinearSystemStatus::NumericalUncertain;
    AxialError error;
};

// Normalizes coefficients while preserving the exact rational values.
// Returns an error rather than throwing for invalid or degenerate systems.
bool normalizeLinearEquation(Rational a, Rational b, Rational c,
                             LinearEquation& out, AxialError& error);

bool normalizeLinearSystem(const LinearEquation& first,
                           const LinearEquation& second,
                           LinearSystem& out,
                           AxialError& error);

}  // namespace axial
