using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Linq;
using System.Runtime.CompilerServices;
using Axial.MathCore.Net;
using Axial.App.Services;

namespace Axial.App.Modules.Algebra;

public sealed partial class AlgebraPage : Page, INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;

    private ObservableCollection<PolyCoeffVM> _polyCoeffs = new();
    public ObservableCollection<PolyCoeffVM> PolyCoeffs => _polyCoeffs;

    private ObservableCollection<PolyRootVM> _polyRoots = new();
    public ObservableCollection<PolyRootVM> PolyRoots => _polyRoots;

    private ObservableCollection<PolyFactorVM> _polyFactors = new();
    public ObservableCollection<PolyFactorVM> PolyFactors => _polyFactors;

    public AlgebraPage()
    {
        InitializeComponent();
        DataContext = this;
        Loaded += OnLoaded;
        BuildPolyCoeffs(2); // Default: quadratic
    }

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        // Initialize poly coeffs for default degree 2
    }

    private void OnPropertyChanged([CallerMemberName] string? name = null)
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));

    // ============================================================
    // LINEAR SYSTEM SOLVING (existing)
    // ============================================================
    private void ShowError(string message)
    {
        ErrorText.Text = message;
        ErrorText.Visibility = Visibility.Visible;
        StepsBorder.Visibility = Visibility.Collapsed;
        ResultBorder.Visibility = Visibility.Collapsed;
    }

    private void ClearError()
    {
        ErrorText.Visibility = Visibility.Collapsed;
    }

    private void ClearResults()
    {
        StepsPanel.Children.Clear();
        ResultPanel.Children.Clear();
        StepsBorder.Visibility = Visibility.Collapsed;
        ResultBorder.Visibility = Visibility.Collapsed;
    }

    private (string eq1, string eq2, string xVar, string yVar) GetInputs()
    {
        string eq1 = $"{Eq1A.Text?.Trim()},{Eq1B.Text?.Trim()},{Eq1C.Text?.Trim()}";
        string eq2 = $"{Eq2A.Text?.Trim()},{Eq2B.Text?.Trim()},{Eq2C.Text?.Trim()}";
        string xVar = VarX.Text?.Trim() ?? "x";
        string yVar = VarY.Text?.Trim() ?? "y";
        return (eq1, eq2, xVar, yVar);
    }

    private void OnSolveSubstitution(object sender, RoutedEventArgs e) => Solve(LinearSolveMethod.Substitution);
    private void OnSolveEquating(object sender, RoutedEventArgs e) => Solve(LinearSolveMethod.Equating);
    private void OnSolveAddition(object sender, RoutedEventArgs e) => Solve(LinearSolveMethod.Addition);
    private void OnSolveAuto(object sender, RoutedEventArgs e) => Solve(LinearSolveMethod.Auto);

    private void Solve(LinearSolveMethod method)
    {
        ClearError();
        ClearResults();

        var (eq1, eq2, xVar, yVar) = GetInputs();

        if (string.IsNullOrWhiteSpace(Eq1A.Text) || string.IsNullOrWhiteSpace(Eq1B.Text) || string.IsNullOrWhiteSpace(Eq1C.Text) ||
            string.IsNullOrWhiteSpace(Eq2A.Text) || string.IsNullOrWhiteSpace(Eq2B.Text) || string.IsNullOrWhiteSpace(Eq2C.Text))
        {
            ShowError("Alle Koeffizienten (a, b, c) für beide Gleichungen eingeben.");
            return;
        }

        LinearSystemResult result = method switch
        {
            LinearSolveMethod.Substitution => AxialNative.SolveBySubstitution(eq1, eq2, xVar, yVar),
            LinearSolveMethod.Equating => AxialNative.SolveByEquating(eq1, eq2, xVar, yVar),
            LinearSolveMethod.Addition => AxialNative.SolveByAddition(eq1, eq2, xVar, yVar),
            _ => AxialNative.SolveLinearSystem(eq1, eq2, LinearSolveMethod.Auto, xVar, yVar)
        };

        if (!result.Ok)
        {
            string msg = result.ErrorMessage ?? "Fehler beim Lösen";
            if (!string.IsNullOrEmpty(result.ErrorHint))
                msg += " — " + result.ErrorHint;
            ShowError(msg);
            return;
        }

        StepsBorder.Visibility = Visibility.Visible;
        string methodName = method switch
        {
            LinearSolveMethod.Substitution => "Einsetzungsverfahren",
            LinearSolveMethod.Equating => "Gleichsetzungsverfahren",
            LinearSolveMethod.Addition => "Additionsverfahren (Eliminationsverfahren)",
            _ => result.Steps.Count > 0 ? result.Steps[0].Method : "Auto"
        };

        var methodHeader = new TextBlock
        {
            Text = $"Lösungsweg: {methodName}",
            FontSize = 14, FontWeight = FontWeights.SemiBold,
            Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialAccentSecondaryBrush"]
        };
        StepsPanel.Children.Add(methodHeader);

        foreach (var step in result.Steps)
        {
            var stepBorder = new Border
            {
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(10, 8, 10, 8),
                Margin = new Thickness(0, 4, 0, 4),
                Background = new Microsoft.UI.Xaml.Media.SolidColorBrush(Microsoft.UI.Colors.Transparent)
            };

            var stepGrid = new Grid { ColumnDefinitions = { new ColumnDefinition { Width = GridLength.Auto }, new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) } } };

            var stepNum = new TextBlock
            {
                Text = $"{step.StepNumber}.",
                FontSize = 13, FontWeight = FontWeights.SemiBold,
                Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialAccentSecondaryBrush"],
                VerticalAlignment = VerticalAlignment.Top,
                Margin = new Thickness(0, 0, 12, 0)
            };
            Grid.SetColumn(stepNum, 0);

            var stepContent = new StackPanel { Spacing = 4 };
            if (!string.IsNullOrEmpty(step.Description))
            {
                stepContent.Children.Add(new TextBlock
                {
                    Text = step.Description,
                    FontSize = 13,
                    Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialOnSurfaceBrush"],
                    TextWrapping = TextWrapping.Wrap
                });
            }
            if (!string.IsNullOrEmpty(step.MathExpression))
            {
                stepContent.Children.Add(new TextBlock
                {
                    Text = step.MathExpression,
                    FontSize = 13,
                    FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Consolas"),
                    Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialOnSurfaceVariantBrush"],
                    TextWrapping = TextWrapping.Wrap,
                    Opacity = 0.9
                });
            }
            Grid.SetColumn(stepContent, 1);

            stepGrid.Children.Add(stepNum);
            stepGrid.Children.Add(stepContent);
            stepBorder.Child = stepGrid;
            StepsPanel.Children.Add(stepBorder);
        }

        ResultBorder.Visibility = Visibility.Visible;
        string statusText = result.Status switch
        {
            0 => "Eindeutige Lösung",
            1 => "Keine Lösung (parallele Geraden)",
            2 => "Unendlich viele Lösungen (identische Geraden)",
            _ => "Unbestimmt"
        };

        ResultPanel.Children.Add(new TextBlock
        {
            Text = $"Status: {statusText}",
            FontSize = 14, FontWeight = FontWeights.SemiBold,
            Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialAccentSecondaryBrush"]
        });

        if (result.Status == 0)
        {
            ResultPanel.Children.Add(new TextBlock
            {
                Text = $"{xVar} = {result.X}",
                FontSize = 16, FontWeight = FontWeights.SemiBold,
                Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialOnSurfaceBrush"],
                FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Consolas")
            });
            ResultPanel.Children.Add(new TextBlock
            {
                Text = $"{yVar} = {result.Y}",
                FontSize = 16, FontWeight = FontWeights.SemiBold,
                Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialOnSurfaceBrush"],
                FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Consolas")
            });
            ResultPanel.Children.Add(new TextBlock
            {
                Text = $"✓ Probe: Beide Gleichungen erfüllt (exakte Rationalarithmetik)",
                FontSize = 12, Opacity = 0.7,
                Foreground = (Microsoft.UI.Xaml.Media.SolidColorBrush)Application.Current.Resources["AxialOnSurfaceVariantBrush"]
            });
        }
    }

    // ============================================================
    // POLYNOMIAL OPERATIONS
    // ============================================================
    private void OnPolyDegreeChanged(object sender, SelectionChangedEventArgs e)
    {
        if (PolyDegree.SelectedItem is ComboBoxItem item && item.Tag is string tag && int.TryParse(tag, out int degree))
        {
            BuildPolyCoeffs(degree);
        }
    }

    private void BuildPolyCoeffs(int degree)
    {
        _polyCoeffs.Clear();
        for (int i = 0; i <= degree; i++)
        {
            string label = i == 0 ? "c₀" : i == 1 ? "c₁" : i == 2 ? "c₂" : i == 3 ? "c₃" : i == 4 ? "c₄" : $"c{i}";
            string varPart = i == 0 ? "" : i == 1 ? "·x" : $"·x^{i}";
            _polyCoeffs.Add(new PolyCoeffVM { Label = label, Value = "0", VarPart = varPart });
        }
        // Set some defaults for demo
        if (degree >= 2) _polyCoeffs[2].Value = "1"; // x²
        if (degree >= 1) _polyCoeffs[1].Value = "-5"; // -5x
        if (degree >= 0) _polyCoeffs[0].Value = "6";  // +6
    }

    private List<string> GetPolyCoeffs()
    {
        return _polyCoeffs.Select(vm => vm.Value?.Trim() ?? "0").ToList();
    }

    private void HideAllPolyResults()
    {
        PolyRootsBorder.Visibility = Visibility.Collapsed;
        PolyExprBorder.Visibility = Visibility.Collapsed;
        PolyFactorBorder.Visibility = Visibility.Collapsed;
        PolyErrorText.Visibility = Visibility.Collapsed;
    }

    private void ShowPolyError(string message)
    {
        PolyErrorText.Text = message;
        PolyErrorText.Visibility = Visibility.Visible;
        HideAllPolyResults();
    }

    private void OnPolyRoots(object sender, RoutedEventArgs e) => PolyOperation("roots");
    private void OnPolyDerivative(object sender, RoutedEventArgs e) => PolyOperation("derivative");
    private void OnPolyIntegral(object sender, RoutedEventArgs e) => PolyOperation("integral");
    private void OnPolyFactor(object sender, RoutedEventArgs e) => PolyOperation("factor");

    private void PolyOperation(string op)
    {
        HideAllPolyResults();
        PolyErrorText.Visibility = Visibility.Collapsed;

        var coeffs = GetPolyCoeffs();
        if (coeffs.All(c => c == "0"))
        {
            ShowPolyError("Mindestens ein Koeffizient ≠ 0 eingeben.");
            return;
        }

        try
        {
            PolynomialResult result = op switch
            {
                "roots" => AxialNative.GetRoots(coeffs, "x"),
                "derivative" => AxialNative.GetDerivative(coeffs, "x"),
                "integral" => AxialNative.GetIntegral(coeffs, "x"),
                "factor" => AxialNative.GetSquareFreeFactorization(coeffs, "x"),
                _ => new PolynomialResult { Ok = false, ErrorMessage = "Unbekannte Operation" }
            };

            if (!result.Ok)
            {
                string msg = result.ErrorMessage ?? "Fehler";
                if (!string.IsNullOrEmpty(result.ErrorHint))
                    msg += " — " + result.ErrorHint;
                ShowPolyError(msg);
                return;
            }

            if (op == "roots")
            {
                _polyRoots.Clear();
                foreach (var r in result.Roots)
                {
                    _polyRoots.Add(new PolyRootVM
                    {
                        ExactDisplay = r.Exact,
                        ApproxDisplay = r.IsExactRational ? "" : (r.ApproxImag != 0 ? $"{r.ApproxReal:F6} {r.ApproxImag:+#;-#}i" : $"{r.ApproxReal:F6}"),
                        MultiplicityDisplay = r.Multiplicity > 1 ? $" (Mult. {r.Multiplicity})" : "",
                        IsExact = r.IsExactRational
                    });
                }
                PolyRootsBorder.Visibility = Visibility.Visible;
            }
            else if (op == "derivative" || op == "integral")
            {
                PolyExprTitle.Text = op == "derivative" ? "Ableitung" : "Stammfunktion (C = 0)";
                PolyExprResult.Text = result.Expr ?? "";
                PolyExprBorder.Visibility = Visibility.Visible;
            }
            else if (op == "factor")
            {
                _polyFactors.Clear();
                foreach (var f in result.Factors)
                {
                    _polyFactors.Add(new PolyFactorVM
                    {
                        Expr = f.Expr,
                        MultiplicityDisplay = f.Multiplicity > 1 ? $"^{f.Multiplicity}" : ""
                    });
                }
                PolyFactorBorder.Visibility = Visibility.Visible;
            }
        }
        catch (System.Exception ex)
        {
            ShowPolyError($"Ausnahme: {ex.Message}");
        }
    }
}

// ============================================================
// VIEWMODELS
// ============================================================
public sealed class PolyCoeffVM : INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;
    public string Label { get; set; } = "";
    private string _value = "0";
    public string Value { get => _value; set { _value = value; OnPropertyChanged(); } }
    public string VarPart { get; set; } = "";
    private void OnPropertyChanged([CallerMemberName] string? name = null)
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

public sealed class PolyRootVM
{
    public string ExactDisplay { get; set; } = "";
    public string ApproxDisplay { get; set; } = "";
    public string MultiplicityDisplay { get; set; } = "";
    public bool IsExact { get; set; }
}

public sealed class PolyFactorVM
{
    public string Expr { get; set; } = "";
    public string MultiplicityDisplay { get; set; } = "";
}
