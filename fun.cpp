#include "fun.hpp"
#include "graf.hpp"
#ifdef TARGET_XP
    #define _WIN32_WINNT 0x0500
    #define WINVER 0x0500
#endif
#include <windows.h>
#include <shellapi.h>
#include <vector>
#include <algorithm>
#include "bsc.hpp"
#include "console_internal.hpp"

namespace Graf {
    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
}

namespace Console {
    bool Start(int width, int height, const std::wstring& title) {
        if (!Graf::Init(width, height, title)) return false;
        isRunning = true;
        return true;
    }

    void Stop() {
        isRunning = false;
        Graf::Shutdown();
    }

    bool IsRunning() {
        return isRunning;
    }

    void ProcessCommand(const std::wstring& rawCmd) {
        cancelRequested = false;
        size_t firstChar = rawCmd.find_first_not_of(L" \t");
        if (firstChar == std::wstring::npos) return;

        std::wstring line = rawCmd.substr(firstChar);
        size_t spacePos = line.find_first_of(L" \t");

        std::wstring command;
        std::wstring arg;
        std::wstring rawTail;

        if (spacePos == std::wstring::npos) {
            command = line;
        } else {
            command = line.substr(0, spacePos);
            rawTail = line.substr(spacePos + 1);
            arg = ExtractArgument(rawTail);
        }

        if (command == L"помощь" || command == L"help") {
            Print(L"Доступные команды:");
            Print(L"  список | ls | dir              - показать всё в текущей папке");
            Print(L"  поиск 'текст' | find | search  - найти файлы и папки по имени (рекурсивно)");
            Print(L"  перейти 'путь' | cd            - сменить текущую папку");
            Print(L"  создать файл 'имя'             - создать пустой файл (create file)");
            Print(L"  создать папку 'имя'            - создать папку (create folder)");
            Print(L"  удалить 'имя' | delete | del   - переместить в Корзину (с подтверждением)");
            Print(L"  переименовать файл/папку 'имя' - переименовать файл или папку (rename / ren)");
            Print(L"  запустить 'файл' | run | start - запустить .exe, .bat, .py или открыть файл");
            Print(L"  запустить 'script.py' --path   - запустить .py через Python из PATH (не встроенный)");
            Print(L"  открыть 'файл' | open | edit   - открыть файл во встроенном редакторе");
            Print(L"  открыть 'файл' --новый        - открыть редактор в отдельном окне");
            Print(L"  g++ / gcc / windres            - запустить компилятор/ресурсник (обычный режим)");
            Print(L"  компиляция | compile           - то же, что g++");
            Print(L"  cgcc <аргументы>               - строго запустить gcc без своих флагов");
            Print(L"  cg++ <аргументы>               - строго запустить g++ без своих флагов");
            Print(L"  gcc-команда <аргументы>        - то же, что cgcc");
            Print(L"  g++-команда <аргументы>        - то же, что cg++");
            Print(L"  очистить | clear               - очистить экран консоли");
            Print(L"  выход | exit                   - закрыть консоль");
            Print(L"");
            Print(L"Примеры:");
            Print(L"  g++ main.cpp -o app.exe -O2");
            Print(L"  gcc -c test.c -o test.o");
            Print(L"  cgcc -E main.c -o main.i");
            Print(L"  cg++ main.cpp -o app.exe -std=c++17");
            Print(L"  windres res.rc -o res.o");
            Print(L"  запустить \"game.py\" --path");
            Print(L"");
            Print(L"Клавиши: Ctrl+C (стоп), Ctrl+Insert (копировать), Shift+Insert (вставить),");
            Print(L"         Ctrl+A (выделить всё), Стрелки (история/курсор), PgUp/PgDn, Колесо мыши.");
        }
        else if (command == L"очистить" || command == L"clear") {
            Clear();
        }
        else if (command == L"ls" || command == L"dir" || command == L"список") {
            ListDirectory();
        }
        else if (command == L"поиск" || command == L"search" || command == L"find") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите текст для поиска. Пример: поиск 'файлы эпштейна'");
                return;
            }
            std::wstring currentDir = GetCurrentDir();
            Print(L"Поиск '" + arg + L"' в " + currentDir + L"...");
            int foundCount = 0;
            SearchRecursive(currentDir, ToLower(arg), foundCount);

