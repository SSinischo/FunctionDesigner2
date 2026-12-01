#include "FFT.h"

#include <cassert>
#include <cmath>
#include <utility>

namespace fd2
{

FFT::FFT (int size) : n (size)
{
    assert (n > 0 && (n & (n - 1)) == 0);

    int bits = 0;
    while ((1 << bits) < n)
        ++bits;

    bitReverse.resize ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b)
            if (i & (1 << b))
                r |= 1 << (bits - 1 - b);
        bitReverse[(size_t) i] = r;
    }

    twiddles.resize ((size_t) (n / 2));
    const double twoPi = 6.28318530717958647692;
    for (int i = 0; i < n / 2; ++i)
        twiddles[(size_t) i] = std::polar (1.0, -twoPi * i / n);
}

void FFT::transform (std::complex<double>* data, bool inverse) const
{
    for (int i = 0; i < n; ++i)
    {
        const int r = bitReverse[(size_t) i];
        if (r > i)
            std::swap (data[i], data[r]);
    }

    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len / 2;
        const int step = n / len;

        for (int start = 0; start < n; start += len)
        {
            for (int k = 0; k < half; ++k)
            {
                auto w = twiddles[(size_t) (k * step)];
                if (inverse)
                    w = std::conj (w);

                const auto u = data[start + k];
                const auto v = data[start + k + half] * w;
                data[start + k] = u + v;
                data[start + k + half] = u - v;
            }
        }
    }
}

} // namespace fd2
