#pragma once

#include "color.hpp"
#include "render.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

struct PixelShape {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t color = Pixel::Color::RGB_WHITE;
    bool filled = true;
    std::uint32_t cornerRadius = 0;
    float roundness = 2.0f;
    float egg = 0.0f;
    bool smooth = false;
    std::uint32_t backgroundColor = Pixel::Color::RGB_BLACK;
};

namespace PixelObjDetail {

enum class ShapeKind {
    rectangle,
    ellipse,
    rounded
};

inline double clamp(double value, double minimum, double maximum) {
    return std::max(minimum, std::min(value, maximum));
}

inline bool contains(const PixelShape& shape, ShapeKind kind,
                     double px, double py, double inset) {
    const double left = static_cast<double>(shape.x) + inset;
    const double top = static_cast<double>(shape.y) + inset;
    const double width = static_cast<double>(shape.width) - inset * 2.0;
    const double height = static_cast<double>(shape.height) - inset * 2.0;
    if (width <= 0.0 || height <= 0.0 ||
        px < left || py < top || px >= left + width || py >= top + height) {
        return false;
    }

    if (kind == ShapeKind::rectangle) {
        return true;
    }

    if (kind == ShapeKind::rounded) {
        const double radius = std::min(
            static_cast<double>(shape.cornerRadius),
            std::min(width, height) / 2.0);
        const double centerX = clamp(px, left + radius, left + width - radius);
        const double centerY = clamp(py, top + radius, top + height - radius);
        const double dx = px - centerX;
        const double dy = py - centerY;
        return dx * dx + dy * dy <= radius * radius;
    }

    const double nx = (px - (left + width / 2.0)) / (width / 2.0);
    const double ny = (py - (top + height / 2.0)) / (height / 2.0);
    const double taper = clamp(static_cast<double>(shape.egg), -0.8, 0.8);
    const double horizontalScale = 1.0 + taper * ny;
    const double exponent = clamp(static_cast<double>(shape.roundness), 0.5, 8.0);
    return std::pow(std::abs(nx / horizontalScale), exponent) +
           std::pow(std::abs(ny), exponent) <= 1.0;
}

inline double coverage(const PixelShape& shape, ShapeKind kind,
                       std::int64_t x, std::int64_t y, double inset) {
    constexpr int samples = 4;
    int covered = 0;
    for (int sy = 0; sy < samples; ++sy) {
        for (int sx = 0; sx < samples; ++sx) {
            const double px = static_cast<double>(x) + (sx + 0.5) / samples;
            const double py = static_cast<double>(y) + (sy + 0.5) / samples;
            if (contains(shape, kind, px, py, inset)) {
                ++covered;
            }
        }
    }
    return static_cast<double>(covered) / (samples * samples);
}

inline std::uint32_t blend(std::uint32_t foreground, std::uint32_t background,
                           double foregroundCoverage) {
    const double backgroundCoverage = 1.0 - foregroundCoverage;
    const auto channel = [foregroundCoverage, backgroundCoverage](
                             std::uint32_t foregroundColor,
                             std::uint32_t backgroundColor) {
        return static_cast<std::uint32_t>(
            ((foregroundColor * foregroundCoverage) +
             (backgroundColor * backgroundCoverage)) + 0.5);
    };
    return (channel((foreground >> 16) & 0xFF, (background >> 16) & 0xFF) << 16) |
           (channel((foreground >> 8) & 0xFF, (background >> 8) & 0xFF) << 8) |
           channel(foreground & 0xFF, background & 0xFF);
}

inline bool draw(PixelScreen& screen, const PixelShape& shape, ShapeKind kind) {
    if (shape.width == 0 || shape.height == 0) {
        return false;
    }

    const std::int64_t left = shape.x;
    const std::int64_t top = shape.y;
    const std::int64_t right = left + shape.width;
    const std::int64_t bottom = top + shape.height;
    const std::int64_t startX = std::max<std::int64_t>(0, left);
    const std::int64_t startY = std::max<std::int64_t>(0, top);
    const std::int64_t endX = std::min<std::int64_t>(screen.width(), right);
    const std::int64_t endY = std::min<std::int64_t>(screen.height(), bottom);
    if (startX >= endX || startY >= endY) {
        return false;
    }

    for (std::int64_t y = startY; y < endY; ++y) {
        for (std::int64_t x = startX; x < endX; ++x) {
            const double outerCoverage = shape.smooth
                ? coverage(shape, kind, x, y, 0.0)
                : (contains(shape, kind, x + 0.5, y + 0.5, 0.0) ? 1.0 : 0.0);
            if (outerCoverage == 0.0) {
                continue;
            }

            double shapeCoverage = outerCoverage;
            if (!shape.filled) {
                const double innerCoverage = shape.smooth
                    ? coverage(shape, kind, x, y, 1.0)
                    : (contains(shape, kind, x + 0.5, y + 0.5, 1.0) ? 1.0 : 0.0);
                shapeCoverage = std::max(0.0, outerCoverage - innerCoverage);
                if (shapeCoverage == 0.0) {
                    continue;
                }
            }

            const std::uint32_t color = shape.smooth
                ? blend(shape.color, shape.backgroundColor, shapeCoverage)
                : shape.color;
            if (!screen.setPixel(static_cast<std::uint32_t>(x),
                                 static_cast<std::uint32_t>(y), color)) {
                return false;
            }
        }
    }
    return true;
}

} // namespace PixelObjDetail

inline bool rectangle(PixelScreen& screen, const PixelShape& shape) {
    return PixelObjDetail::draw(screen, shape, PixelObjDetail::ShapeKind::rectangle);
}

inline bool circle(PixelScreen& screen, const PixelShape& shape) {
    return PixelObjDetail::draw(screen, shape, PixelObjDetail::ShapeKind::ellipse);
}

inline bool rounded(PixelScreen& screen, const PixelShape& shape) {
    return PixelObjDetail::draw(screen, shape, PixelObjDetail::ShapeKind::rounded);
}