            if (cancelRequested) {
                Print(L"[Поиск остановлен пользователем. Найдено до остановки: " + ToWString(foundCount) + L"]");
                cancelRequested = false;
            } else if (foundCount == 0) {
                Print(L"Ничего не найдено.");
            } else {
                Print(L"Поиск завершён. Найдено объектов: " + ToWString(foundCount));
            }
        }
        else if (command == L"перейти" || command == L"cd") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите путь. Пример: перейти 'C:\\Users\\user\\game'");
                return;
            }
            if (SetCurrentDirectoryW(arg.c_str())) {
                Print(L"Текущая папка: " + GetCurrentDir());
            } else {
                Print(L"Ошибка: не удалось перейти по пути '" + arg + L"'");
            }
        }
        else if (command == L"создать" || command == L"create") {
            size_t subSpace = arg.find_first_of(L" \t");
            if (arg.empty() || subSpace == std::wstring::npos) {
                Print(L"Ошибка: укажите тип и имя. Пример: создать файл 'test.txt' или создать папку 'папка'");
                return;
            }

            std::wstring subType = arg.substr(0, subSpace);
            std::wstring targetName = ExtractArgument(arg.substr(subSpace + 1));

            if (targetName.empty()) {
                Print(L"Ошибка: укажите имя после типа (файл или папку).");
                return;
            }

            if (subType == L"файл" || subType == L"file") {
                HANDLE hFile = CreateFileW(
                    targetName.c_str(), GENERIC_WRITE, 0, nullptr,
                    CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr
                );
                if (hFile != INVALID_HANDLE_VALUE) {
                    CloseHandle(hFile);
                    Print(L"Файл создан: " + targetName);
                } else {
                    DWORD err = GetLastError();
                    if (err == ERROR_FILE_EXISTS) {
                        Print(L"Ошибка: файл '" + targetName + L"' уже существует.");
                    } else {
                        Print(L"Ошибка: не удалось создать файл '" + targetName + L"' (код " + ToWString(err) + L")");
                    }
                }
            } else if (subType == L"папку" || subType == L"папка" || subType == L"folder" || subType == L"dir") {
                if (CreateDirectoryW(targetName.c_str(), nullptr)) {
                    Print(L"Папка создана: " + targetName);
                } else {
                    DWORD err = GetLastError();
                    if (err == ERROR_ALREADY_EXISTS) {
                        Print(L"Ошибка: папка '" + targetName + L"' уже существует.");
                    } else {
                        Print(L"Ошибка: не удалось создать папку '" + targetName + L"' (код " + ToWString(err) + L")");
                    }
                }
            } else {
                Print(L"Ошибка: неизвестный тип '" + subType + L"'. Используйте 'файл' или 'папку'.");
            }
        }
        else if (command == L"удалить" || command == L"delete" || command == L"del") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите имя файла или папки. Пример: удалить 'test.txt'");
                return;
            }

            DWORD attrs = GetFileAttributesW(arg.c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES) {
                Print(L"Ошибка: '" + arg + L"' не найдено.");
                return;
            }

            Print(L"Переместить '" + arg + L"' в Корзину? Введите 'разрешить' или 'запретить' (allow / deny):");
            std::wstring answer = ExtractArgument(Input());

            if (answer == L"разрешить" || answer == L"allow" || answer == L"да" || answer == L"y") {
                if (MoveToRecycleBin(arg)) {
                    Print(L"Перемещено в Корзину: " + arg);
                } else {
                    Print(L"Ошибка: не удалось переместить '" + arg + L"' в Корзину.");
                }
            } else if (answer == L"запретить" || answer == L"deny" || answer == L"нет" || answer == L"n") {
                Print(L"Удаление отменено.");
            } else {
                Print(L"Неверный ответ. Удаление отменено.");
            }
        }
        else if (command == L"переименовать" || command == L"rename" || command == L"ren") {
            size_t subSpace = arg.find_first_of(L" \t");
            if (arg.empty() || subSpace == std::wstring::npos) {
                Print(L"Ошибка: укажите тип и имя. Пример: переименовать файл 'old.txt' или переименовать папку 'папка'");
                return;
            }

            std::wstring subType = arg.substr(0, subSpace);
            std::wstring oldName = ExtractArgument(arg.substr(subSpace + 1));

            if (oldName.empty()) {
                Print(L"Ошибка: укажите имя после типа (файл или папку).");
                return;
            }

            DWORD attrs = GetFileAttributesW(oldName.c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES) {
                Print(L"Ошибка: '" + oldName + L"' не найдено.");
                return;
            }

            bool isDir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (subType == L"файл" || subType == L"file") {
                if (isDir) {
                    Print(L"Ошибка: '" + oldName + L"' — это папка, а не файл.");
                    return;
                }
            } else if (subType == L"папку" || subType == L"папка" || subType == L"folder" || subType == L"dir") {
                if (!isDir) {
                    Print(L"Ошибка: '" + oldName + L"' — это файл, а не папка.");
                    return;
                }
            } else {
                Print(L"Ошибка: неизвестный тип '" + subType + L"'. Используйте 'файл' или 'папку'.");
                return;
            }

            Print(L"Введите новое имя для '" + oldName + L"' (или оставьте пустым для отмены):");
            std::wstring newName = ExtractArgument(Input());

            if (newName.empty()) {
                Print(L"Переименование отменено.");
                return;
            }

            if (MoveFileW(oldName.c_str(), newName.c_str())) {
                Print(L"Успешно переименовано в: " + newName);
            } else {
                DWORD err = GetLastError();
                if (err == ERROR_ALREADY_EXISTS || err == ERROR_FILE_EXISTS) {
                    Print(L"Ошибка: '" + newName + L"' уже существует.");
                } else {
                    Print(L"Ошибка: не удалось переименовать (код " + ToWString(err) + L").");
                }
            }
        }
        else if (command == L"запустить" || command == L"run" || command == L"start") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите имя файла. Пример: запустить 'script.py' или запустить 'game.exe'");
                return;
            }

            std::wstring target = rawTail;
            bool useSystemPython = false;

            size_t flagPos = target.find(L"--path");
            if (flagPos != std::wstring::npos) {
                useSystemPython = true;
                target = target.substr(0, flagPos);
            }

            target = ExtractArgument(target);
            if (target.empty()) {
                Print(L"Ошибка: не указан файл для запуска.");
                return;
            }

            ExecuteTargetFile(target, useSystemPython);
        }
        else if (command == L"открыть" || command == L"open" || command == L"cat" || command == L"edit") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите файл. Пример: открыть 'test.cpp' или открыть 'test.cpp' --новый");
                return;
            }
            bool openNew = (rawTail.find(L"--новый") != std::wstring::npos || rawTail.find(L"--new") != std::wstring::npos);
            std::wstring filePath = rawTail;
            size_t flagPos = filePath.find(L"--");
            if (flagPos != std::wstring::npos) filePath = filePath.substr(0, flagPos);
            filePath = ExtractArgument(filePath);

            if (openNew) {
                wchar_t exePath[MAX_PATH];
                GetModuleFileNameW(nullptr, exePath, MAX_PATH);
                std::wstring cmd = L"\"" + std::wstring(exePath) + L"\" --bsc-editor \"" + filePath + L"\"";
                STARTUPINFOW si = { sizeof(STARTUPINFOW) };
                PROCESS_INFORMATION pi = { 0 };
                std::vector<wchar_t> buf(cmd.begin(), cmd.end());
                buf.push_back(L'\0');
                if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                    CloseHandle(pi.hProcess);
                    CloseHandle(pi.hThread);
                    Print(L"Bobr Studio Code открыт в отдельном окне: " + filePath);
                }
            } else {
                BSC::OpenInline(filePath);
                Redraw();
            }
        }
        else if (command == L"cgcc" || command == L"gcc-команда" || command == L"gcc-cmd") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите аргументы для gcc. Пример: cgcc -E main.c -o main.i");
                return;
            }
            RunCompilerTool(L"gcc", rawTail, true);
        }
        else if (command == L"cg++" || command == L"g++-команда" || command == L"g++-cmd") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите аргументы для g++. Пример: cg++ main.cpp -o app.exe -O2");
                return;
            }
            RunCompilerTool(L"g++", rawTail, true);
        }
        else if (command == L"g++" || command == L"gcc" || command == L"windres" ||
                 command == L"компиляция" || command == L"compile") {
            if (arg.empty()) {
                Print(L"Ошибка: укажите файлы и флаги. Пример: g++ main.cpp -o app.exe -O2");
                return;
            }
            std::wstring tool = (command == L"компиляция" || command == L"compile") ? L"g++" : command;
            RunCompilerTool(tool, rawTail, false);
        }
        else if (command == L"выход" || command == L"exit") {
            isRunning = false;
        }
        else {
            Print(L"Неизвестная команда: '" + command + L"'. Введите 'помощь' или 'help'.");
        }
    }
}

