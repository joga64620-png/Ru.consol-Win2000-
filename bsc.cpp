#include "bsc.hpp"
#include "graf.hpp"
#include <commdlg.h>
#include <vector>
#include <set>
#include <algorithm>
#include <cwctype>

namespace BSC {
    static bool active = false;
    static bool standaloneMode = false;

    static std::wstring currentFilePath;
    static Graf::SyntaxLang currentLang = Graf::SyntaxLang::PlainText;
    static std::vector<std::wstring> lines;
    static int curLine = 0;
    static int curCol = 0;
    static int scrollY = 0;
    static bool isModified = false;

    static bool fileMenuOpen = false;
    static int hoveredMenuItem = -1;

    static std::vector<std::wstring> suggestions;
    static int selectedSuggestion = 0;
    static std::wstring currentPrefix;

    static bool selActive = false;
    static int selStartLine = 0;
    static int selStartCol = 0;
    static int selEndLine = 0;
    static int selEndCol = 0;
    static bool isSelectingMouse = false;

    static const int TOP_BAR_H = 26;
    static const int GUTTER_W = 48;
    static const int LINE_H = 26;

    static bool IsWordChar(wchar_t c) {
        return iswalnum(c) || c == L'_';
    }

    static Graf::SyntaxLang DetectLanguageByExtension(const std::wstring& path) {
        size_t dot = path.find_last_of(L'.');
        if (dot == std::wstring::npos) return Graf::SyntaxLang::PlainText;

        std::wstring ext = path.substr(dot);
        for (wchar_t& c : ext) c = (wchar_t)towlower(c);

        if (ext == L".py" || ext == L".pyw") {
            return Graf::SyntaxLang::Python;
        }
        if (ext == L".c" || ext == L".cpp" || ext == L".cc" || ext == L".cxx" ||
            ext == L".h" || ext == L".hpp" || ext == L".hh") {
            return Graf::SyntaxLang::Cpp;
        }
        return Graf::SyntaxLang::PlainText;
    }

