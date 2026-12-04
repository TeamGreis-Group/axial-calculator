// Axial Math Core — linear system normalization tests
#include "testkit.hpp"

#include "axial/linear_system.hpp"

using namespace axial;

namespace {

Rational r(int64_t n, int64_t d = 1) {
    Rational out;
    std::string err;
    if (!Rational::make(BigInt::fromInt64(n), BigInt::fromInt64(d), out, err)) {
        return Rational::zero();
    }
    return out;
}

}  // namespace

TEST(linear_system_normalizes_equation) {
    LinearEquation out;
    AxialError error;

    CHECK(normalizeLinearEquation(r(2), r(-3), r(7), out, error));
    CHECK_EQ_STR(out.a.toString(), "2");
    CHECK_EQ_STR(out.b.toString(), "-3");
    CHECK_EQ_STR(out.c.toString(), "7");
    CHECK(error.ok());
}

TEST(linear_system_normalizes_two_equations) {
    LinearSystem out;
    AxialError error;
    LinearEquation first{r(1), r(1), r(5)};
    LinearEquation second{r(2), r(-1), r(4)};

    CHECK(normalizeLinearSystem(first, second, out, error));
    CHECK_EQ_STR(out.first.a.toString(), "1");
    CHECK_EQ_STR(out.first.b.toString(), "1");
    CHECK_EQ_STR(out.first.c.toString(), "5");
    CHECK_EQ_STR(out.second.a.toString(), "2");
    CHECK_EQ_STR(out.second.b.toString(), "-1");
    CHECK_EQ_STR(out.second.c.toString(), "4");
    CHECK(out.inputMode == LinearInputMode::Exact);
}

TEST(linear_system_rejects_degenerate_equation) {
    LinearEquation out;
    AxialError error;

    CHECK(!normalizeLinearEquation(r(0), r(0), r(0), out, error));
    CHECK(error.kind == ErrorKind::Syntax);
    CHECK_EQ_STR(error.message, "Entartete Gleichung");
}

TEST(linear_system_rejects_inconsistent_equation) {
    LinearEquation out;
    AxialError error;

    CHECK(!normalizeLinearEquation(r(0), r(0), r(3), out, error));
    CHECK(error.kind == ErrorKind::Syntax);
    CHECK_EQ_STR(error.message, "Widersprüchliche Gleichung");
}
