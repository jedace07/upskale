#pragma once

#include <QImage>
#include <QSize>

namespace Upskale
{
// Resize an RGB888 or Grayscale8 image with a Lanczos filter. This reproduces Pillow's
// Image.resize(size, Image.Resampling.LANCZOS) byte for byte: the same weights, the
// same fixed-point rounding and the same horizontal-then-vertical passes
[[nodiscard]] QImage resizeLanczos(const QImage &image, QSize size);
}
