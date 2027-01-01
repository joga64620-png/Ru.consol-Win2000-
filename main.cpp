#include "fun.hpp"
#include "bsc.hpp"
#include <windows.h>
#include <shellapi.h>

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2 && std::wstring(argv[1]) == L"--bsc-editor") {
        std::wstring file = (argc >= 3) ? argv[2] : L"";
        LocalFree(argv);
        return BSC::RunStandalone(file);
    }
    if (argv) LocalFree(argv);

    if (!Console::Start(800, 500, L"Ru consol 1.0")) {
        return 1;
    }

    Console::Print(L"Консоль готова к работе. Введите 'помощь' или 'help' для списка команд.\n");

    while (Console::IsRunning()) {
        std::wstring cmd = Console::Input();
        if (!Console::IsRunning()) break;
        Console::ProcessCommand(cmd);
    }

    Console::Stop();
    return 0;
}
