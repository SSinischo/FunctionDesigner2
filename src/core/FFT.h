#pragma once

#include <complex>
#include <vector>

namespace fd2
{

/** In-place radix-2 complex FFT. The inverse is unscaled (divide by size yourself). */
class FFT
{
public:
    explicit FFT (int size);

    int size() const noexcept { return n; }
    void transform (std::complex<double>* data, bool inverse) const;

private:
    int n;
    std::vector<int> bitReverse;
    std::vector<std::complex<double>> twiddles;
};

} // namespace fd2
