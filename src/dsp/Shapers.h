#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

// Kennlinien (Waveshaper) und ihre Stammfunktionen.
//
// Jede Kennlinie f(x) hat eine Stammfunktion F(x). Damit rechnet AdaaShaper
// "Antiderivative Anti-Aliasing" 1. Ordnung: statt f(x[n]) wird der Mittelwert von f
// zwischen x[n-1] und x[n] ausgegeben = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]).
// Das daempft das Aliasing harter Kennlinien (Hard Clip, Foldback) deutlich, zusaetzlich
// zum Oversampling. Nebenwirkung: 0,5 Samples Verzoegerung (auf der Oversampling-Rate).
//
// Alles in double: bei viel Drive werden die F-Werte gross, float waere zu ungenau.
namespace tekk::shape
{
    enum class Type
    {
        tanhSoft,     // weich, symmetrisch
        hardClip,     // hart auf +-1
        cubic,        // weicher Knick, haerter als tanh
        asymCubic,    // wie cubic, negative Seite frueher begrenzt -> gerade Obertoene
        triangleFold, // Foldback: faltet an +-1 linear zurueck
        sineFold,     // Wavefolder: sinusfoermig faltend
        rectify,      // Vollweg-Gleichrichter, auf 1 begrenzt (Oktave hoch)
        tubeAsym      // tanh mit eingebautem Arbeitspunkt (Roehre)
    };

    inline constexpr double asymNegScale = 0.6; // asymCubic: negative Seite begrenzt bei 0.6
    inline constexpr double tubeBias = 0.25;

    inline double logCosh (double x) noexcept
    {
        // stabil fuer grosse |x|
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - std::numbers::ln2;
    }

    inline double cubicF0 (double x) noexcept
    {
        if (x >= 1.0)  return 1.0;
        if (x <= -1.0) return -1.0;
        return 1.5 * (x - x * x * x / 3.0);
    }

    inline double cubicF1 (double x) noexcept
    {
        const double a = std::abs (x);
        if (a >= 1.0)
            return a - 0.375;
        const double x2 = x * x;
        return 1.5 * (0.5 * x2 - x2 * x2 / 12.0);
    }

    // Position im Foldback-Zyklus (Periode 4), u in [0, 4)
    inline double foldPhase (double x) noexcept
    {
        double u = std::fmod (x + 1.0, 4.0);
        if (u < 0.0)
            u += 4.0;
        return u;
    }

    // f(x)
    inline double f (Type t, double x) noexcept
    {
        switch (t)
        {
            case Type::tanhSoft: return std::tanh (x);
            case Type::hardClip: return std::clamp (x, -1.0, 1.0);
            case Type::cubic:    return cubicF0 (x);
            case Type::asymCubic:
                return x >= 0.0 ? cubicF0 (x) : asymNegScale * cubicF0 (x / asymNegScale);
            case Type::triangleFold:
            {
                const double u = foldPhase (x);
                return u < 2.0 ? u - 1.0 : 3.0 - u;
            }
            case Type::sineFold: return std::sin (0.5 * std::numbers::pi * x);
            case Type::rectify:  return std::min (std::abs (x), 1.0);
            case Type::tubeAsym: return std::tanh (x + tubeBias) - std::tanh (tubeBias);
        }
        return x;
    }

    // F(x), Stammfunktion von f (Konstante beliebig, aber stetig)
    inline double F (Type t, double x) noexcept
    {
        switch (t)
        {
            case Type::tanhSoft: return logCosh (x);
            case Type::hardClip:
            {
                const double a = std::abs (x);
                return a <= 1.0 ? 0.5 * x * x : a - 0.5;
            }
            case Type::cubic: return cubicF1 (x);
            case Type::asymCubic:
                return x >= 0.0 ? cubicF1 (x) : asymNegScale * asymNegScale * cubicF1 (x / asymNegScale);
            case Type::triangleFold:
            {
                const double u = foldPhase (x);
                return u < 2.0 ? 0.5 * u * u - u : 3.0 * u - 0.5 * u * u - 4.0;
            }
            case Type::sineFold: return -(2.0 / std::numbers::pi) * std::cos (0.5 * std::numbers::pi * x);
            case Type::rectify:
            {
                const double a = std::abs (x);
                return a <= 1.0 ? 0.5 * x * a : (x >= 0.0 ? 1.0 : -1.0) * (a - 0.5);
            }
            case Type::tubeAsym: return logCosh (x + tubeBias) - x * std::tanh (tubeBias);
        }
        return 0.5 * x * x;
    }

    // ADAA 1. Ordnung, Zustand pro Kanal.
    struct AdaaState
    {
        double x1 = 0.0;
        double F1 = 0.0;

        void reset (Type t) noexcept { x1 = 0.0; F1 = F (t, 0.0); }

        // Nach einem Kennlinienwechsel: F1 fuer die neue Kennlinie nachrechnen.
        void retarget (Type t) noexcept { F1 = F (t, x1); }

        double process (Type t, double x) noexcept
        {
            const double d  = x - x1;
            const double Fx = F (t, x);
            const double y  = std::abs (d) > 1.0e-6 ? (Fx - F1) / d
                                                    : f (t, 0.5 * (x + x1));
            x1 = x;
            F1 = Fx;
            return y;
        }
    };
}
