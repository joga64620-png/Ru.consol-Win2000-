#include "console_internal.hpp"
#include <algorithm>
#include <cwctype>

namespace Console {
    std::vector<std::wstring> buffer;
    std::vector<std::wstring> commandHistory;
    int historyIndex = -1;

    std::wstring inputBuffer;
    int cursorPos = 0;
    int selAnchor = 0;

    int scrollOffset = 0;
    bool isSelectingMouse = false;
    Graf::Selection historySel;
    bool isRunning = false;
    bool isRunningChild = false;

    bool isWaitingInput = false;
    bool inputReady = false;
    bool cancelRequested = false;

    static void TrimBuffer() {
        while (buffer.size() > MAX_BUFFER_LINES) {
            buffer.erase(buffer.begin());
        }
    }

    std::wstring GetPromptPrefix() {
        return isRunningChild ? L"> " : (L">" + GetCurrentDir() + L": ");
    }

    int GetHistoryCapacity() {
        int maxL = Graf::GetMaxLines();
        return isWaitingInput ? std::max(1, maxL - 1) : maxL;
    }

    void ScrollToBottom() {
        int cap = GetHistoryCapacity();
        scrollOffset = std::max(0, (int)buffer.size() - cap);
    }

    void Redraw() {
        int selStart = std::min(cursorPos, selAnchor);
        int selEnd = std::max(cursorPos, selAnchor);
        Graf::Render(
            buffer,
            GetPromptPrefix(),
            inputBuffer,
            cursorPos,
            selStart,
            selEnd,
            isWaitingInput,
            scrollOffset,
            historySel
        );
    }

    void CopyToClipboard(const std::wstring& text) {
        if (text.empty() || !OpenClipboard(nullptr)) return;
        EmptyClipboard();
        size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (hMem) {
            memcpy(GlobalLock(hMem), text.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        CloseClipboard();
    }

    std::wstring GetFromClipboard() {
        std::wstring result;
        if (!OpenClipboard(nullptr)) return result;
        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (hData) {
            wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
            if (pszText) {
                result = pszText;
                GlobalUnlock(hData);
            }
        }
        CloseClipboard();
        result.erase(std::remove(result.begin(), result.end(), L'\r'), result.end());
        std::replace(result.begin(), result.end(), L'\n', L' ');
        return result;
    }

    std::wstring GetSelectedHistoryText() {
        if (!historySel.active || buffer.empty()) return L"";
        int sL = historySel.startLine, sC = historySel.startChar;
        int eL = historySel.endLine, eC = historySel.endChar;
        if (sL > eL || (sL == eL && sC > eC)) {
            std::swap(sL, eL);
            std::swap(sC, eC);
        }
        sL = std::max(0, std::min(sL, (int)buffer.size() - 1));
        eL = std::max(0, std::min(eL, (int)buffer.size() - 1));

        std::wstring res;
        for (int i = sL; i <= eL; ++i) {
            int c1 = (i == sL) ? std::max(0, std::min(sC, (int)buffer[i].length())) : 0;
            int c2 = (i == eL) ? std::max(0, std::min(eC, (int)buffer[i].length())) : (int)buffer[i].length();
            if (c2 > c1) res += buffer[i].substr(c1, c2 - c1);
            if (i < eL) res += L"\r\n";
        }
        return res;
    }

    void DeleteInputSelection() {
        int s = std::min(cursorPos, selAnchor);
        int e = std::max(cursorPos, selAnchor);
        if (e > s) {
            inputBuffer.erase(s, e - s);
            cursorPos = s;
            selAnchor = s;
        }
    }

    void InsertTextAtCursor(const std::wstring& str) {
        DeleteInputSelection();
        inputBuffer.insert(cursorPos, str);
        cursorPos += (int)str.length();
        selAnchor = cursorPos;
        historySel.active = false;
        ScrollToBottom();
    }

    std::wstring ExtractArgument(const std::wstring& rawArg) {
        size_t start = rawArg.find_first_not_of(L" \t");
        if (start == std::wstring::npos) return L"";
        size_t end = rawArg.find_last_not_of(L" \t");
        std::wstring trimmed = rawArg.substr(start, end - start + 1);

        while (trimmed.size() >= 2 && trimmed.front() == L'"' && trimmed.back() == L'"') {
            trimmed = trimmed.substr(1, trimmed.size() - 2);
        }
        return trimmed;
    }

    std::wstring ToLower(const std::wstring& str) {
        std::wstring res = str;
        for (wchar_t& c : res) c = (wchar_t)towlower(c);
        return res;
    }

    std::wstring GetCurrentDir() {
        wchar_t path[MAX_PATH];
        if (GetCurrentDirectoryW(MAX_PATH, path)) return std::wstring(path);
        return L"";
    }

    void Print(const std::wstring& text) {
        size_t start = 0;
        size_t end = text.find(L'\n');
        while (end != std::wstring::npos) {
            buffer.push_back(text.substr(start, end - start));
            start = end + 1;
            end = text.find(L'\n', start);
        }
        buffer.push_back(text.substr(start));

        TrimBuffer();
        ScrollToBottom();
        Redraw();
    }

    void Clear() {
        buffer.clear();
        historySel.active = false;
        scrollOffset = 0;
        Redraw();
    }

    void Update() {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) isRunning = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    std::wstring Input() {
        inputBuffer.clear();
        cursorPos = 0;
        selAnchor = 0;
        historyIndex = (int)commandHistory.size();
        isWaitingInput = true;
        inputReady = false;
        cancelRequested = false;

        std::wstring prompt = GetPromptPrefix();
        ScrollToBottom();
        Redraw();

        MSG msg;
        while (isRunning && !inputReady && !cancelRequested) {
            if (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            } else {
                isRunning = false;
            }
        }

        isWaitingInput = false;

        if (cancelRequested) {
            cancelRequested = false;
            std::wstring cancelledText = inputBuffer;
            inputBuffer.clear();
            cursorPos = 0;
            selAnchor = 0;
            Print(prompt + cancelledText + L" ^C");
            return L"";
        }

        std::wstring result = inputBuffer;
        inputBuffer.clear();
        cursorPos = 0;
        selAnchor = 0;

        if (!result.empty()) {
            if (commandHistory.empty() || commandHistory.back() != result) {
                commandHistory.push_back(result);
            }
        }

        Print(prompt + result);
        return result;
    }
}