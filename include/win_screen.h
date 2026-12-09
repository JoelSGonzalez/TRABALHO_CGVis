#ifndef WIN_SCREEN_H
#define WIN_SCREEN_H

struct GLFWwindow;

namespace WinScreen
{
    void Render(GLFWwindow* window);
    bool IsMenuButtonHovered(GLFWwindow* window);
}

#endif
