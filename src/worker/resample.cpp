#include "resample.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

namespace Upskale
{
namespace
{
// Pillow's fixed-point precision for 8-bit images, which leaves room for the sign and
// for weights above one
constexpr unsigned precisionBits = 32 - 8 - 2;
constexpr double fixedOne = 1U << precisionBits;
constexpr auto fixedHalf = static_cast<std::int32_t>(1U << (precisionBits - 1));

// Lanczos with three lobes, as Pillow defines it
constexpr double lanczosSupport = 3.0;

double sinc(double x)
{
    if (x == 0.0) {
        return 1.0;
    }
    x *= std::numbers::pi;
    return std::sin(x) / x;
}

double lanczos(double x)
{
    if (-lanczosSupport <= x && x < lanczosSupport) {
        return sinc(x) * sinc(x / lanczosSupport);
    }
    return 0.0;
}

// Fixed-point filter weights for every output position along one axis
struct Coefficients {
    int kernelSize = 0;
    // First input position and how many follow it, for each output position
    std::vector<int> first;
    std::vector<int> count;
    // kernelSize weights for each output position
    std::vector<std::int32_t> weights;

    [[nodiscard]] std::span<const std::int32_t> kernel(int output) const
    {
        return std::span(weights).subspan(static_cast<std::size_t>(output) * kernelSize, count[output]);
    }
};

// Pillow's precompute_coeffs() followed by normalize_coeffs_8bpc()
Coefficients precompute(int inputSize, int outputSize)
{
    const double scale = static_cast<double>(inputSize) / outputSize;

    // Shrinking widens the filter so every input pixel counts
    const double filterScale = std::max(scale, 1.0);
    const double support = lanczosSupport * filterScale;

    Coefficients result;
    result.kernelSize = (static_cast<int>(std::ceil(support)) * 2) + 1;
    result.first.resize(outputSize);
    result.count.resize(outputSize);
    result.weights.assign(static_cast<std::size_t>(outputSize) * result.kernelSize, 0);

    std::vector<double> kernel(result.kernelSize);
    for (int output = 0; output < outputSize; ++output) {
        const double center = (output + 0.5) * scale;

        // Pillow multiplies by the reciprocal, which can round differently than dividing
        const double reciprocal = 1.0 / filterScale;

        // Truncation toward zero, as the C casts in Pillow do
        // NOLINTBEGIN(bugprone-incorrect-roundings)
        const int first = std::max(static_cast<int>(center - support + 0.5), 0);
        const int count = std::min(static_cast<int>(center + support + 0.5), inputSize) - first;
        // NOLINTEND(bugprone-incorrect-roundings)

        std::ranges::fill(kernel, 0.0);
        double total = 0.0;
        for (int x = 0; x < count; ++x) {
            const double weight = lanczos((x + first - center + 0.5) * reciprocal);
            kernel[x] = weight;
            total += weight;
        }

        for (int x = 0; x < result.kernelSize; ++x) {
            const double normalized = (x < count && total != 0.0) ? kernel[x] / total : kernel[x];
            const double fixed = normalized * fixedOne;
            result.weights[(static_cast<std::size_t>(output) * result.kernelSize) + x] = static_cast<std::int32_t>(normalized < 0 ? fixed - 0.5 : fixed + 0.5);
        }
        result.first[output] = first;
        result.count[output] = count;
    }
    return result;
}

std::uint8_t clip8(std::int32_t value)
{
    // An arithmetic shift floors negative sums from the filter's lobes, as in Pillow
    return static_cast<std::uint8_t>(std::clamp(value >> precisionBits, 0, 255)); // NOLINT(bugprone-signed-bitwise)
}

// Resample every row to a new width
template<int Channels>
QImage resampleHorizontal(const QImage &input, int width)
{
    const Coefficients coefficients = precompute(input.width(), width);
    QImage output(width, input.height(), input.format());

    for (int y = 0; y < input.height(); ++y) {
        const std::uint8_t *source = input.constScanLine(y);
        std::uint8_t *target = output.scanLine(y);

        for (int x = 0; x < width; ++x) {
            const auto kernel = coefficients.kernel(x);
            const std::uint8_t *pixels = source + (static_cast<std::ptrdiff_t>(coefficients.first[x]) * Channels);

            for (int channel = 0; channel < Channels; ++channel) {
                std::int32_t sum = fixedHalf;
                for (std::size_t i = 0; i < kernel.size(); ++i) {
                    sum += pixels[(i * Channels) + channel] * kernel[i];
                }
                target[(x * Channels) + channel] = clip8(sum);
            }
        }
    }
    return output;
}

// Resample every column to a new height
template<int Channels>
QImage resampleVertical(const QImage &input, int height)
{
    const Coefficients coefficients = precompute(input.height(), height);
    QImage output(input.width(), height, input.format());
    const int rowBytes = input.width() * Channels;

    std::vector<const std::uint8_t *> rows;
    for (int y = 0; y < height; ++y) {
        const auto kernel = coefficients.kernel(y);
        rows.clear();
        for (std::size_t i = 0; i < kernel.size(); ++i) {
            rows.push_back(input.constScanLine(coefficients.first[y] + static_cast<int>(i)));
        }
        std::uint8_t *target = output.scanLine(y);

        for (int x = 0; x < rowBytes; ++x) {
            std::int32_t sum = fixedHalf;
            for (std::size_t i = 0; i < kernel.size(); ++i) {
                sum += rows[i][x] * kernel[i];
            }
            target[x] = clip8(sum);
        }
    }
    return output;
}

template<int Channels>
QImage resize(const QImage &image, QSize size)
{
    QImage result = image;
    if (size.width() != result.width()) {
        result = resampleHorizontal<Channels>(result, size.width());
    }
    if (size.height() != result.height()) {
        result = resampleVertical<Channels>(result, size.height());
    }
    return result;
}
}

QImage resizeLanczos(const QImage &image, QSize size)
{
    Q_ASSERT(image.format() == QImage::Format_RGB888 || image.format() == QImage::Format_Grayscale8);
    Q_ASSERT(!size.isEmpty());

    if (image.format() == QImage::Format_Grayscale8) {
        return resize<1>(image, size);
    }
    return resize<3>(image, size);
}
}
