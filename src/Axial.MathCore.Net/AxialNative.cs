using System.Runtime.InteropServices;
using System.Text.Json;

namespace Axial.MathCore.Net;

/// <summary>Native result of an evaluation (mirrors the C-ABI JSON).</summary>
public sealed class AxialResult
{
    public bool Ok { get; init; }
    public bool Exact { get; init; }
    public string Text { get; init; } = "";
    public double Approx { get; init; }
    public string Kind { get; init; } = "real";
    public int ParensFixed { get; init; }
    public string? ErrorKind { get; init; }
    public int ErrorPos { get; init; } = -1;
    public string? ErrorToken { get; init; }
    public string? ErrorMessage { get; init; }
    public string? ErrorHint { get; init; }
}

/// <summary>Result of a linear equation system solve.</summary>
public sealed class LinearSystemResult
{
    public bool Ok { get; init; }
    public int Status { get; init; }           // 0=Unique, 1=NoSolution, 2=Infinite, 3=Uncertain
    public string? X { get; init; }            // Solution x as string (exact rational)
    public string? Y { get; init; }            // Solution y as string (exact rational)
    public List<SolutionStep> Steps { get; init; } = new();
    public string? ErrorKind { get; init; }
    public int ErrorPos { get; init; }
    public string? ErrorToken { get; init; }
    public string? ErrorMessage { get; init; }
    public string? ErrorHint { get; init; }
}

/// <summary>A single step in the solution derivation.</summary>
public sealed class SolutionStep
{
    public int StepNumber { get; init; }
    public string Description { get; init; } = "";
    public string MathExpression { get; init; } = "";
    public string Method { get; init; } = "";   // "substitution" | "equating" | "addition"
}

/// <summary>Polynomial root information.</summary>
public sealed class PolynomialRoot
{
    public string Exact { get; init; } = "";           // Exact rational string
    public double ApproxReal { get; init; }            // Approximate real part
    public double ApproxImag { get; init; }            // Approximate imaginary part
    public bool IsExactRational { get; init; }         // True if exact rational root
    public int Multiplicity { get; init; } = 1;        // Root multiplicity
}

/// <summary>Polynomial factorization result.</summary>
public sealed class PolynomialFactor
{
    public string Expr { get; init; } = "";            // Factor expression
    public int Multiplicity { get; init; } = 1;        // Multiplicity
}

/// <summary>Polynomial operation result.</summary>
public sealed class PolynomialResult
{
    public bool Ok { get; init; }
    public List<PolynomialRoot> Roots { get; init; } = new();
    public string? Expr { get; init; }                 // For derivative/integral
    public List<PolynomialFactor> Factors { get; init; } = new();
    public string? ErrorKind { get; init; }
    public string? ErrorMessage { get; init; }
    public string? ErrorHint { get; init; }
}

public enum AxialAngleMode { Deg, Rad, Gon }
public enum LinearSolveMethod { Auto, Substitution, Equating, Addition }

public static class AxialNative
{
    private const string DllName = "axial_mathcore_dll.dll";

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_eval(IntPtr text, IntPtr optionsJson);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
    private static extern void axial_free(IntPtr p);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr axial_version();

    // Linear system solvers
    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_solve_linear_system(
        IntPtr eq1, IntPtr eq2, IntPtr xVar, IntPtr yVar, IntPtr method);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_solve_substitution(
        IntPtr eq1, IntPtr eq2, IntPtr xVar, IntPtr yVar);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_solve_equating(
        IntPtr eq1, IntPtr eq2, IntPtr xVar, IntPtr yVar);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_solve_addition(
        IntPtr eq1, IntPtr eq2, IntPtr xVar, IntPtr yVar);

    // Polynomial operations
    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_poly_roots(
        IntPtr coeffsJson, IntPtr var);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_poly_derivative(
        IntPtr coeffsJson, IntPtr var);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_poly_integral(
        IntPtr coeffsJson, IntPtr var);

