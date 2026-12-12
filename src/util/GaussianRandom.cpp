#include "QtRocket/util/GaussianRandom.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace QtRocket
{

namespace
{

// SplitMix64 (Vigna's splitmix64.c).
constexpr std::uint64_t kGoldenGamma = 0x9e3779b97f4a7c15ULL;
constexpr std::uint64_t kMix1        = 0xbf58476d1ce4e5b9ULL;
constexpr std::uint64_t kMix2        = 0x94d049bb133111ebULL;
/// 2^-53: a double of 53 random bits is in [0, 1).
constexpr double kDoubleUnit = 0x1.0p-53;

// fdlibm 5.3, e_log.c: ln 2 in two parts (the upper one with 32 trailing zero bits), 2^54, and
// the coefficients of the polynomial, each with its bits as fdlibm gives them.
// NOLINTNEXTLINE(modernize-use-std-numbers): the upper part of ln 2, not ln 2 (fdlibm's ln2_hi)
constexpr double kLn2Hi    = 6.93147180369123816490e-01;  // 3fe62e42 fee00000
constexpr double kLn2Lo    = 1.90821492927058770002e-10;  // 3dea39ef 35793c76
constexpr double kTwo54    = 1.80143985094819840000e+16;  // 43500000 00000000
constexpr double kLg1      = 6.666666666666735130e-01;    // 3FE55555 55555593
constexpr double kLg2      = 3.999999999940941908e-01;    // 3FD99999 9997FA04
constexpr double kLg3      = 2.857142874366239149e-01;    // 3FD24924 94229359
constexpr double kLg4      = 2.222219843214978396e-01;    // 3FCC71C5 1D8E78AF
constexpr double kLg5      = 1.818357216161805012e-01;    // 3FC74664 96CB03DE
constexpr double kLg6      = 1.531383769920937332e-01;    // 3FC39A09 D078C69F
constexpr double kLg7      = 1.479819860511658591e-01;    // 3FC2F112 DF3E5244
constexpr double kOneThird = 0.33333333333333333;

/// The upper 32 bits of @p x as a signed number (fdlibm: __HI(x), an int).
[[nodiscard]] std::int32_t highWord(double x) noexcept
{
    return static_cast<std::int32_t>(
        static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(x) >> 32U));
}

/// The lower 32 bits of @p x (fdlibm: __LO(x)).
[[nodiscard]] std::uint32_t lowWord(double x) noexcept
{
    return static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(x) & 0xffffffffU);
}

/// @p x with its upper 32 bits replaced by @p high (fdlibm: __HI(x) = high).
[[nodiscard]] double withHighWord(double x, std::uint32_t high) noexcept
{
    return std::bit_cast<double>((static_cast<std::uint64_t>(high) << 32U) | lowWord(x));
}

/// log(2^k (1 + f)) for |f| < 2^-20, fdlibm's branch for an argument near a power of two.
[[nodiscard]] double logNearAPowerOfTwo(double f, std::int32_t k) noexcept
{
    const auto dk = static_cast<double>(k);
    if (f == 0.0)
    {
        if (k == 0)
        {
            return 0.0;
        }
        // dk*ln2_hi + dk*ln2_lo
        const double high = dk * kLn2Hi;
        const double low  = dk * kLn2Lo;
        return high + low;
    }
    // R = f*f*(0.5 - 0.33333333333333333*f)
    const double third  = kOneThird * f;
    const double factor = 0.5 - third;
    const double square = f * f;
    const double r      = square * factor;
    if (k == 0)
    {
        return f - r;
    }
    // dk*ln2_hi - ((R - dk*ln2_lo) - f)
    const double low     = dk * kLn2Lo;
    const double withLow = r - low;
    const double withF   = withLow - f;
    const double high    = dk * kLn2Hi;
    return high - withF;
}

/// The polynomial of fdlibm in z = s^2 and w = z^2: R = t2 + t1 with
/// t1 = w*(Lg2 + w*(Lg4 + w*Lg6)) and t2 = z*(Lg1 + w*(Lg3 + w*(Lg5 + w*Lg7))).
[[nodiscard]] double polynomial(double z, double w) noexcept
{
    const double w6 = w * kLg6;
    const double p4 = kLg4 + w6;
    const double w4 = w * p4;
    const double p2 = kLg2 + w4;
    const double t1 = w * p2;
    const double w7 = w * kLg7;
    const double p5 = kLg5 + w7;
    const double w5 = w * p5;
    const double p3 = kLg3 + w5;
    const double w3 = w * p3;
    const double p1 = kLg1 + w3;
    const double t2 = z * p1;
    return t2 + t1;
}

