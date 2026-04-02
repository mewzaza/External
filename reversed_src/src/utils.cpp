#include "utils.h"
#include <Windows.h>
#include <chrono>
#include <thread>

void clear_console() {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h == INVALID_HANDLE_VALUE) return;

    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(h, &csbi)) return;

    DWORD cells = csbi.dwSize.X * csbi.dwSize.Y;
    DWORD written;
    COORD origin = { 0, 0 };

    FillConsoleOutputCharacterA(h, ' ', cells, origin, &written);
    GetConsoleScreenBufferInfo(h, &csbi);
    FillConsoleOutputAttribute(h, csbi.wAttributes, cells, origin, &written);
    SetConsoleCursorPosition(h, origin);
}

void sleep_for_ns(int64_t duration_ns) {
    std::this_thread::sleep_for(std::chrono::nanoseconds(duration_ns));
}