LRESULT CALLBACK Graf::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (BSC::IsActive()) {
        return BSC::HandleMessage(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_KEYDOWN: {
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;

            if (ctrl && !shift && wParam == 'C') {
                Console::cancelRequested = true;
                return 0;
            }

            if (ctrl && !shift && wParam == VK_INSERT) {
                std::wstring histText = Console::GetSelectedHistoryText();
                if (!histText.empty()) {
                    Console::CopyToClipboard(histText);
                } else if (Console::isWaitingInput && Console::cursorPos != Console::selAnchor) {
                    int s = std::min(Console::cursorPos, Console::selAnchor);
                    int e = std::max(Console::cursorPos, Console::selAnchor);
                    Console::CopyToClipboard(Console::inputBuffer.substr(s, e - s));
                }
                return 0;
            }

            if (shift && !ctrl && wParam == VK_INSERT) {
                if (Console::isWaitingInput) {
                    std::wstring clip = Console::GetFromClipboard();
                    if (!clip.empty()) {
                        Console::InsertTextAtCursor(clip);
                        Console::Redraw();
                    }
                }
                return 0;
            }

            if (ctrl && wParam == 'A') {
                if (Console::isWaitingInput) {
                    Console::selAnchor = 0;
                    Console::cursorPos = (int)Console::inputBuffer.length();
                    Console::Redraw();
                }
                return 0;
            }

            if (wParam == VK_PRIOR) {
                int cap = Console::GetHistoryCapacity();
                Console::scrollOffset = std::max(0, Console::scrollOffset - cap);
                Console::Redraw();
                return 0;
            }
            if (wParam == VK_NEXT) {
                int cap = Console::GetHistoryCapacity();
                int maxScroll = std::max(0, (int)Console::buffer.size() - cap);
                Console::scrollOffset = std::min(maxScroll, Console::scrollOffset + cap);
                Console::Redraw();
                return 0;
            }

            if (!Console::isWaitingInput) return 0;

            if (wParam == VK_LEFT) {
                if (Console::cursorPos > 0) Console::cursorPos--;
                if (!shift) Console::selAnchor = Console::cursorPos;
                Console::ScrollToBottom();
                Console::Redraw();
                return 0;
            }
            if (wParam == VK_RIGHT) {
                if (Console::cursorPos < (int)Console::inputBuffer.length()) Console::cursorPos++;
                if (!shift) Console::selAnchor = Console::cursorPos;
                Console::ScrollToBottom();
                Console::Redraw();
                return 0;
            }
            if (wParam == VK_HOME) {
                Console::cursorPos = 0;
                if (!shift) Console::selAnchor = Console::cursorPos;
                Console::ScrollToBottom();
                Console::Redraw();
                return 0;
            }
            if (wParam == VK_END) {
                Console::cursorPos = (int)Console::inputBuffer.length();
                if (!shift) Console::selAnchor = Console::cursorPos;
                Console::ScrollToBottom();
                Console::Redraw();
                return 0;
            }

            if (wParam == VK_DELETE) {
                if (Console::cursorPos != Console::selAnchor) {
                    Console::DeleteInputSelection();
                } else if (Console::cursorPos < (int)Console::inputBuffer.length()) {
                    Console::inputBuffer.erase(Console::cursorPos, 1);
                }
                Console::ScrollToBottom();
                Console::Redraw();
                return 0;
            }

            if (wParam == VK_UP) {
                if (!Console::commandHistory.empty() && Console::historyIndex > 0) {
                    Console::historyIndex--;
                    Console::inputBuffer = Console::commandHistory[Console::historyIndex];
                    Console::cursorPos = (int)Console::inputBuffer.length();
                    Console::selAnchor = Console::cursorPos;
                    Console::ScrollToBottom();
                    Console::Redraw();
                }
                return 0;
            }
            if (wParam == VK_DOWN) {
                if (!Console::commandHistory.empty()) {
                    if (Console::historyIndex < (int)Console::commandHistory.size() - 1) {
                        Console::historyIndex++;
                        Console::inputBuffer = Console::commandHistory[Console::historyIndex];
                    } else {
                        Console::historyIndex = (int)Console::commandHistory.size();
                        Console::inputBuffer.clear();
                    }
                    Console::cursorPos = (int)Console::inputBuffer.length();
                    Console::selAnchor = Console::cursorPos;
                    Console::ScrollToBottom();
                    Console::Redraw();
                }
                return 0;
            }
            return 0;
        }

        case WM_CHAR: {
            if (Console::isWaitingInput) {
                wchar_t ch = (wchar_t)wParam;
                if (ch == L'\r') {
                    Console::inputReady = true;
                } else if (ch == L'\b') {
                    if (Console::cursorPos != Console::selAnchor) {
                        Console::DeleteInputSelection();
                    } else if (Console::cursorPos > 0) {
                        Console::inputBuffer.erase(Console::cursorPos - 1, 1);
                        Console::cursorPos--;
                        Console::selAnchor = Console::cursorPos;
                    }
                    Console::ScrollToBottom();
                } else if (ch >= 32) {
                    std::wstring s(1, ch);
                    Console::InsertTextAtCursor(s);
                }
                Console::Redraw();
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            SetCapture(hwnd);
            Console::isSelectingMouse = true;
            Console::historySel.active = true;
            Graf::ScreenToTextPos(x, y, Console::buffer, Console::scrollOffset,
                                  Console::historySel.startLine, Console::historySel.startChar);
            Console::historySel.endLine = Console::historySel.startLine;
            Console::historySel.endChar = Console::historySel.startChar;
            Console::Redraw();
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (Console::isSelectingMouse) {
                int x = (int)(short)LOWORD(lParam);
                int y = (int)(short)HIWORD(lParam);
                Graf::ScreenToTextPos(x, y, Console::buffer, Console::scrollOffset,
                                      Console::historySel.endLine, Console::historySel.endChar);
                Console::Redraw();
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (Console::isSelectingMouse) {
                Console::isSelectingMouse = false;
                ReleaseCapture();
                if (Console::historySel.startLine == Console::historySel.endLine &&
                    Console::historySel.startChar == Console::historySel.endChar) {
                    Console::historySel.active = false;
                }
                Console::Redraw();
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int linesToScroll = (delta > 0) ? -3 : 3;
            int cap = Console::GetHistoryCapacity();
            int maxScroll = std::max(0, (int)Console::buffer.size() - cap);
            Console::scrollOffset = std::max(0, std::min(maxScroll, Console::scrollOffset + linesToScroll));
            Console::Redraw();
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            Console::Redraw();
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY: {
            Console::isRunning = false;
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}