    [DllImport(DllName, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr axial_poly_factor_squarefree(
        IntPtr coeffsJson, IntPtr var);

    /// <summary>Core version string, e.g. "0.1.0".</summary>
    public static string Version()
    {
        IntPtr p = axial_version();
        return p == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(p) ?? "";
    }

    /// <summary>Evaluates an expression. Never throws on bad input.</summary>
    public static AxialResult Eval(string text, AxialAngleMode angle,
                                   IReadOnlyDictionary<string, double>? variables = null)
    {
        string options = BuildOptions(angle, variables);
        IntPtr tp = Marshal.StringToCoTaskMemUTF8(text);
        IntPtr op = Marshal.StringToCoTaskMemUTF8(options);
        IntPtr res = IntPtr.Zero;
        try
        {
            res = axial_eval(tp, op);
            if (res == IntPtr.Zero)
                return Fail("Internal", -1, "", "Kern antwortete nicht", "");
            string json = Marshal.PtrToStringUTF8(res) ?? "";
            return Parse(json);
        }
        catch (DllNotFoundException)
        {
            return Fail("Internal", -1, "", "Mathe-Kern (axial_mathcore_dll.dll) nicht gefunden",
                        "Build der Kern-DLL prüfen.");
        }
        catch (EntryPointNotFoundException)
        {
            return Fail("Internal", -1, "", "Mathe-Kern-ABI passt nicht zur DLL", "");
        }
        finally
        {
            if (res != IntPtr.Zero) axial_free(res);
            Marshal.FreeCoTaskMem(tp);
            Marshal.FreeCoTaskMem(op);
        }
    }

    /// <summary>Solves a 2x2 linear system with the specified method.</summary>
    public static LinearSystemResult SolveLinearSystem(string eq1, string eq2,
                                                        LinearSolveMethod method = LinearSolveMethod.Auto,
                                                        string xVar = "x", string yVar = "y")
    {
        string methodStr = method switch
        {
            LinearSolveMethod.Substitution => "substitution",
            LinearSolveMethod.Equating => "equating",
            LinearSolveMethod.Addition => "addition",
            _ => "auto"
        };
        return SolveLinearSystemCore(eq1, eq2, xVar, yVar, methodStr);
    }

    /// <summary>Einsetzungsverfahren (Substitution Method) - Schritt für Schritt.</summary>
    public static LinearSystemResult SolveBySubstitution(string eq1, string eq2,
                                                          string xVar = "x", string yVar = "y")
        => SolveLinearSystemCore(eq1, eq2, xVar, yVar, "substitution");

    /// <summary>Gleichsetzungsverfahren (Equating Method) - Schritt für Schritt.</summary>
    public static LinearSystemResult SolveByEquating(string eq1, string eq2,
                                                      string xVar = "x", string yVar = "y")
        => SolveLinearSystemCore(eq1, eq2, xVar, yVar, "equating");

    /// <summary>Additionsverfahren / Eliminationsverfahren (Addition/Elimination Method) - Schritt für Schritt.</summary>
    public static LinearSystemResult SolveByAddition(string eq1, string eq2,
                                                      string xVar = "x", string yVar = "y")
        => SolveLinearSystemCore(eq1, eq2, xVar, yVar, "addition");

    private static LinearSystemResult SolveLinearSystemCore(string eq1, string eq2,
                                                             string xVar, string yVar,
                                                             string method)
    {
        IntPtr p1 = Marshal.StringToCoTaskMemUTF8(eq1);
        IntPtr p2 = Marshal.StringToCoTaskMemUTF8(eq2);
        IntPtr px = Marshal.StringToCoTaskMemUTF8(xVar);
        IntPtr py = Marshal.StringToCoTaskMemUTF8(yVar);
        IntPtr pm = Marshal.StringToCoTaskMemUTF8(method);
        IntPtr res = IntPtr.Zero;
        try
        {
            res = axial_solve_linear_system(p1, p2, px, py, pm);
            if (res == IntPtr.Zero)
                return LinearFail("Internal", -1, "", "Kern antwortete nicht", "");
            string json = Marshal.PtrToStringUTF8(res) ?? "";
            return ParseLinear(json);
        }
        catch (DllNotFoundException)
        {
            return LinearFail("Internal", -1, "", "Mathe-Kern (axial_mathcore_dll.dll) nicht gefunden", "");
        }
        catch (EntryPointNotFoundException)
        {
            return LinearFail("Internal", -1, "", "Mathe-Kern-ABI passt nicht zur DLL (neue Funktionen fehlen)", "");
        }
        finally
        {
            if (res != IntPtr.Zero) axial_free(res);
            Marshal.FreeCoTaskMem(p1);
            Marshal.FreeCoTaskMem(p2);
            Marshal.FreeCoTaskMem(px);
            Marshal.FreeCoTaskMem(py);
            Marshal.FreeCoTaskMem(pm);
        }
    }

    // ============================================================
    // POLYNOMIAL OPERATIONS
    // ============================================================

    /// <summary>
    /// Berechnet alle Nullstellen eines Polynoms mit rationalen Koeffizienten.
    /// Koeffizienten als JSON-Array: ["c0", "c1", "c2", ...] für c0 + c1*x + c2*x^2 + ...
    /// </summary>
    public static PolynomialResult GetRoots(List<string> coeffs, string var = "x")
    {
        string json = "[" + string.Join(",", coeffs.Select(c => "\"" + c + "\"")) + "]";
        return PolyCall(json, var, axial_poly_roots, ParsePolyRoots);
    }

    /// <summary>Berechnet die Ableitung eines Polynoms.</summary>
    public static PolynomialResult GetDerivative(List<string> coeffs, string var = "x")
    {
        string json = "[" + string.Join(",", coeffs.Select(c => "\"" + c + "\"")) + "]";
        return PolyCall(json, var, axial_poly_derivative, ParsePolyExpr);
    }

    /// <summary>Berechnet das unbestimmte Integral (Stammfunktion mit C=0).</summary>
    public static PolynomialResult GetIntegral(List<string> coeffs, string var = "x")
    {
        string json = "[" + string.Join(",", coeffs.Select(c => "\"" + c + "\"")) + "]";
        return PolyCall(json, var, axial_poly_integral, ParsePolyExpr);
    }

    /// <summary>Quadratfreie Faktorisierung (Square-free factorization).</summary>
    public static PolynomialResult GetSquareFreeFactorization(List<string> coeffs, string var = "x")
    {
        string json = "[" + string.Join(",", coeffs.Select(c => "\"" + c + "\"")) + "]";
        return PolyCall(json, var, axial_poly_factor_squarefree, ParsePolyFactors);
    }

    private delegate IntPtr PolyFunc(IntPtr coeffsJson, IntPtr var);

    private static PolynomialResult PolyCall(string coeffsJson, string var,
                                             PolyFunc func,
                                             Func<string, PolynomialResult> parser)
    {
        IntPtr pJson = Marshal.StringToCoTaskMemUTF8(coeffsJson);
        IntPtr pVar = Marshal.StringToCoTaskMemUTF8(var);
        IntPtr res = IntPtr.Zero;
        try
        {
            res = func(pJson, pVar);
            if (res == IntPtr.Zero)
                return PolyFail("Internal", "Kern antwortete nicht", "");
            string json = Marshal.PtrToStringUTF8(res) ?? "";
            return parser(json);
        }
        catch (DllNotFoundException)
        {
            return PolyFail("Internal", "Mathe-Kern (axial_mathcore_dll.dll) nicht gefunden", "");
        }
        catch (EntryPointNotFoundException)
        {
            return PolyFail("Internal", "Mathe-Kern-ABI passt nicht zur DLL (Polynom-Funktionen fehlen)", "");
        }
        finally
        {
            if (res != IntPtr.Zero) axial_free(res);
            Marshal.FreeCoTaskMem(pJson);
            Marshal.FreeCoTaskMem(pVar);
        }
    }

    private static AxialResult Fail(string kind, int pos, string token, string msg, string hint)
        => new() { Ok = false, ErrorKind = kind, ErrorPos = pos, ErrorToken = token, ErrorMessage = msg, ErrorHint = hint };

    private static LinearSystemResult LinearFail(string kind, int pos, string token, string msg, string hint)
        => new() { Ok = false, ErrorKind = kind, ErrorPos = pos, ErrorToken = token, ErrorMessage = msg, ErrorHint = hint };

    private static PolynomialResult PolyFail(string kind, string msg, string hint)
        => new() { Ok = false, ErrorKind = kind, ErrorMessage = msg, ErrorHint = hint };

    private static string BuildOptions(AxialAngleMode angle, IReadOnlyDictionary<string, double>? variables)
    {
        string mode = angle switch
        {
            AxialAngleMode.Deg => "deg",
            AxialAngleMode.Gon => "gon",
            _ => "rad"
        };
        if (variables is null || variables.Count == 0)
            return "{\"angle\":\"" + mode + "\"}";
        var sb = new System.Text.StringBuilder();
        sb.Append("{\"angle\":\"").Append(mode).Append("\",\"vars\":{");
        bool first = true;
        foreach (var kv in variables)
        {
            if (!first) sb.Append(',');
            first = false;
            sb.Append('"').Append(kv.Key).Append("\":").Append(kv.Value.ToString("R", System.Globalization.CultureInfo.InvariantCulture));
        }
        sb.Append("}}");
        return sb.ToString();
    }

    private static AxialResult Parse(string json)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            bool ok = root.TryGetProperty("ok", out JsonElement okEl) && okEl.GetBoolean();
            if (!ok)
            {
                JsonElement e = root.TryGetProperty("error", out JsonElement err) ? err : default;
                return Fail(
                    e.TryGetProperty("kind", out JsonElement k) ? k.GetString() ?? "ReadableFailure" : "ReadableFailure",
                    e.TryGetProperty("pos", out JsonElement p) ? p.GetInt32() : -1,
                    e.TryGetProperty("token", out JsonElement t) ? t.GetString() ?? "" : "",
                    e.TryGetProperty("message", out JsonElement m) ? m.GetString() ?? "" : "",
                    e.TryGetProperty("hint", out JsonElement h) ? h.GetString() ?? "" : "");
            }
            return new AxialResult
            {
                Ok = true,
                Exact = root.TryGetProperty("exact", out JsonElement ex) && ex.GetBoolean(),
                Text = root.TryGetProperty("text", out JsonElement tx) ? tx.GetString() ?? "" : "",
                Approx = root.TryGetProperty("approx", out JsonElement ap) ? ap.GetDouble() : 0.0,
                Kind = root.TryGetProperty("kind", out JsonElement kd) ? kd.GetString() ?? "real" : "real",
                ParensFixed = root.TryGetProperty("parensFixed", out JsonElement pf) ? pf.GetInt32() : 0
            };
        }
        catch (JsonException)
        {
            return Fail("Internal", -1, "", "Kern-Antwort nicht lesbar: " + json, "");
        }
    }