/// log(2^k (1 + f)) for |f| >= 2^-20 and 1 + f in [sqrt(2)/2, sqrt(2)), where @p hx is the
/// upper word of the mantissa of the argument (fdlibm's last part).
[[nodiscard]] double logOfReduced(double f, std::int32_t hx, std::int32_t k) noexcept
{
    const double       twoPlusF = 2.0 + f;
    const double       s        = f / twoPlusF;
    const auto         dk       = static_cast<double>(k);
    const double       z        = s * s;
    const std::int32_t i        = hx - 0x6147a;
    const double       w        = z * z;
    const std::int32_t j        = 0x6b851 - hx;
    const double       r        = polynomial(z, w);
    if ((i | j) > 0)
    {
        // hfsq = 0.5*f*f
        const double halfF = 0.5 * f;
        const double hfsq  = halfF * f;
        const double sum   = hfsq + r;
        const double sR    = s * sum;
        if (k == 0)
        {
            // f - (hfsq - s*(hfsq+R))
            const double rest = hfsq - sR;
            return f - rest;
        }
        // dk*ln2_hi - ((hfsq - (s*(hfsq+R) + dk*ln2_lo)) - f)
        const double low     = dk * kLn2Lo;
        const double withLow = sR + low;
        const double rest    = hfsq - withLow;
        const double withF   = rest - f;
        const double high    = dk * kLn2Hi;
        return high - withF;
    }
    const double difference = f - r;
    const double sR         = s * difference;
    if (k == 0)
    {
        // f - s*(f-R)
        return f - sR;
    }
    // dk*ln2_hi - ((s*(f-R) - dk*ln2_lo) - f)
    const double low     = dk * kLn2Lo;
    const double withLow = sR - low;
    const double withF   = withLow - f;
    const double high    = dk * kLn2Hi;
    return high - withF;
}

// fdlibm 5.3, s_expm1.c (1.5 04/04/22): its thresholds, ln 2 in the two parts of e_log.c, 1/ln 2,
// and the scaled coefficients Q1 to Q5 of its rational function, each with its bits as fdlibm
// gives them.
constexpr double kHuge       = 1.0e+300;
constexpr double kTiny       = 1.0e-300;
constexpr double kOThreshold = 7.09782712893383973096e+02;  // 0x40862E42 0xFEFA39EF
// NOLINTNEXTLINE(modernize-use-std-numbers): fdlibm's invln2, written as fdlibm writes it
constexpr double kInvLn2 = 1.44269504088896338700e+00;   // 0x3ff71547 0x652b82fe
constexpr double kQ1     = -3.33333333333331316428e-02;  // BFA11111 111110F4
constexpr double kQ2     = 1.58730158725481460165e-03;   // 3F5A01A0 19FE5585
constexpr double kQ3     = -7.93650757867487942473e-05;  // BF14CE19 9EAADBB7
constexpr double kQ4     = 4.00821782732936239552e-06;   // 3ED0CFCA 86E65239
constexpr double kQ5     = -2.01099218183624371326e-07;  // BE8AFDB7 6E09C32D

/// @p y with @p k added to its exponent (fdlibm: __HI(y) += (k<<20), an int addition to the
/// upper word, which wraps as two's complement here).
[[nodiscard]] double withExponentAdded(double y, std::int32_t k) noexcept
{
    const auto high = static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(y) >> 32U);
    return withHighWord(y, high + (static_cast<std::uint32_t>(k) << 20U));
}

/// The double whose upper word is @p high and whose lower word is 0 (fdlibm: t = one;
/// __HI(t) = high).
[[nodiscard]] double fromHighWord(std::uint32_t high) noexcept
{
    return std::bit_cast<double>(static_cast<std::uint64_t>(high) << 32U);
}

