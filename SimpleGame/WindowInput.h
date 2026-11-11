#pragma once
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include "Dependencies/glfw/include/GLFW/glfw3.h"

namespace platform
{
    constexpr unsigned char KeyUp = 1, KeyDown = 2, KeyLeft = 3, KeyRight = 4;

    // Keep the game's byte-key contract, including shifted punctuation used by the 3D test.
    inline unsigned char GameKey(int key, int modifiers)
    {
        bool shift = (modifiers & GLFW_MOD_SHIFT) != 0;
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        {
            return static_cast<unsigned char>('a' + key - GLFW_KEY_A);
        }
        if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
        {
            const char* shifted = ")!@#$%^&*(";
            return static_cast<unsigned char>(shift ? shifted[key - GLFW_KEY_0] : '0' + key - GLFW_KEY_0);
        }
        if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
        {
            return modifiers & GLFW_MOD_NUM_LOCK ? static_cast<unsigned char>('0' + key - GLFW_KEY_KP_0) : 0;
        }
        switch (key)
        {
        case GLFW_KEY_UP:
            return KeyUp;
        case GLFW_KEY_DOWN:
            return KeyDown;
        case GLFW_KEY_LEFT:
            return KeyLeft;
        case GLFW_KEY_RIGHT:
            return KeyRight;
        case GLFW_KEY_ESCAPE:
            return 27;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            return 13;
        case GLFW_KEY_TAB:
            return 9;
        case GLFW_KEY_BACKSPACE:
            return 8;
        case GLFW_KEY_DELETE:
            return 127;
        case GLFW_KEY_SPACE:
            return ' ';
        case GLFW_KEY_APOSTROPHE:
            return shift ? '"' : '\'';
        case GLFW_KEY_COMMA:
            return shift ? '<' : ',';
        case GLFW_KEY_MINUS:
            return shift ? '_' : '-';
        case GLFW_KEY_PERIOD:
            return shift ? '>' : '.';
        case GLFW_KEY_SLASH:
            return shift ? '?' : '/';
        case GLFW_KEY_SEMICOLON:
            return shift ? ':' : ';';
        case GLFW_KEY_EQUAL:
            return shift ? '+' : '=';
        case GLFW_KEY_LEFT_BRACKET:
            return shift ? '{' : '[';
        case GLFW_KEY_BACKSLASH:
            return shift ? '|' : '\\';
        case GLFW_KEY_RIGHT_BRACKET:
            return shift ? '}' : ']';
        case GLFW_KEY_GRAVE_ACCENT:
            return shift ? '~' : '`';
        case GLFW_KEY_KP_ADD:
            return '+';
        case GLFW_KEY_KP_SUBTRACT:
            return '-';
        case GLFW_KEY_KP_MULTIPLY:
            return '*';
        case GLFW_KEY_KP_DIVIDE:
            return '/';
        case GLFW_KEY_KP_EQUAL:
            return '=';
        case GLFW_KEY_KP_DECIMAL:
            return modifiers & GLFW_MOD_NUM_LOCK ? '.' : 0;
        default:
            return 0;
        }
    }
} // namespace platform
