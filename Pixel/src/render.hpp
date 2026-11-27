#pragma once

// include
#include "color.hpp"
#include "window.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

class PixelScreen {
public:
    PixelScreen() = default;

    ~PixelScreen() {
        close();
    }

    PixelScreen(const PixelScreen&) = delete;
    PixelScreen& operator=(const PixelScreen&) = delete;

    bool init(std::uint32_t width = 1500, std::uint32_t height = 900,
              const char* title = "Pixel") {
        close();

        if (std::getenv("DISPLAY") != nullptr ||
            std::getenv("WAYLAND_DISPLAY") != nullptr) {
            if (!window_.init(width, height, title)) {
                return false;
            }
            width_ = width;
            height_ = height;
            useWindow_ = true;
            return true;
        }

        return initFramebuffer();
    }

    bool setPixel(std::uint32_t x, std::uint32_t y, std::uint32_t color) {
        if (!isReady() || x >= width_ || y >= height_) {
            return false;
        }

        if (useWindow_) {
            return window_.setPixel(x, y, color);
        }

        const std::size_t offset =
            (static_cast<std::size_t>(y) + screenInfo_.yoffset) * fixedInfo_.line_length +
            (static_cast<std::size_t>(x) + screenInfo_.xoffset) * bytesPerPixel_;
        if (offset > mappingSize_ || bytesPerPixel_ > mappingSize_ - offset) {
            return false;
        }

        const std::uint32_t red = (color >> 16) & 0xFF;
        const std::uint32_t green = (color >> 8) & 0xFF;
        const std::uint32_t blue = color & 0xFF;
        const std::uint32_t packedColor =
            packChannel(red, screenInfo_.red) |
            packChannel(green, screenInfo_.green) |
            packChannel(blue, screenInfo_.blue);

        std::memcpy(static_cast<std::uint8_t*>(framebuffer_) + offset,
                    &packedColor, bytesPerPixel_);
        return true;
    }

    bool render() {
        if (!isReady()) {
            return false;
        }
        return useWindow_ ? window_.render() : true;
    }

    bool wait() {
        if (!isReady()) {
            return false;
        }
        if (useWindow_) {
            return window_.wait();
        }

        std::cout << "Press Enter to exit...\n";
        std::cin.get();
        return true;
    }

    void close() {
        useWindow_ = false;
        window_.close();
        width_ = 0;
        height_ = 0;

        if (framebuffer_ != nullptr && framebuffer_ != MAP_FAILED) {
            munmap(framebuffer_, mappingSize_);
        }
        framebuffer_ = nullptr;
        mappingSize_ = 0;

        if (fd_ != -1) {
            ::close(fd_);
            fd_ = -1;
        }

        bytesPerPixel_ = 0;
    }

    std::uint32_t width() const {
        return width_;
    }

    std::uint32_t height() const {
        return height_;
    }

private:
    bool initFramebuffer() {
        fd_ = open("/dev/fb0", O_RDWR);
        if (fd_ == -1) {
            std::perror("Could not open /dev/fb0");
            return false;
        }

        if (ioctl(fd_, FBIOGET_VSCREENINFO, &screenInfo_) == -1 ||
            ioctl(fd_, FBIOGET_FSCREENINFO, &fixedInfo_) == -1) {
            std::perror("Could not read framebuffer information");
            close();
            return false;
        }

        if (screenInfo_.bits_per_pixel == 0 ||
            screenInfo_.bits_per_pixel % 8 != 0 ||
            screenInfo_.bits_per_pixel > 32) {
            std::cerr << "Unsupported framebuffer pixel format\n";
            close();
            return false;
        }

        bytesPerPixel_ = screenInfo_.bits_per_pixel / 8;
        const std::size_t pixelsPerLine = fixedInfo_.line_length / bytesPerPixel_;
        const std::size_t visibleYEnd =
            static_cast<std::size_t>(screenInfo_.yoffset) + screenInfo_.yres;
        if (screenInfo_.xres == 0 || screenInfo_.yres == 0 ||
            fixedInfo_.line_length == 0 || fixedInfo_.smem_len == 0 ||
            screenInfo_.xoffset > pixelsPerLine ||
            screenInfo_.xres > pixelsPerLine - screenInfo_.xoffset ||
            visibleYEnd > fixedInfo_.smem_len / fixedInfo_.line_length) {
            std::cerr << "Invalid framebuffer dimensions or memory size\n";
            close();
            return false;
        }

        const auto validField = [bits = screenInfo_.bits_per_pixel](const fb_bitfield& field) {
            return field.length <= bits && field.offset <= bits - field.length;
        };
        if (!validField(screenInfo_.red) ||
            !validField(screenInfo_.green) ||
            !validField(screenInfo_.blue)) {
            std::cerr << "Framebuffer has invalid color channel information\n";
            close();
            return false;
        }

        mappingSize_ = fixedInfo_.smem_len;
        framebuffer_ = mmap(nullptr, mappingSize_, PROT_READ | PROT_WRITE,
                            MAP_SHARED, fd_, 0);
        if (framebuffer_ == MAP_FAILED) {
            framebuffer_ = nullptr;
            std::perror("Could not map framebuffer memory");
            close();
            return false;
        }

        width_ = screenInfo_.xres;
        height_ = screenInfo_.yres;
        return true;
    }

    static std::uint32_t packChannel(std::uint32_t value, const fb_bitfield& field) {
        if (field.length == 0) {
            return 0;
        }

        const std::uint64_t maxValue = (std::uint64_t{1} << field.length) - 1;
        const std::uint64_t scaled =
            (static_cast<std::uint64_t>(value) * maxValue + 127) / 255;
        return static_cast<std::uint32_t>(scaled << field.offset);
    }

    bool isReady() const {
        if (useWindow_) {
            return width_ != 0 && height_ != 0;
        }
        return fd_ != -1 && framebuffer_ != nullptr && framebuffer_ != MAP_FAILED;
    }

    PixelWindow window_;
    fb_var_screeninfo screenInfo_{};
    fb_fix_screeninfo fixedInfo_{};
    void* framebuffer_ = nullptr;
    std::size_t mappingSize_ = 0;
    int fd_ = -1;
    std::uint32_t bytesPerPixel_ = 0;
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    bool useWindow_ = false;
};