    private static LinearSystemResult ParseLinear(string json)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            bool ok = root.TryGetProperty("ok", out JsonElement okEl) && okEl.GetBoolean();

            var result = new LinearSystemResult
            {
                Ok = ok,
                Status = root.TryGetProperty("status", out JsonElement st) ? st.GetInt32() : 3,
                X = root.TryGetProperty("x", out JsonElement xx) ? xx.GetString() : "",
                Y = root.TryGetProperty("y", out JsonElement yy) ? yy.GetString() : "",
            };

            if (root.TryGetProperty("steps", out JsonElement stepsEl) && stepsEl.ValueKind == JsonValueKind.Array)
            {
                foreach (var step in stepsEl.EnumerateArray())
                {
                    result.Steps.Add(new SolutionStep
                    {
                        StepNumber = step.TryGetProperty("step", out JsonElement sn) ? sn.GetInt32() : 0,
                        Description = step.TryGetProperty("desc", out JsonElement sd) ? sd.GetString() ?? "" : "",
                        MathExpression = step.TryGetProperty("math", out JsonElement sm) ? sm.GetString() ?? "" : "",
                        Method = step.TryGetProperty("method", out JsonElement smt) ? smt.GetString() ?? "" : ""
                    });
                }
            }

            if (!ok && root.TryGetProperty("error", out JsonElement err))
            {
                result.ErrorKind = err.TryGetProperty("kind", out JsonElement k) ? k.GetString() : "Unknown";
                result.ErrorPos = err.TryGetProperty("pos", out JsonElement p) ? p.GetInt32() : -1;
                result.ErrorToken = err.TryGetProperty("token", out JsonElement t) ? t.GetString() : "";
                result.ErrorMessage = err.TryGetProperty("message", out JsonElement m) ? m.GetString() : "";
                result.ErrorHint = err.TryGetProperty("hint", out JsonElement h) ? h.GetString() : "";
            }

