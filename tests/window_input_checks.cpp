#include "WindowInput.h"
#include <iostream>

int main()
{
    int failures = 0;
    auto expect = [&](int actual, int expected)
    {
        if (actual != expected)
        {
            std::cerr << "Key mapping mismatch: " << actual << " != " << expected << '\n';
            ++failures;
        }
    };
    for (int i = 0; i < 26; ++i)
    {
        expect(platform::GameKey(GLFW_KEY_A + i, 0), 'a' + i);
        expect(platform::GameKey(GLFW_KEY_A + i, GLFW_MOD_SHIFT | GLFW_MOD_CAPS_LOCK), 'a' + i);
    }
    const char* symbols = ")!@#$%^&*(";
    for (int i = 0; i < 10; ++i)
    {
        expect(platform::GameKey(GLFW_KEY_0 + i, 0), '0' + i);
        expect(platform::GameKey(GLFW_KEY_0 + i, GLFW_MOD_SHIFT), symbols[i]);
        expect(platform::GameKey(GLFW_KEY_KP_0 + i, GLFW_MOD_NUM_LOCK), '0' + i);
        expect(platform::GameKey(GLFW_KEY_KP_0 + i, 0), 0);
    }

    struct Example
    {
        int key, plain, shifted;
    };

    const Example punctuation[] = {{GLFW_KEY_COMMA, ',', '<'},
                                   {GLFW_KEY_PERIOD, '.', '>'},
                                   {GLFW_KEY_EQUAL, '=', '+'},
                                   {GLFW_KEY_MINUS, '-', '_'},
                                   {GLFW_KEY_SLASH, '/', '?'},
                                   {GLFW_KEY_SEMICOLON, ';', ':'},
                                   {GLFW_KEY_APOSTROPHE, '\'', '"'},
                                   {GLFW_KEY_BACKSLASH, '\\', '|'},
                                   {GLFW_KEY_LEFT_BRACKET, '[', '{'},
                                   {GLFW_KEY_RIGHT_BRACKET, ']', '}'},
                                   {GLFW_KEY_GRAVE_ACCENT, '`', '~'}};
    for (auto sample : punctuation)
    {
        expect(platform::GameKey(sample.key, 0), sample.plain);
        expect(platform::GameKey(sample.key, GLFW_MOD_SHIFT), sample.shifted);
    }
    expect(platform::GameKey(GLFW_KEY_ENTER, 0), 13);
    expect(platform::GameKey(GLFW_KEY_KP_ENTER, 0), 13);
    expect(platform::GameKey(GLFW_KEY_ESCAPE, 0), 27);
    expect(platform::GameKey(GLFW_KEY_SPACE, 0), ' ');
    expect(platform::GameKey(GLFW_KEY_TAB, 0), 9);
    expect(platform::GameKey(GLFW_KEY_KP_ADD, 0), '+');
    expect(platform::GameKey(GLFW_KEY_KP_SUBTRACT, 0), '-');
    expect(platform::GameKey(GLFW_KEY_UNKNOWN, 0), 0);
    expect(platform::GameKey(GLFW_KEY_LEFT_SHIFT, 0), 0);
    return failures ? 1 : 0;
}
