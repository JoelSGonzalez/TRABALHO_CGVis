#ifndef GAME_OVER_SCREEN_H
#define GAME_OVER_SCREEN_H

#include <string>

struct GLFWwindow;

namespace GameOverScreen
{
    // dead == true  → show game over (red) with cause subtitle
    // dead == false → delegate to WinScreen::Render (green)
    void Render(GLFWwindow* window, bool dead, const std::string& cause);
    bool IsMenuButtonHovered(GLFWwindow* window);
}

#endif
