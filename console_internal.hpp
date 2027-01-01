#pragma once
#include "fun.hpp"
#include "graf.hpp"
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <type_traits>

namespace Console {
    // --- Общее состояние ---
    extern std::vector<std::wstring> buffer;
    extern std::vector<std::wstring> commandHistory;
    extern int historyIndex;

    extern std::wstring inputBuffer;
    extern int cursorPos;
    extern int selAnchor;

    extern int scrollOffset;
    extern bool isSelectingMouse;
    extern Graf::Selection historySel;
    extern bool isRunning;
    extern bool isRunningChild;

    extern bool isWaitingInput;
    extern bool inputReady;
    extern bool cancelRequested;

    const size_t MAX_BUFFER_LINES = 2000;

    // --- ToWString (шаблоны должны быть в заголовке) ---
    inline std::wstring ToWStringUnsigned(unsigned long long value) {
        if (value == 0) return L"0";
        std::wstring res;
        while (value > 0) {
            res.push_back((wchar_t)(L'0' + (value % 10)));
            value /= 10;
        }
        std::reverse(res.begin(), res.end());
        return res;
    }

    template <typename T>
    inline typename std::enable_if<std::is_unsigned<T>::value, std::wstring>::type
    ToWString(T value) {
        return ToWStringUnsigned((unsigned long long)value);
    }

    template <typename T>
    inline typename std::enable_if<std::is_signed<T>::value, std::wstring>::type
    ToWString(T value) {
        if (value < 0) {
            unsigned long long mag = (unsigned long long)(-(value + 1)) + 1ULL;
            return L"-" + ToWStringUnsigned(mag);
        }
        return ToWStringUnsigned((unsigned long long)value);
    }

    // --- Ядро ---
    std::wstring GetPromptPrefix();
    int GetHistoryCapacity();
    void ScrollToBottom();
    void Redraw();
    void CopyToClipboard(const std::wstring& text);
    std::wstring GetFromClipboard();
    std::wstring GetSelectedHistoryText();
    void DeleteInputSelection();
    void InsertTextAtCursor(const std::wstring& str);
    std::wstring ExtractArgument(const std::wstring& rawArg);
    std::wstring ToLower(const std::wstring& str);

    // --- Файловая система ---
    std::wstring FormatSize(DWORD high, DWORD low);
    void ListDirectory();
    void SearchRecursive(const std::wstring& baseDir, const std::wstring& queryLower, int& foundCount);
    bool MoveToRecycleBin(const std::wstring& targetPath);

    // --- Процессы ---
    std::wstring GetExeDirectory();
    std::wstring BytesToWideConsole(const char* data, int len);
    std::string EncodeForChildInput(const std::wstring& wstr, bool isBatFile);
    void RunProcessWithCapture(const std::wstring& cmdLine, bool isBatFile);
    std::wstring FindPythonExecutable(bool useSystemPython);
    void ExecuteTargetFile(const std::wstring& target, bool useSystemPython);
    void RunCompilerTool(const std::wstring& toolName, const std::wstring& args, bool strict);
}