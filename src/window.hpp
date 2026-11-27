#pragma once

// include
#include "color.hpp"

#include <SDL2/SDL.h>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

class PixelWindow {
public:
    PixelWindow() = default;

    ~PixelWindow() {
        close();
    }

    PixelWindow(const PixelWindow&) = delete;
    PixelWindow& operator=(const PixelWindow&) = delete;

    bool init(std::uint32_t width = 1500, std::uint32_t height = 900, const char* title = "Pixel") {
        close();

        if (width == 0 || height == 0 ||
            width > static_cast<std::uint32_t>(std::numeric_limits<int>::max() / 4) ||
            height > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            static_cast<std::size_t>(width) >
                std::numeric_limits<std::size_t>::max() / static_cast<std::size_t>(height)) {
            std::cerr << "Invalid window dimensions\n";
            return false;
        }

        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            std::cerr << "Could not initialize SDL: " << SDL_GetError() << '\n';
            return false;
        }
        sdlInitialized_ = true;

        window_ = SDL_CreateWindow(
            title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            static_cast<int>(width), static_cast<int>(height), SDL_WINDOW_RESIZABLE);
        if (window_ == nullptr) {
            std::cerr << "Could not create SDL window: " << SDL_GetError() << '\n';
            close();
            return false;
        }

        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
        if (renderer_ == nullptr) {
            renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
        }
        if (renderer_ == nullptr) {
            std::cerr << "Could not create SDL renderer: " << SDL_GetError() << '\n';
            close();
            return false;
        }

        texture_ = SDL_CreateTexture(
            renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
            static_cast<int>(width), static_cast<int>(height));
        if (texture_ == nullptr) {
            std::cerr << "Could not create SDL texture: " << SDL_GetError() << '\n';
            close();
            return false;
        }

        width_ = width;
        height_ = height;
        pixelBuffer_.assign(static_cast<std::size_t>(width) * height, 0xFF000000);
        return true;
    }

    bool setPixel(std::uint32_t x, std::uint32_t y, std::uint32_t color) {
        if (!isReady() || x >= width_ || y >= height_) {
            return false;
        }

        pixelBuffer_[static_cast<std::size_t>(y) * width_ + x] =
            0xFF000000 | (color & 0x00FFFFFF);
        return true;
    }

    bool render() {
        if (!isReady()) {
            return false;
        }

        if (SDL_UpdateTexture(texture_, nullptr, pixelBuffer_.data(),
                              static_cast<int>(width_ * sizeof(std::uint32_t))) != 0) {
            std::cerr << "Could not update SDL texture: " << SDL_GetError() << '\n';
            return false;
        }
        if (SDL_RenderClear(renderer_) != 0 ||
            SDL_RenderCopy(renderer_, texture_, nullptr, nullptr) != 0) {
            std::cerr << "Could not render SDL window: " << SDL_GetError() << '\n';
            return false;
        }

        SDL_RenderPresent(renderer_);
        return true;
    }

    bool wait() {
        if (!isReady()) {
            return false;
        }

        SDL_Event event{};
        while (SDL_WaitEvent(&event) != 0) {
            if (event.type == SDL_QUIT ||
                (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                return true;
            }

            if (event.type == SDL_WINDOWEVENT &&
                (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
                 event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                 event.window.event == SDL_WINDOWEVENT_RESTORED) &&
                !render()) {
                return false;
            }
        }

        std::cerr << "Could not wait for SDL window events: " << SDL_GetError() << '\n';
        return false;
    }

    void close() {
        if (texture_ != nullptr) {
            SDL_DestroyTexture(texture_);
            texture_ = nullptr;
        }
        if (renderer_ != nullptr) {
            SDL_DestroyRenderer(renderer_);
            renderer_ = nullptr;
        }
        if (window_ != nullptr) {
            SDL_DestroyWindow(window_);
            window_ = nullptr;
        }
        if (sdlInitialized_) {
            SDL_Quit();
            sdlInitialized_ = false;
        }

        pixelBuffer_.clear();
        width_ = 0;
        height_ = 0;
    }

private:
    bool isReady() const {
        return window_ != nullptr && renderer_ != nullptr && texture_ != nullptr;
    }

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    std::vector<std::uint32_t> pixelBuffer_;
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    bool sdlInitialized_ = false;
};