    static std::wstring Utf8ToWide(const std::string& str) {
        if (str.empty()) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), nullptr, 0);
        std::wstring res(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), &res[0], len);
        return res;
    }

    static std::string WideToUtf8(const std::wstring& wstr) {
        if (wstr.empty()) return "";
        int len = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
        std::string res(len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), &res[0], len, nullptr, nullptr);
        return res;
    }

    static void ClearSelection() {
        selActive = false;
        selStartLine = selStartCol = selEndLine = selEndCol = 0;
    }

    static void NormalizeSelection(int& sL, int& sC, int& eL, int& eC) {
        sL = selStartLine; sC = selStartCol;
        eL = selEndLine; eC = selEndCol;
        if (sL > eL || (sL == eL && sC > eC)) {
            std::swap(sL, eL);
            std::swap(sC, eC);
        }
    }

    static std::wstring GetSelectedText() {
        if (!selActive) return L"";
        int sL, sC, eL, eC;
        NormalizeSelection(sL, sC, eL, eC);
        if (sL < 0 || sL >= (int)lines.size()) return L"";
        if (eL < 0 || eL >= (int)lines.size()) return L"";

        std::wstring res;
        for (int i = sL; i <= eL; ++i) {
            int c1 = (i == sL) ? std::max(0, std::min(sC, (int)lines[i].size())) : 0;
            int c2 = (i == eL) ? std::max(0, std::min(eC, (int)lines[i].size())) : (int)lines[i].size();
            if (c2 > c1) res += lines[i].substr(c1, c2 - c1);
            if (i < eL) res += L"\r\n";
        }
        return res;
    }

    static void DeleteSelection() {
        if (!selActive) return;
        int sL, sC, eL, eC;
        NormalizeSelection(sL, sC, eL, eC);
        if (sL < 0 || sL >= (int)lines.size()) { ClearSelection(); return; }
        if (eL < 0 || eL >= (int)lines.size()) eL = (int)lines.size() - 1;

        std::wstring prefix = lines[sL].substr(0, std::min(sC, (int)lines[sL].size()));
        std::wstring suffix = lines[eL].substr(std::min(eC, (int)lines[eL].size()));

        if (sL == eL) {
            lines[sL] = prefix + suffix;
        } else {
            lines[sL] = prefix + suffix;
            lines.erase(lines.begin() + sL + 1, lines.begin() + eL + 1);
        }

        curLine = sL;
        curCol = (int)prefix.size();
        isModified = true;
        ClearSelection();
    }

    static void CopyToClipboard(const std::wstring& text) {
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

    static std::wstring GetFromClipboard() {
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
        return result;
    }

    void CopySelection() {
        std::wstring text = GetSelectedText();
        if (!text.empty()) CopyToClipboard(text);
    }

    void CutSelection() {
        std::wstring text = GetSelectedText();
        if (!text.empty()) {
            CopyToClipboard(text);
            DeleteSelection();
            Redraw();
        }
    }

    void PasteClipboard() {
        std::wstring text = GetFromClipboard();
        if (text.empty()) return;

        DeleteSelection();

        std::wstring normalized;
        normalized.reserve(text.size());
        for (wchar_t ch : text) {
            if (ch == L'\r') continue;
            normalized += ch;
        }

        size_t pos = 0;
        while (true) {
            size_t nl = normalized.find(L'\n', pos);
            std::wstring part = (nl == std::wstring::npos) ? normalized.substr(pos) : normalized.substr(pos, nl - pos);
            if (part.empty() && nl == std::wstring::npos) break;

            if (curLine >= (int)lines.size()) lines.push_back(L"");
            lines[curLine].insert(curCol, part);
            curCol += (int)part.size();

            if (nl == std::wstring::npos) break;

            std::wstring rest = lines[curLine].substr(curCol);
            lines[curLine].erase(curCol);
            lines.insert(lines.begin() + curLine + 1, rest);
            curLine++;
            curCol = 0;
            pos = nl + 1;
        }

        isModified = true;
        ClearSelection();
        Redraw();
    }

    void Redraw() {
        if (!active) return;

        RECT rc;
        GetClientRect(Graf::GetWindowHandle(), &rc);
        int visibleLines = std::max(1, (int)(((rc.bottom - rc.top) - TOP_BAR_H - 10) / LINE_H));

        if (curLine < scrollY) scrollY = curLine;
        if (curLine >= scrollY + visibleLines) scrollY = curLine - visibleLines + 1;

        Graf::EditorViewData view;
        view.filePath = currentFilePath;
        view.isModified = isModified;
        view.lang = currentLang;
        view.lines = &lines;
        view.curLine = curLine;
        view.curCol = curCol;
        view.scrollY = scrollY;
        view.fileMenuOpen = fileMenuOpen;
        view.hoveredMenuItem = hoveredMenuItem;
        view.suggestions = &suggestions;
        view.selectedSuggestion = selectedSuggestion;

        view.hasSelection = selActive;
        view.selStartLine = selStartLine;
        view.selStartCol = selStartCol;
        view.selEndLine = selEndLine;
        view.selEndCol = selEndCol;

        Graf::RenderEditor(view);
    }

    static void LoadFileFromDisk(const std::wstring& path) {
        lines.clear();
        currentFilePath = path;
        currentLang = DetectLanguageByExtension(path);
        isModified = false;

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD size = GetFileSize(hFile, nullptr);
            if (size > 0 && size != INVALID_FILE_SIZE) {
                std::string raw(size, '\0');
                DWORD readBytes = 0;
                ReadFile(hFile, &raw[0], size, &readBytes, nullptr);
                if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
                    raw.erase(0, 3);
                }
                std::wstring content = Utf8ToWide(raw);
                std::wstring line;
                for (wchar_t ch : content) {
                    if (ch == L'\r') continue;
                    if (ch == L'\n') {
                        lines.push_back(line);
                        line.clear();
                    } else {
                        line += ch;
                    }
                }
                lines.push_back(line);
            }
            CloseHandle(hFile);
        }

        if (lines.empty()) lines.push_back(L"");
        curLine = 0;
        curCol = 0;
        scrollY = 0;
        ClearSelection();
    }

    static bool SaveFileToDisk(const std::wstring& path) {
        if (path.empty()) return false;
        std::wstring fullText;
        for (size_t i = 0; i < lines.size(); ++i) {
            fullText += lines[i];
            if (i + 1 < lines.size()) fullText += L"\r\n";
        }
        std::string utf8 = WideToUtf8(fullText);

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;

        DWORD written = 0;
        WriteFile(hFile, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
        CloseHandle(hFile);

        currentFilePath = path;
        currentLang = DetectLanguageByExtension(path);
        isModified = false;
        return true;
    }

    static void SaveFileAsDialog() {
        wchar_t fileName[MAX_PATH] = { 0 };
        wcsncpy(fileName, currentFilePath.c_str(), MAX_PATH - 1);

        OPENFILENAMEW ofn = { sizeof(OPENFILENAMEW) };
        ofn.hwndOwner = Graf::GetWindowHandle();
        ofn.lpstrFilter = L"Все файлы (*.*)\0*.*\0C/C++ (*.cpp;*.hpp;*.c;*.h)\0*.cpp;*.hpp;*.c;*.h\0Python (*.py)\0*.py\0";
        ofn.lpstrFile = fileName;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

        if (GetSaveFileNameW(&ofn)) {
            SaveFileToDisk(fileName);
        }
    }

    static void OpenFileDialog() {
        wchar_t fileName[MAX_PATH] = { 0 };
        OPENFILENAMEW ofn = { sizeof(OPENFILENAMEW) };
        ofn.hwndOwner = Graf::GetWindowHandle();
        ofn.lpstrFilter = L"Все файлы (*.*)\0*.*\0C/C++ (*.cpp;*.hpp;*.c;*.h)\0*.cpp;*.hpp;*.c;*.h\0Python (*.py)\0*.py\0";
        ofn.lpstrFile = fileName;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

        if (GetOpenFileNameW(&ofn)) {
            LoadFileFromDisk(fileName);
        }
    }

    static void OpenInSeparateWindow() {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring cmd = L"\"" + std::wstring(exePath) + L"\" --bsc-editor \"" + currentFilePath + L"\"";

        STARTUPINFOW si = { sizeof(STARTUPINFOW) };
        PROCESS_INFORMATION pi = { 0 };
        std::vector<wchar_t> buf(cmd.begin(), cmd.end());
        buf.push_back(L'\0');

        if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }

    static void UpdateAutocomplete() {
        suggestions.clear();
        selectedSuggestion = 0;
        currentPrefix.clear();

        if (curLine < 0 || curLine >= (int)lines.size()) return;
        const std::wstring& line = lines[curLine];
        int start = curCol;
        while (start > 0 && IsWordChar(line[start - 1])) {
            start--;
        }
        currentPrefix = line.substr(start, curCol - start);
        if (currentPrefix.length() < 2) return;

        std::set<std::wstring> dictionary;
        if (currentLang == Graf::SyntaxLang::Cpp) {
            dictionary = { L"int", L"void", L"bool", L"char", L"double", L"float", L"auto",
                           L"if", L"else", L"for", L"while", L"return", L"struct", L"class",
                           L"namespace", L"include", L"nullptr", L"true", L"false", L"std" };
        } else if (currentLang == Graf::SyntaxLang::Python) {
            dictionary = { L"def", L"class", L"if", L"elif", L"else", L"for", L"while",
                           L"return", L"import", L"from", L"print", L"input", L"range",
                           L"len", L"None", L"True", L"False", L"try", L"except" };
        }

        for (const auto& l : lines) {
            size_t i = 0;
            while (i < l.size()) {
                if (IsWordChar(l[i]) && !iswdigit(l[i])) {
                    size_t j = i;
                    while (j < l.size() && IsWordChar(l[j])) j++;
                    std::wstring word = l.substr(i, j - i);
                    if (word.length() >= 2 && word != currentPrefix) {
                        dictionary.insert(word);
                    }
                    i = j;
                } else {
                    i++;
                }
            }
        }

        for (const auto& word : dictionary) {
            if (word.size() > currentPrefix.size() && word.compare(0, currentPrefix.size(), currentPrefix) == 0) {
                suggestions.push_back(word);
                if (suggestions.size() >= 10) break;
            }
        }
    }

    static void AcceptAutocomplete() {
        if (suggestions.empty()) return;
        const std::wstring& chosen = suggestions[selectedSuggestion];
        std::wstring& line = lines[curLine];
        int start = curCol - (int)currentPrefix.length();
        line.replace(start, currentPrefix.length(), chosen);
        curCol = start + (int)chosen.length();
        isModified = true;
        suggestions.clear();
    }

    static void CloseEditor() {
        active = false;
        fileMenuOpen = false;
        suggestions.clear();
        ClearSelection();
        if (standaloneMode) {
            PostQuitMessage(0);
        }
    }

    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
            case WM_LBUTTONDOWN: {
                int x = (int)(short)LOWORD(lParam);
                int y = (int)(short)HIWORD(lParam);

                if (y < TOP_BAR_H && x >= 4 && x <= 68) {
                    fileMenuOpen = !fileMenuOpen;
                    Redraw();
                    return 0;
                }

                if (fileMenuOpen && x >= 4 && x <= 244 && y >= TOP_BAR_H && y <= TOP_BAR_H + 5 * 24 + 4) {
                    int item = (y - TOP_BAR_H - 2) / 24;
                    fileMenuOpen = false;
                    if (item == 0) {
                        if (currentFilePath.empty()) SaveFileAsDialog();
                        else SaveFileToDisk(currentFilePath);
                    } else if (item == 1) {
                        SaveFileAsDialog();
                    } else if (item == 2) {
                        OpenFileDialog();
                    } else if (item == 3) {
                        OpenInSeparateWindow();
                    } else if (item == 4) {
                        CloseEditor();
                        return 0;
                    }
                    Redraw();
                    return 0;
                }

                fileMenuOpen = false;
                suggestions.clear();

                if (y >= TOP_BAR_H + 5) {
                    int clickedLine = scrollY + (y - TOP_BAR_H - 5) / LINE_H;
                    if (clickedLine >= 0 && clickedLine < (int)lines.size()) {
                        curLine = clickedLine;
                        curCol = Graf::HitTestChar(lines[curLine], x - GUTTER_W + 2);

                        selStartLine = curLine;
                        selStartCol = curCol;
                        selEndLine = curLine;
                        selEndCol = curCol;
                        selActive = false;
                        isSelectingMouse = true;
                        SetCapture(hwnd);
                    }
                }
                Redraw();
                return 0;
            }

            case WM_MOUSEMOVE: {
                if (isSelectingMouse) {
                    int x = (int)(short)LOWORD(lParam);
                    int y = (int)(short)HIWORD(lParam);
                    int line = scrollY + (y - TOP_BAR_H - 5) / LINE_H;
                    if (line < 0) line = 0;
                    if (line >= (int)lines.size()) line = (int)lines.size() - 1;
                    int col = Graf::HitTestChar(lines[line], x - GUTTER_W + 2);
                    selEndLine = line;
                    selEndCol = col;
                    selActive = (selStartLine != selEndLine || selStartCol != selEndCol);
                    Redraw();
                }

                if (fileMenuOpen) {
                    int x = (int)(short)LOWORD(lParam);
                    int y = (int)(short)HIWORD(lParam);
                    int newHover = -1;
                    if (x >= 4 && x <= 244 && y >= TOP_BAR_H + 2 && y < TOP_BAR_H + 2 + 5 * 24) {
                        newHover = (y - TOP_BAR_H - 2) / 24;
                    }
                    if (newHover != hoveredMenuItem) {
                        hoveredMenuItem = newHover;
                        Redraw();
                    }
                }
                return 0;
            }

            case WM_LBUTTONUP: {
                if (isSelectingMouse) {
                    isSelectingMouse = false;
                    ReleaseCapture();
                    Redraw();
                }
                return 0;
            }

            case WM_MOUSEWHEEL: {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                scrollY = std::max(0, std::min(std::max(0, (int)lines.size() - 1), scrollY + (delta > 0 ? -3 : 3)));
                Redraw();
                return 0;
            }

            case WM_KEYDOWN: {
                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;

                if (ctrl && wParam == 'A') {
                    selStartLine = 0; selStartCol = 0;
                    selEndLine = (int)lines.size() - 1;
                    selEndCol = (int)lines.back().size();
                    selActive = true;
                    Redraw();
                    return 0;
                }

                if (ctrl && wParam == 'C') {
                    CopySelection();
                    return 0;
                }

                if (ctrl && wParam == 'V') {
                    PasteClipboard();
                    return 0;
                }

                if (ctrl && wParam == 'X') {
                    CutSelection();
                    return 0;
                }

                if (ctrl && wParam == 'S') {
                    if (currentFilePath.empty()) SaveFileAsDialog();
                    else SaveFileToDisk(currentFilePath);
                    Redraw();
                    return 0;
                }

                if (wParam == VK_ESCAPE) {
                    if (!suggestions.empty()) {
                        suggestions.clear();
                    } else if (fileMenuOpen) {
                        fileMenuOpen = false;
                    } else {
                        CloseEditor();
                        return 0;
                    }
                    Redraw();
                    return 0;
                }

                if (!suggestions.empty()) {
                    if (wParam == VK_UP) {
                        selectedSuggestion = (selectedSuggestion > 0) ? (selectedSuggestion - 1) : ((int)suggestions.size() - 1);
                        Redraw();
                        return 0;
                    }
                    if (wParam == VK_DOWN) {
                        selectedSuggestion = (selectedSuggestion + 1) % (int)suggestions.size();
                        Redraw();
                        return 0;
                    }
                    if (wParam == VK_TAB) {
                        AcceptAutocomplete();
                        Redraw();
                        return 0;
                    }
                }

                if (wParam == VK_LEFT) {
                    if (curCol > 0) curCol--;
                    else if (curLine > 0) { curLine--; curCol = (int)lines[curLine].size(); }
                    suggestions.clear();
                    ClearSelection();
                } else if (wParam == VK_RIGHT) {
                    if (curCol < (int)lines[curLine].size()) curCol++;
                    else if (curLine + 1 < (int)lines.size()) { curLine++; curCol = 0; }
                    suggestions.clear();
                    ClearSelection();
                } else if (wParam == VK_UP) {
                    if (curLine > 0) {
                        curLine--;
                        curCol = std::min(curCol, (int)lines[curLine].size());
                    }
                    ClearSelection();
                } else if (wParam == VK_DOWN) {
                    if (curLine + 1 < (int)lines.size()) {
                        curLine++;
                        curCol = std::min(curCol, (int)lines[curLine].size());
                    }
                    ClearSelection();
                } else if (wParam == VK_HOME) {
                    curCol = 0;
                    suggestions.clear();
                    ClearSelection();
                } else if (wParam == VK_END) {
                    curCol = (int)lines[curLine].size();
                    suggestions.clear();
                    ClearSelection();
                } else if (wParam == VK_DELETE) {
                    if (selActive) {
                        DeleteSelection();
                    } else if (curCol < (int)lines[curLine].size()) {
                        lines[curLine].erase(curCol, 1);
                        isModified = true;
                    } else if (curLine + 1 < (int)lines.size()) {
                        lines[curLine] += lines[curLine + 1];
                        lines.erase(lines.begin() + curLine + 1);
                        isModified = true;
                    }
                    UpdateAutocomplete();
                } else if (wParam == VK_BACK) {
                    if (selActive) {
                        DeleteSelection();
                    }
                    UpdateAutocomplete();
                }
                Redraw();
                return 0;
            }

            case WM_CHAR: {
                wchar_t ch = (wchar_t)wParam;
                if (ch == L'\r') {
                    if (!suggestions.empty()) {
                        AcceptAutocomplete();
                    } else {
                        if (selActive) DeleteSelection();
                        std::wstring rest = lines[curLine].substr(curCol);
                        lines[curLine].erase(curCol);
                        lines.insert(lines.begin() + curLine + 1, rest);
                        curLine++;
                        curCol = 0;
                        isModified = true;
                    }
                } else if (ch == L'\b') {
                    if (selActive) {
                        DeleteSelection();
                    } else if (curCol > 0) {
                        lines[curLine].erase(curCol - 1, 1);
                        curCol--;
                        isModified = true;
                    } else if (curLine > 0) {
                        int prevLen = (int)lines[curLine - 1].size();
                        lines[curLine - 1] += lines[curLine];
                        lines.erase(lines.begin() + curLine);
                        curLine--;
                        curCol = prevLen;
                        isModified = true;
                    }
                    UpdateAutocomplete();
                } else if (ch == L'\t') {
                    if (selActive) DeleteSelection();
                    lines[curLine].insert(curCol, L"    ");
                    curCol += 4;
                    isModified = true;
                    suggestions.clear();
                } else if (ch >= 32) {
                    if (selActive) DeleteSelection();
                    lines[curLine].insert(curCol, 1, ch);
                    curCol++;
                    isModified = true;
                    UpdateAutocomplete();
                }
                Redraw();
                return 0;
            }

            case WM_PAINT: {
                PAINTSTRUCT ps;
                BeginPaint(hwnd, &ps);
                Redraw();
                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_DESTROY: {
                active = false;
                if (standaloneMode) PostQuitMessage(0);
                return 0;
            }
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    bool IsActive() {
        return active;
    }

    void OpenInline(const std::wstring& filePath) {
        standaloneMode = false;
        LoadFileFromDisk(filePath);
        active = true;
        Redraw();

        MSG msg;
        while (active && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    int RunStandalone(const std::wstring& filePath) {
        if (!Graf::Init(900, 650, L"Bobr Studio Code")) return 1;
        standaloneMode = true;
        LoadFileFromDisk(filePath);
        active = true;
        Redraw();

        MSG msg;
        while (active && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        Graf::Shutdown();
        return 0;
    }
}