/// expm1 of the reduced argument @p x (|x| <= 0.5 ln 2 about, the reduction's correction @p c)
/// scaled back by 2^k: the part of fdlibm after "x is now in primary range".
[[nodiscard]] double expm1OfReduced(double x, double c, std::int32_t k) noexcept
{
    const double hfx = 0.5 * x;
    const double hxs = x * hfx;
    // r1 = one+hxs*(Q1+hxs*(Q2+hxs*(Q3+hxs*(Q4+hxs*Q5))))
    const double q5 = hxs * kQ5;
    const double p4 = kQ4 + q5;
    const double q4 = hxs * p4;
    const double p3 = kQ3 + q4;
    const double q3 = hxs * p3;
    const double p2 = kQ2 + q3;
    const double q2 = hxs * p2;
    const double p1 = kQ1 + q2;
    const double q1 = hxs * p1;
    const double r1 = 1.0 + q1;
    // t = 3.0-r1*hfx
    const double r1Hfx = r1 * hfx;
    const double t     = 3.0 - r1Hfx;
    // e = hxs*((r1-t)/(6.0 - x*t))
    const double numerator   = r1 - t;
    const double xt          = x * t;
    const double denominator = 6.0 - xt;
    const double quotient    = numerator / denominator;
    double       e           = hxs * quotient;
    if (k == 0)
    {
        // x - (x*e-hxs): c is 0
        const double xe   = x * e;
        const double rest = xe - hxs;
        return x - rest;
    }
    // e = (x*(e-c)-c); e -= hxs
    const double eMinusC = e - c;
    const double xeMinus = x * eMinusC;
    e                    = xeMinus - c;
    e -= hxs;
    if (k == -1)
    {
        // 0.5*(x-e)-0.5
        const double difference = x - e;
        const double half       = 0.5 * difference;
        return half - 0.5;
    }
    if (k == 1)
    {
        if (x < -0.25)
        {
            // -2.0*(e-(x+0.5))
            const double xHalf      = x + 0.5;
            const double difference = e - xHalf;
            return -2.0 * difference;
        }
        // one+2.0*(x-e)
        const double difference = x - e;
        const double twice      = 2.0 * difference;
        return 1.0 + twice;
    }
    if (k <= -2 || k > 56)
    {
        // Suffices to return exp(x)-1: y = one-(e-x), k added to y's exponent, y-one.
        const double difference = e - x;
        const double y          = 1.0 - difference;
        return withExponentAdded(y, k) - 1.0;
    }
    if (k < 20)
    {
        // t = 1-2^-k; y = t-(e-x), k added to y's exponent.
        const double oneMinus = fromHighWord(0x3ff00000U - (0x200000U >> static_cast<unsigned>(k)));
        const double difference = e - x;
        const double y          = oneMinus - difference;
        return withExponentAdded(y, k);
    }
    // t = 2^-k; y = x-(e+t); y += one, k added to y's exponent.
    const double power = fromHighWord(static_cast<std::uint32_t>(0x3ff - k) << 20U);
    const double sum   = e + power;
    double       y     = x - sum;
    y += 1.0;
    return withExponentAdded(y, k);
}

/// The argument x of fdlibm's expm1 reduced to r with x = k ln 2 + r, |r| <= 0.5 ln 2 about, and
/// c the rounding error of r.
struct Expm1Reduction
{
    double       r;
    double       c;
    std::int32_t k;
};

/// fdlibm's argument reduction of @p x, |x| > 0.5 ln 2, whose upper word of |x| is @p hx.
[[nodiscard]] Expm1Reduction reducedExpm1Argument(double x, std::uint32_t hx,
                                                  bool negative) noexcept
{
    double       hi = 0;
    double       lo = 0;
    std::int32_t k  = 0;
    if (hx < 0x3ff0a2b2U)
    {
        // and |x| < 1.5 ln 2
        if (!negative)
        {
            hi = x - kLn2Hi;
            lo = kLn2Lo;
            k  = 1;
        }
        else
        {
            hi = x + kLn2Hi;
            lo = -kLn2Lo;
            k  = -1;
        }
    }
    else
    {
        // k = invln2*x+((xsb==0)?0.5:-0.5), truncated toward zero as C converts to int.
        const double scaled  = kInvLn2 * x;
        const double half    = negative ? -0.5 : 0.5;
        const double rounded = scaled + half;
        k                    = static_cast<std::int32_t>(rounded);
        const auto   t       = static_cast<double>(k);
        const double tHigh   = t * kLn2Hi;  // exact here
        hi                   = x - tHigh;
        lo                   = t * kLn2Lo;
    }
    const double r        = hi - lo;
    const double hiMinusR = hi - r;
    return {.r = r, .c = hiMinusR - lo, .k = k};
}

