#include "../include/pixel.hpp"

int main(void) {
    Pixel::Screen screen;
    if (!screen.init(1500, 900, "Pixel shapes")) {
        return 1;
    }

    Pixel::Shape rectangle;
    rectangle.x = 40;
    rectangle.y = 40;
    rectangle.width = 180;
    rectangle.height = 100;
    rectangle.color = Pixel::Color::RGB_RED;

    Pixel::Shape egg;
    egg.x = 280;
    egg.y = 40;
    egg.width = 130;
    egg.height = 170;
    egg.color = Pixel::Color::RGB_BLUE;
    egg.egg = 0.45f;
    egg.smooth = true;
    egg.backgroundColor = Pixel::Color::RGB_BLACK;

    Pixel::Shape rounded;
    rounded.x = 470;
    rounded.y = 40;
    rounded.width = 180;
    rounded.height = 100;
    rounded.color = Pixel::Color::RGB_GREEN;
    // smooth
    rounded.cornerRadius = 24;

    if (!Pixel::rectangle(screen, rectangle) ||
        !Pixel::circle(screen, egg) ||
        !Pixel::rounded(screen, rounded) ||
        !screen.render()) {
        return 1;
    }

    return screen.wait() ? 0 : 1;
}
