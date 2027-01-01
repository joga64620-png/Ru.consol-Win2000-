#include "console_internal.hpp"
#include <shellapi.h>

namespace Console {
    std::wstring GetExeDirectory() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring full(path);
        size_t pos = full.find_last_of(L"\\/");
        return (pos != std::wstring::npos) ? full.substr(0, pos) : L".";
    }

    std::wstring BytesToWideConsole(const char* data, int len) {
        if (len <= 0) return L"";
        int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, len, nullptr, 0);
        UINT codePage = CP_UTF8;
        if (wlen == 0) {
            codePage = CP_OEMCP;
            wlen = MultiByteToWideChar(codePage, 0, data, len, nullptr, 0);
        }
        if (wlen <= 0) return L"";
        std::wstring res(wlen, L'\0');
        MultiByteToWideChar(codePage, 0, data, len, &res[0], wlen);
        return res;
    }

    std::string EncodeForChildInput(const std::wstring& wstr, bool isBatFile) {
        if (wstr.empty()) return "";
        UINT cp = isBatFile ? CP_OEMCP : CP_UTF8;
        int len = WideCharToMultiByte(cp, 0, wstr.c_str(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
        if (len <= 0) return "";
        std::string res(len, '\0');
        WideCharToMultiByte(cp, 0, wstr.c_str(), (int)wstr.size(), &res[0], len, nullptr, nullptr);
        return res;
    }

    void RunProcessWithCapture(const std::wstring& cmdLine, bool isBatFile) {
        SECURITY_ATTRIBUTES sa = { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
        HANDLE hReadOut = nullptr, hWriteOut = nullptr;
        HANDLE hReadIn = nullptr, hWriteIn = nullptr;

        if (!CreatePipe(&hReadOut, &hWriteOut, &sa, 0) || !CreatePipe(&hReadIn, &hWriteIn, &sa, 0)) {
            if (hReadOut) CloseHandle(hReadOut);
            if (hWriteOut) CloseHandle(hWriteOut);
            Print(L"Ошибка: не удалось создать каналы ввода-вывода.");
            return;
        }
        SetHandleInformation(hReadOut, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(hWriteIn, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = { sizeof(STARTUPINFOW) };
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdOutput = hWriteOut;
        si.hStdError = hWriteOut;
        si.hStdInput = hReadIn;

        PROCESS_INFORMATION pi = { 0 };
        std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
        mutableCmd.push_back(L'\0');

        if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(hReadOut); CloseHandle(hWriteOut);
            CloseHandle(hReadIn); CloseHandle(hWriteIn);
            Print(L"Ошибка: не удалось запустить процесс (код " + ToWString(GetLastError()) + L").");
            return;
        }

        CloseHandle(hWriteOut);
        CloseHandle(hReadIn);

        inputBuffer.clear();
        cursorPos = 0;
        selAnchor = 0;
        isWaitingInput = true;
        inputReady = false;
        Redraw();

        std::wstring lineAcc;
        char chunk[512];

        while (isRunning) {
            Update();

            if (cancelRequested) {
                TerminateProcess(pi.hProcess, 1);
                Print(L"[Процесс остановлен пользователем (Ctrl+C)]");
                cancelRequested = false;
                break;
            }

            if (inputReady) {
                std::wstring userLine = inputBuffer;
                inputBuffer.clear();
                cursorPos = 0;
                selAnchor = 0;
                inputReady = false;

                if (!lineAcc.empty()) {
                    Print(lineAcc + userLine);
                    lineAcc.clear();
                } else {
                    Print(userLine);
                }

                std::string encoded = EncodeForChildInput(userLine + L"\r\n", isBatFile);
                DWORD written = 0;
                WriteFile(hWriteIn, encoded.data(), (DWORD)encoded.size(), &written, nullptr);
            }

            DWORD avail = 0;
            if (PeekNamedPipe(hReadOut, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                DWORD bytesRead = 0;
                DWORD toRead = (avail < sizeof(chunk)) ? avail : (DWORD)sizeof(chunk);
                if (ReadFile(hReadOut, chunk, toRead, &bytesRead, nullptr) && bytesRead > 0) {
                    std::wstring text = BytesToWideConsole(chunk, (int)bytesRead);
                    for (wchar_t ch : text) {
                        if (ch == L'\r') continue;
                        if (ch == L'\n') {
                            Print(lineAcc);
                            lineAcc.clear();
                        } else {
                            lineAcc += ch;
                        }
                    }
                    Redraw();
                }
            } else {
                DWORD waitRes = WaitForSingleObject(pi.hProcess, 15);
                if (waitRes == WAIT_OBJECT_0) {
                    while (PeekNamedPipe(hReadOut, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                        DWORD bytesRead = 0;
                        DWORD toRead = (avail < sizeof(chunk)) ? avail : (DWORD)sizeof(chunk);
                        if (ReadFile(hReadOut, chunk, toRead, &bytesRead, nullptr) && bytesRead > 0) {
                            std::wstring text = BytesToWideConsole(chunk, (int)bytesRead);
                            for (wchar_t ch : text) {
                                if (ch == L'\r') continue;
                                if (ch == L'\n') {
                                    Print(lineAcc);
                                    lineAcc.clear();
                                } else {
                                    lineAcc += ch;
                                }
                            }
                        }
                    }
                    break;
                }
            }
        }

        isWaitingInput = false;
        inputBuffer.clear();
        cursorPos = 0;
        selAnchor = 0;

        if (!lineAcc.empty()) Print(lineAcc);

        CloseHandle(hReadOut);
        CloseHandle(hWriteIn);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }

    std::wstring FindPythonExecutable(bool useSystemPython) {
        if (useSystemPython) return L"python";

        std::wstring exeDir = GetExeDirectory();

        std::wstring customPy = exeDir + L"\\libs\\pyton\\python.exe";
        if (GetFileAttributesW(customPy.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return L"\"" + customPy + L"\"";
        }

        std::wstring customPyAlt = exeDir + L"\\libs\\python\\python.exe";
        if (GetFileAttributesW(customPyAlt.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return L"\"" + customPyAlt + L"\"";
        }

        return L"python";
    }

    void ExecuteTargetFile(const std::wstring& target, bool useSystemPython) {
        DWORD attrs = GetFileAttributesW(target.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            Print(L"Ошибка: файл '" + target + L"' не найден.");
            return;
        }
        if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
            Print(L"Ошибка: '" + target + L"' является папкой. Используйте команду 'перейти'.");
            return;
        }

        std::wstring ext;
        size_t dotPos = target.find_last_of(L'.');
        if (dotPos != std::wstring::npos) ext = ToLower(target.substr(dotPos));

        if (ext == L".py") {
            std::wstring pyExe = FindPythonExecutable(useSystemPython);
            Print(L"Запуск Python: " + target +
                  (useSystemPython ? L" (из PATH)" : L" (встроенный)"));
            RunProcessWithCapture(pyExe + L" -u \"" + target + L"\"", false);
        }
        else if (ext == L".bat" || ext == L".cmd") {
            Print(L"Выполнение скрипта: " + target);
            RunProcessWithCapture(L"cmd.exe /c \"" + target + L"\"", true);
        }
        else if (ext == L".exe") {
            SHFILEINFOW sfi = { 0 };
            DWORD_PTR exeSubsys = SHGetFileInfoW(target.c_str(), 0, &sfi, sizeof(sfi), SHGFI_EXETYPE);
            if (exeSubsys != 0 && HIWORD(exeSubsys) == 0) {
                Print(L"Запуск консольной программы: " + target);
                RunProcessWithCapture(L"\"" + target + L"\"", false);
            } else {
                Print(L"Запуск программы: " + target);
                ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        }
        else {
            Print(L"Открытие файла: " + target);
            HINSTANCE res = ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if ((INT_PTR)res <= 32) {
                Print(L"Ошибка: не удалось открыть файл '" + target + L"'.");
            }
        }
    }

    void RunCompilerTool(const std::wstring& toolName, const std::wstring& args, bool strict) {
        std::wstring exeDir = GetExeDirectory();

        std::wstring binDir = exeDir + L"\\libs\\gcc\\bin";
        std::wstring toolPath = binDir + L"\\" + toolName + L".exe";

        if (GetFileAttributesW(toolPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
            binDir = exeDir + L"\\libs\\w64devkit\\bin";
            toolPath = binDir + L"\\" + toolName + L".exe";
        }

        if (GetFileAttributesW(toolPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
            toolPath = toolName + L".exe";
            binDir.clear();
        } else {
            toolPath = L"\"" + toolPath + L"\"";
        }

        std::wstring oldPath;
        if (!binDir.empty()) {
            DWORD pathLen = GetEnvironmentVariableW(L"PATH", nullptr, 0);
            if (pathLen > 0) {
                oldPath.resize(pathLen);
                GetEnvironmentVariableW(L"PATH", &oldPath[0], pathLen);
                if (!oldPath.empty() && oldPath.back() == L'\0') oldPath.pop_back();
            }
            std::wstring newPath = binDir + L";" + oldPath;
            SetEnvironmentVariableW(L"PATH", newPath.c_str());
        }

        std::wstring finalArgs = args;
        if (!strict && toolName == L"g++" && finalArgs.find(L"-std=") == std::wstring::npos) {
            finalArgs = L"-std=c++11 " + finalArgs;
        }

        std::wstring fullCmd = finalArgs.empty() ? toolPath : (toolPath + L" " + finalArgs);
        Print(L"Сборка: " + toolName + L" " + finalArgs);
        RunProcessWithCapture(fullCmd, false);

        if (!binDir.empty()) {
            SetEnvironmentVariableW(L"PATH", oldPath.c_str());
        }
    }
}