/// fdlibm's expm1 of @p x, |x| >= 56 ln 2, whose upper word of |x| is @p hx: NaN for NaN,
/// +infinity for +infinity and above the overflow threshold, -1 for -infinity and every
/// negative x, else the reduced argument's result.
[[nodiscard]] double expm1OfHuge(double x, std::uint32_t hx, bool negative) noexcept
{
    if (hx >= 0x7ff00000U)
    {
        if (((hx & 0xfffffU) | lowWord(x)) != 0)
        {
            return x + x;  // NaN
        }
        return negative ? -1.0 : x;  // exp(+-inf) - 1 = {inf, -1}
    }
    if (hx >= 0x40862e42U && x > kOThreshold)
    {
        // |x| >= 709.78... and x above the threshold: huge*huge, an overflow.
        return std::numeric_limits<double>::infinity();
    }
    if (negative && x + kTiny < 0.0)
    {
        // x < -56 ln 2: tiny - one, -1.0 with the inexact flag.
        return kTiny - 1.0;
    }
    const Expm1Reduction reduced = reducedExpm1Argument(x, hx, negative);
    return expm1OfReduced(reduced.r, reduced.c, reduced.k);
}

}  // namespace

std::uint64_t GaussianRandom::nextBits() noexcept
{
    m_state += kGoldenGamma;
    std::uint64_t z = m_state;
    z               = (z ^ (z >> 30U)) * kMix1;
    z               = (z ^ (z >> 27U)) * kMix2;
    return z ^ (z >> 31U);
}

double GaussianRandom::nextDouble() noexcept
{
    return static_cast<double>(nextBits() >> 11U) * kDoubleUnit;
}

double GaussianRandom::nextGaussian() noexcept
{
    if (m_haveNextGaussian)
    {
        m_haveNextGaussian = false;
        return m_nextGaussian;
    }
    double v1 = 0;
    double v2 = 0;
    double s  = 0;
    while (true)
    {
        // v = 2 * u - 1, the product apart (it is exact anyway); v1 is drawn first, as in Java.
        const double twice1  = 2 * nextDouble();
        v1                   = twice1 - 1;
        const double twice2  = 2 * nextDouble();
        v2                   = twice2 - 1;
        const double square1 = v1 * v1;
        const double square2 = v2 * v2;
        s                    = square1 + square2;
        // Java: do { ... } while (s >= 1 || s == 0); s is never NaN.
        if (s < 1 && s != 0)
        {
            break;
        }
    }
    const double multiplier = std::sqrt(-2 * strictLog(s) / s);
    m_nextGaussian          = v2 * multiplier;
    m_haveNextGaussian      = true;
    return v1 * multiplier;
}

double GaussianRandom::strictLog(double x) noexcept
{
    std::int32_t        hx = highWord(x);
    const std::uint32_t lx = lowWord(x);
    std::int32_t        k  = 0;
    if (hx < 0x00100000)
    {
        // x < 2^-1022
        if ((static_cast<std::uint32_t>(hx & 0x7fffffff) | lx) == 0)
        {
            return -std::numeric_limits<double>::infinity();  // log(+-0) = -inf
        }
        if (hx < 0)
        {
            return std::numeric_limits<double>::quiet_NaN();  // log(-#) = NaN
        }
        // A subnormal number: scale x up.
        k -= 54;
        x *= kTwo54;
        hx = highWord(x);
    }
    if (hx >= 0x7ff00000)
    {
        return x + x;
    }
    k += (hx >> 20) - 1023;
    hx &= 0x000fffff;
    const std::int32_t i = (hx + 0x95f64) & 0x100000;
    // Normalise x or x / 2 into [sqrt(2)/2, sqrt(2)).
    x = withHighWord(x, static_cast<std::uint32_t>(hx | (i ^ 0x3ff00000)));
    k += i >> 20;
    const double f = x - 1.0;
    if ((0x000fffff & (2 + hx)) < 3)
    {
        // |f| < 2^-20
        return logNearAPowerOfTwo(f, k);
    }
    return logOfReduced(f, hx, k);
}

double GaussianRandom::strictExpm1(double x) noexcept
{
    auto       hx       = static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(x) >> 32U);
    const bool negative = (hx & 0x80000000U) != 0;  // xsb, the sign bit of x
    hx &= 0x7fffffffU;                              // the upper word of |x|

    // Filter out huge and non-finite arguments.
    if (hx >= 0x4043687aU)
    {
        // |x| >= 56 ln 2
        return expm1OfHuge(x, hx, negative);
    }
    if (hx > 0x3fd62e42U)
    {
        // |x| > 0.5 ln 2: reduce the argument.
        const Expm1Reduction reduced = reducedExpm1Argument(x, hx, negative);
        return expm1OfReduced(reduced.r, reduced.c, reduced.k);
    }
    if (hx < 0x3c900000U)
    {
        // |x| < 2^-54: x, inexact when x != 0.
        const double t = kHuge + x;
        return x - (t - (kHuge + x));
    }
    return expm1OfReduced(x, 0.0, 0);
}

}  // namespace QtRocket
