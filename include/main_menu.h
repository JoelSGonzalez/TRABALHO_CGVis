#ifndef MAIN_MENU_H
#define MAIN_MENU_H

struct GLFWwindow;

namespace MainMenu
{
    void Render(GLFWwindow* window);
    bool IsPlayButtonHovered(GLFWwindow* window);
}

#endif