            return result;
        }
        catch (JsonException)
        {
            return LinearFail("Internal", -1, "", "Kern-Antwort nicht lesbar: " + json, "");
        }
    }

    private static PolynomialResult ParsePolyRoots(string json)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            bool ok = root.TryGetProperty("ok", out JsonElement okEl) && okEl.GetBoolean();

            var result = new PolynomialResult { Ok = ok };

            if (ok && root.TryGetProperty("roots", out JsonElement rootsEl) && rootsEl.ValueKind == JsonValueKind.Array)
            {
                foreach (var r in rootsEl.EnumerateArray())
                {
                    result.Roots.Add(new PolynomialRoot
                    {
                        Exact = r.TryGetProperty("exact", out JsonElement ex) ? ex.GetString() ?? "" : "",
                        ApproxReal = r.TryGetProperty("approxReal", out JsonElement ar) ? ar.GetDouble() : 0.0,
                        ApproxImag = r.TryGetProperty("approxImag", out JsonElement ai) ? ai.GetDouble() : 0.0,
                        IsExactRational = r.TryGetProperty("isExactRational", out JsonElement ier) && ier.GetBoolean(),
                        Multiplicity = r.TryGetProperty("multiplicity", out JsonElement mult) ? mult.GetInt32() : 1
                    });
                }
            }

            if (!ok)
            {
                if (root.TryGetProperty("error", out JsonElement err))
                {
                    result.ErrorKind = err.TryGetProperty("kind", out JsonElement k) ? k.GetString() : "Unknown";
                    result.ErrorMessage = err.TryGetProperty("message", out JsonElement m) ? m.GetString() : "";
                    result.ErrorHint = err.TryGetProperty("hint", out JsonElement h) ? h.GetString() : "";
                }
            }

            return result;
        }
        catch (JsonException)
        {
            return PolyFail("Internal", "Kern-Antwort nicht lesbar: " + json, "");
        }
    }

    private static PolynomialResult ParsePolyExpr(string json)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            bool ok = root.TryGetProperty("ok", out JsonElement okEl) && okEl.GetBoolean();

            var result = new PolynomialResult { Ok = ok, Expr = root.TryGetProperty("expr", out JsonElement ex) ? ex.GetString() : "" };

            if (!ok && root.TryGetProperty("error", out JsonElement err))
            {
                result.ErrorKind = err.TryGetProperty("kind", out JsonElement k) ? k.GetString() : "Unknown";
                result.ErrorMessage = err.TryGetProperty("message", out JsonElement m) ? m.GetString() : "";
                result.ErrorHint = err.TryGetProperty("hint", out JsonElement h) ? h.GetString() : "";
            }

            return result;
        }
        catch (JsonException)
        {
            return PolyFail("Internal", "Kern-Antwort nicht lesbar: " + json, "");
        }
    }

    private static PolynomialResult ParsePolyFactors(string json)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(json);
            JsonElement root = doc.RootElement;
            bool ok = root.TryGetProperty("ok", out JsonElement okEl) && okEl.GetBoolean();

            var result = new PolynomialResult { Ok = ok };

            if (ok && root.TryGetProperty("factors", out JsonElement factorsEl) && factorsEl.ValueKind == JsonValueKind.Array)
            {
                foreach (var f in factorsEl.EnumerateArray())
                {
                    result.Factors.Add(new PolynomialFactor
                    {
                        Expr = f.TryGetProperty("expr", out JsonElement ex) ? ex.GetString() ?? "" : "",
                        Multiplicity = f.TryGetProperty("multiplicity", out JsonElement mult) ? mult.GetInt32() : 1
                    });
                }
            }

            if (!ok && root.TryGetProperty("error", out JsonElement err))
            {
                result.ErrorKind = err.TryGetProperty("kind", out JsonElement k) ? k.GetString() : "Unknown";
                result.ErrorMessage = err.TryGetProperty("message", out JsonElement m) ? m.GetString() : "";
                result.ErrorHint = err.TryGetProperty("hint", out JsonElement h) ? h.GetString() : "";
            }

            return result;
        }
        catch (JsonException)
        {
            return PolyFail("Internal", "Kern-Antwort nicht lesbar: " + json, "");
        }
    }
}
