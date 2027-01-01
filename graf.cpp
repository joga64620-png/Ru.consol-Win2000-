#include "graf.hpp"
#include <algorithm>
#include <cwctype>

namespace Graf {
    static HWND hWnd = nullptr;
    static HFONT hFont = nullptr;
    static HANDLE hFontRes = nullptr;
    static int winWidth = 800;
    static int winHeight = 600;
    static int lineHeight = 26;
    static const int MARGIN_X = 10;
    static const int MARGIN_Y = 10;
    static const int FONT_RES_ID = 101;
    static const wchar_t* FONT_NAME = L"9x7";

    extern LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    static std::wstring ToWString(unsigned long long value) {
        if (value == 0) return L"0";
        std::wstring res;
        while (value > 0) {
            res.push_back((wchar_t)(L'0' + (value % 10)));
            value /= 10;
        }
        std::reverse(res.begin(), res.end());
        return res;
    }

    static bool IsEditorWordChar(wchar_t c) {
        return iswalnum(c) || c == L'_';
    }

    bool Init(int width, int height, const std::wstring& title) {
        winWidth = width;
        winHeight = height;

        HINSTANCE hInst = GetModuleHandleW(nullptr);
        HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(FONT_RES_ID), MAKEINTRESOURCEW(10));
        if (hRes) {
            HGLOBAL hMem = LoadResource(hInst, hRes);
            if (hMem) {
                void* pFontData = LockResource(hMem);
                DWORD fontSize = SizeofResource(hInst, hRes);
                DWORD numFonts = 0;
                hFontRes = AddFontMemResourceEx(pFontData, fontSize, nullptr, &numFonts);
            }
        }

        WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_IBEAM);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = L"CustomConsoleClass";

        if (!RegisterClassExW(&wc)) return false;

        RECT rect = { 0, 0, winWidth, winHeight };
        AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

        hWnd = CreateWindowExW(
            0, wc.lpszClassName, title.c_str(),
            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT,
            rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, hInst, nullptr
        );

        if (!hWnd) return false;

        hFont = CreateFontW(
            -20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, FONT_NAME
        );

        return true;
    }

    void Shutdown() {
        if (hFont) DeleteObject(hFont);
        if (hFontRes) RemoveFontMemResourceEx(hFontRes);
        if (hWnd) DestroyWindow(hWnd);
    }

    HWND GetWindowHandle() {
        return hWnd;
    }

    int GetMaxLines() {
        int maxL = (winHeight - MARGIN_Y * 2) / lineHeight;
        return maxL > 1 ? maxL : 1;
    }

    int HitTestChar(const std::wstring& text, int targetX) {
        if (!hWnd || text.empty() || targetX <= MARGIN_X) return 0;
        HDC hdc = GetDC(hWnd);
        HFONT oldFont = (HFONT)SelectObject(hdc, hFont);

        int relX = targetX - MARGIN_X;
        int bestPos = 0;
        for (int i = 1; i <= (int)text.length(); ++i) {
            SIZE sz;
            GetTextExtentPoint32W(hdc, text.c_str(), i, &sz);
            if (sz.cx >= relX) {
                int prevW = 0;
                if (i > 1) {
                    SIZE prevSz;
                    GetTextExtentPoint32W(hdc, text.c_str(), i - 1, &prevSz);
                    prevW = prevSz.cx;
                }
                bestPos = (relX - prevW < sz.cx - relX) ? (i - 1) : i;
                break;
            }
            bestPos = i;
        }

        SelectObject(hdc, oldFont);
        ReleaseDC(hWnd, hdc);
        return bestPos;
    }

    void ScreenToTextPos(int mouseX, int mouseY, const std::vector<std::wstring>& lines, int scrollOffset, int& outLine, int& outChar) {
        if (lines.empty()) {
            outLine = 0;
            outChar = 0;
            return;
        }
        int visibleIdx = (mouseY - MARGIN_Y) / lineHeight;
        if (visibleIdx < 0) visibleIdx = 0;
        int lineIdx = scrollOffset + visibleIdx;
        if (lineIdx >= (int)lines.size()) lineIdx = (int)lines.size() - 1;
        if (lineIdx < 0) lineIdx = 0;

        outLine = lineIdx;
        outChar = HitTestChar(lines[lineIdx], mouseX);
    }

    static void DrawLineWithSelection(HDC hdc, int x, int y, const std::wstring& text, COLORREF normalColor, int selStart, int selEnd) {
        if (selStart > selEnd) std::swap(selStart, selEnd);
        selStart = std::max(0, std::min(selStart, (int)text.length()));
        selEnd = std::max(0, std::min(selEnd, (int)text.length()));

        if (selStart == selEnd) {
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, normalColor);
            TextOutW(hdc, x, y, text.c_str(), (int)text.length());
            return;
        }

        int curX = x;
        if (selStart > 0) {
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, normalColor);
            TextOutW(hdc, curX, y, text.c_str(), selStart);
            SIZE sz;
            GetTextExtentPoint32W(hdc, text.c_str(), selStart, &sz);
            curX += sz.cx;
        }

        std::wstring selectedPart = text.substr(selStart, selEnd - selStart);
        SetBkMode(hdc, OPAQUE);
        SetBkColor(hdc, RGB(50, 120, 220));
        SetTextColor(hdc, RGB(255, 255, 255));
        TextOutW(hdc, curX, y, selectedPart.c_str(), (int)selectedPart.length());
        SIZE selSz;
        GetTextExtentPoint32W(hdc, selectedPart.c_str(), (int)selectedPart.length(), &selSz);
        curX += selSz.cx;

        if (selEnd < (int)text.length()) {
            std::wstring afterPart = text.substr(selEnd);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, normalColor);
            TextOutW(hdc, curX, y, afterPart.c_str(), (int)afterPart.length());
        }
    }

    void Render(
        const std::vector<std::wstring>& lines,
        const std::wstring& promptPrefix,
        const std::wstring& currentInput,
        int cursorPos,
        int inputSelStart,
        int inputSelEnd,
        bool isWaitingInput,
        int scrollOffset,
        const Selection& historySel
    ) {
        if (!hWnd) return;

        RECT clientRect;
        GetClientRect(hWnd, &clientRect);
        winWidth = clientRect.right - clientRect.left;
        winHeight = clientRect.bottom - clientRect.top;

        HDC hdc = GetDC(hWnd);
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBitmap = CreateCompatibleBitmap(hdc, winWidth, winHeight);
        HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, memBitmap);

        HBRUSH bgBrush = CreateSolidBrush(RGB(12, 12, 12));
        FillRect(memDC, &clientRect, bgBrush);
        DeleteObject(bgBrush);

        HFONT oldFont = (HFONT)SelectObject(memDC, hFont);

        int maxLines = GetMaxLines();
        int historyCapacity = isWaitingInput ? (maxLines - 1) : maxLines;
        if (historyCapacity < 1) historyCapacity = 1;

        int totalLines = (int)lines.size();
        int startIdx = std::max(0, std::min(scrollOffset, std::max(0, totalLines - historyCapacity)));
        int endIdx = std::min(totalLines, startIdx + historyCapacity);

        int hStartL = historySel.startLine, hStartC = historySel.startChar;
        int hEndL = historySel.endLine, hEndC = historySel.endChar;
        if (hStartL > hEndL || (hStartL == hEndL && hStartC > hEndC)) {
            std::swap(hStartL, hEndL);
            std::swap(hStartC, hEndC);
        }

        int y = MARGIN_Y;
        for (int i = startIdx; i < endIdx; ++i) {
            int sC = 0, eC = 0;
            if (historySel.active && i >= hStartL && i <= hEndL) {
                sC = (i == hStartL) ? hStartC : 0;
                eC = (i == hEndL) ? hEndC : (int)lines[i].length();
            }
            DrawLineWithSelection(memDC, MARGIN_X, y, lines[i], RGB(220, 220, 220), sC, eC);
            y += lineHeight;
        }

        if (isWaitingInput) {
            std::wstring fullInputLine = promptPrefix + currentInput;
            int prefixLen = (int)promptPrefix.length();
            int sIn = (inputSelStart != inputSelEnd) ? (prefixLen + inputSelStart) : 0;
            int eIn = (inputSelStart != inputSelEnd) ? (prefixLen + inputSelEnd) : 0;

            DrawLineWithSelection(memDC, MARGIN_X, y, fullInputLine, RGB(100, 255, 100), sIn, eIn);

            int clampedCursor = std::max(0, std::min(cursorPos, (int)currentInput.length()));
            std::wstring beforeCursor = promptPrefix + currentInput.substr(0, clampedCursor);
            SIZE cursorSz = { 0, 0 };
            if (!beforeCursor.empty()) {
                GetTextExtentPoint32W(memDC, beforeCursor.c_str(), (int)beforeCursor.length(), &cursorSz);
            }
            int cursorX = MARGIN_X + cursorSz.cx;
            RECT cursorRect = { cursorX, y + 1, cursorX + 2, y + lineHeight - 2 };
            HBRUSH cursorBrush = CreateSolidBrush(RGB(100, 255, 100));
            FillRect(memDC, &cursorRect, cursorBrush);
            DeleteObject(cursorBrush);
        }

        if (totalLines > historyCapacity) {
            int trackHeight = winHeight - MARGIN_Y * 2;
            int thumbHeight = std::max(20, (trackHeight * historyCapacity) / totalLines);
            int maxScroll = totalLines - historyCapacity;
            int thumbY = MARGIN_Y + ((trackHeight - thumbHeight) * startIdx) / std::max(1, maxScroll);

            RECT trackRect = { winWidth - 8, MARGIN_Y, winWidth - 2, winHeight - MARGIN_Y };
            HBRUSH trackBrush = CreateSolidBrush(RGB(30, 30, 30));
            FillRect(memDC, &trackRect, trackBrush);
            DeleteObject(trackBrush);

            RECT thumbRect = { winWidth - 8, thumbY, winWidth - 2, thumbY + thumbHeight };
            HBRUSH thumbBrush = CreateSolidBrush(RGB(110, 110, 110));
            FillRect(memDC, &thumbRect, thumbBrush);
            DeleteObject(thumbBrush);
        }

        BitBlt(hdc, 0, 0, winWidth, winHeight, memDC, 0, 0, SRCCOPY);

        SelectObject(memDC, oldFont);
        SelectObject(memDC, oldBitmap);
        DeleteObject(memBitmap);
        DeleteDC(memDC);
        ReleaseDC(hWnd, hdc);
    }

    static bool IsKeywordForLang(const std::wstring& word, SyntaxLang lang) {
        if (lang == SyntaxLang::Cpp) {
            static const wchar_t* cppKw[] = {
                L"int", L"void", L"bool", L"char", L"wchar_t", L"short", L"long", L"unsigned",
                L"float", L"double", L"auto", L"if", L"else", L"for", L"while", L"do",
                L"switch", L"case", L"default", L"break", L"continue", L"return", L"struct",
                L"class", L"enum", L"namespace", L"using", L"public", L"private", L"protected",
                L"static", L"const", L"constexpr", L"virtual", L"override", L"nullptr",
                L"true", L"false", L"new", L"delete", L"sizeof", L"include", L"define", L"pragma"
            };
            for (const wchar_t* kw : cppKw) {
                if (word == kw) return true;
            }
        } else if (lang == SyntaxLang::Python) {
            static const wchar_t* pyKw[] = {
                L"def", L"class", L"if", L"elif", L"else", L"for", L"while", L"break",
                L"continue", L"return", L"import", L"from", L"as", L"try", L"except",
                L"finally", L"with", L"pass", L"yield", L"lambda", L"in", L"is", L"not",
                L"and", L"or", L"None", L"True", L"False", L"print", L"input", L"len", L"range"
            };
            for (const wchar_t* kw : pyKw) {
                if (word == kw) return true;
            }
        }
        return false;
    }

    static void DrawHighlightedCodeLine(HDC hdc, int x, int y, const std::wstring& text, SyntaxLang lang) {
        size_t i = 0;
        int curX = x;
        SetBkMode(hdc, TRANSPARENT);

        while (i < text.size()) {
            bool isCppComment = (lang == SyntaxLang::Cpp && i + 1 < text.size() && text[i] == L'/' && text[i + 1] == L'/');
            bool isPyComment = (lang == SyntaxLang::Python && text[i] == L'#');
            if (isCppComment || isPyComment) {
                std::wstring part = text.substr(i);
                SetTextColor(hdc, RGB(106, 153, 85));
                TextOutW(hdc, curX, y, part.c_str(), (int)part.size());
                return;
            }

            if (lang != SyntaxLang::PlainText && (text[i] == L'"' || text[i] == L'\'')) {
                wchar_t quote = text[i];
                size_t j = i + 1;
                while (j < text.size()) {
                    if (text[j] == L'\\' && j + 1 < text.size()) { j += 2; continue; }
                    if (text[j] == quote) { j++; break; }
                    j++;
                }
                std::wstring part = text.substr(i, j - i);
                SetTextColor(hdc, RGB(206, 145, 120));
                TextOutW(hdc, curX, y, part.c_str(), (int)part.size());
                SIZE sz; GetTextExtentPoint32W(hdc, part.c_str(), (int)part.size(), &sz);
                curX += sz.cx;
                i = j;
                continue;
            }

            if (lang != SyntaxLang::PlainText && iswdigit(text[i])) {
                size_t j = i;
                while (j < text.size() && (iswalnum(text[j]) || text[j] == L'.')) j++;
                std::wstring part = text.substr(i, j - i);
                SetTextColor(hdc, RGB(181, 206, 168));
                TextOutW(hdc, curX, y, part.c_str(), (int)part.size());
                SIZE sz; GetTextExtentPoint32W(hdc, part.c_str(), (int)part.size(), &sz);
                curX += sz.cx;
                i = j;
                continue;
            }

            if (IsEditorWordChar(text[i])) {
                size_t j = i;
                while (j < text.size() && IsEditorWordChar(text[j])) j++;
                std::wstring part = text.substr(i, j - i);
                if (IsKeywordForLang(part, lang)) {
                    SetTextColor(hdc, RGB(86, 156, 214));
                } else {
                    SetTextColor(hdc, RGB(220, 220, 220));
                }
                TextOutW(hdc, curX, y, part.c_str(), (int)part.size());
                SIZE sz; GetTextExtentPoint32W(hdc, part.c_str(), (int)part.size(), &sz);
                curX += sz.cx;
                i = j;
                continue;
            }

            std::wstring part(1, text[i]);
            SetTextColor(hdc, RGB(200, 200, 200));
            TextOutW(hdc, curX, y, part.c_str(), 1);
            SIZE sz; GetTextExtentPoint32W(hdc, part.c_str(), 1, &sz);
            curX += sz.cx;
            i++;
        }
    }

    void RenderEditor(const EditorViewData& view) {
        if (!hWnd || !view.lines) return;

        RECT rc;
        GetClientRect(hWnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;

        const int TOP_BAR_H = 26;
        const int GUTTER_W = 48;
        const int LINE_H = lineHeight;

        HDC hdc = GetDC(hWnd);
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, bmp);
        HFONT oldFont = (HFONT)SelectObject(memDC, hFont);

        HBRUSH bgBrush = CreateSolidBrush(RGB(30, 30, 30));
        FillRect(memDC, &rc, bgBrush);
        DeleteObject(bgBrush);

        RECT gutterRc = { 0, TOP_BAR_H, GUTTER_W, h };
        HBRUSH gutterBrush = CreateSolidBrush(RGB(37, 37, 38));
        FillRect(memDC, &gutterRc, gutterBrush);
        DeleteObject(gutterBrush);

        int visibleLines = std::max(1, (h - TOP_BAR_H - 10) / LINE_H);
        int cursorScreenX = GUTTER_W + 8;
        int cursorScreenY = TOP_BAR_H + 5;

        const auto& edLines = *view.lines;
        SetBkMode(memDC, TRANSPARENT);

        int hSelSL = view.selStartLine, hSelSC = view.selStartCol;
        int hSelEL = view.selEndLine, hSelEC = view.selEndCol;
        if (hSelSL > hSelEL || (hSelSL == hSelEL && hSelSC > hSelEC)) {
            std::swap(hSelSL, hSelEL);
            std::swap(hSelSC, hSelEC);
        }

        for (int idx = view.scrollY; idx < (int)edLines.size() && idx < view.scrollY + visibleLines; ++idx) {
            int y = TOP_BAR_H + 5 + (idx - view.scrollY) * LINE_H;

            if (idx == view.curLine) {
                RECT curLineRc = { GUTTER_W, y, w, y + LINE_H };
                HBRUSH hlBrush = CreateSolidBrush(RGB(42, 45, 46));
                FillRect(memDC, &curLineRc, hlBrush);
                DeleteObject(hlBrush);
            }

            if (view.hasSelection && idx >= hSelSL && idx <= hSelEL) {
                int c1 = (idx == hSelSL) ? hSelSC : 0;
                int c2 = (idx == hSelEL) ? hSelEC : (int)edLines[idx].size();
                c1 = std::max(0, std::min(c1, (int)edLines[idx].size()));
                c2 = std::max(0, std::min(c2, (int)edLines[idx].size()));
                if (c2 > c1) {
                    SIZE sz1 = { 0, 0 }, sz2 = { 0, 0 };
                    GetTextExtentPoint32W(memDC, edLines[idx].c_str(), c1, &sz1);
                    GetTextExtentPoint32W(memDC, edLines[idx].c_str(), c2, &sz2);
                    RECT selRc = { GUTTER_W + 8 + sz1.cx, y, GUTTER_W + 8 + sz2.cx, y + LINE_H };
                    HBRUSH selBr = CreateSolidBrush(RGB(50, 120, 220));
                    FillRect(memDC, &selRc, selBr);
                    DeleteObject(selBr);
                }
            }

            std::wstring numStr = ToWString((unsigned long long)(idx + 1));
            SetTextColor(memDC, idx == view.curLine ? RGB(200, 200, 200) : RGB(110, 110, 110));
            TextOutW(memDC, 8, y, numStr.c_str(), (int)numStr.size());

            DrawHighlightedCodeLine(memDC, GUTTER_W + 8, y, edLines[idx], view.lang);

            if (idx == view.curLine) {
                std::wstring before = edLines[idx].substr(0, std::min(view.curCol, (int)edLines[idx].size()));
                SIZE sz = { 0, 0 };
                if (!before.empty()) GetTextExtentPoint32W(memDC, before.c_str(), (int)before.size(), &sz);
                cursorScreenX = GUTTER_W + 8 + sz.cx;
                cursorScreenY = y;
            }
        }

        RECT curRc = { cursorScreenX, cursorScreenY + 1, cursorScreenX + 2, cursorScreenY + LINE_H - 2 };
        HBRUSH curBrush = CreateSolidBrush(RGB(220, 220, 220));
        FillRect(memDC, &curRc, curBrush);
        DeleteObject(curBrush);

        if (view.suggestions && !view.suggestions->empty()) {
            const auto& sug = *view.suggestions;
            int boxW = 220;
            int boxH = (int)sug.size() * LINE_H + 4;
            int boxX = std::min(cursorScreenX, std::max(0, w - boxW - 10));
            int boxY = cursorScreenY + LINE_H;
            if (boxY + boxH > h) boxY = std::max(TOP_BAR_H, cursorScreenY - boxH);

            RECT boxRc = { boxX, boxY, boxX + boxW, boxY + boxH };
            HBRUSH boxBg = CreateSolidBrush(RGB(37, 37, 38));
            FillRect(memDC, &boxRc, boxBg);
            DeleteObject(boxBg);

            HBRUSH borderBr = CreateSolidBrush(RGB(69, 69, 69));
            FrameRect(memDC, &boxRc, borderBr);
            DeleteObject(borderBr);

            for (size_t s = 0; s < sug.size(); ++s) {
                int itemY = boxY + 2 + (int)s * LINE_H;
                if ((int)s == view.selectedSuggestion) {
                    RECT selRc = { boxX + 1, itemY, boxX + boxW - 1, itemY + LINE_H };
                    HBRUSH selBr = CreateSolidBrush(RGB(4, 57, 94));
                    FillRect(memDC, &selRc, selBr);
                    DeleteObject(selBr);
                }
                SetTextColor(memDC, RGB(230, 230, 230));
                std::wstring label = L"abc  " + sug[s];
                TextOutW(memDC, boxX + 6, itemY + 1, label.c_str(), (int)label.size());
            }
        }

        RECT topRc = { 0, 0, w, TOP_BAR_H };
        HBRUSH topBrush = CreateSolidBrush(RGB(51, 51, 51));
        FillRect(memDC, &topRc, topBrush);
        DeleteObject(topBrush);

        RECT fileBtnRc = { 4, 2, 68, TOP_BAR_H - 2 };
        if (view.fileMenuOpen) {
            HBRUSH activeBtn = CreateSolidBrush(RGB(80, 80, 80));
            FillRect(memDC, &fileBtnRc, activeBtn);
            DeleteObject(activeBtn);
        }
        SetTextColor(memDC, RGB(240, 240, 240));
        TextOutW(memDC, 14, 4, L"Файл", 4);

        const wchar_t* langLabel = (view.lang == SyntaxLang::Cpp) ? L" [C/C++]" :
                                   (view.lang == SyntaxLang::Python) ? L" [Python]" : L" [Text]";
        std::wstring titleInfo = L"Bobr Studio Code  |  " +
            (view.filePath.empty() ? L"Новый файл" : view.filePath) +
            (view.isModified ? L" *" : L"") + langLabel;
        SetTextColor(memDC, RGB(180, 180, 180));
        TextOutW(memDC, 85, 4, titleInfo.c_str(), (int)titleInfo.size());

        if (view.fileMenuOpen) {
            const wchar_t* menuItems[5] = {
                L"Сохранить (Ctrl+S)",
                L"Сохранить как...",
                L"Открыть...",
                L"Открыть в отдельном окне",
                L"Выйти (Esc)"
            };
            int menuW = 240;
            int menuH = 5 * 24 + 4;
            RECT mRc = { 4, TOP_BAR_H, 4 + menuW, TOP_BAR_H + menuH };
            HBRUSH mBg = CreateSolidBrush(RGB(37, 37, 38));
            FillRect(memDC, &mRc, mBg);
            DeleteObject(mBg);
            HBRUSH mFrame = CreateSolidBrush(RGB(85, 85, 85));
            FrameRect(memDC, &mRc, mFrame);
            DeleteObject(mFrame);
            for (int m = 0; m < 5; ++m) {
                int my = TOP_BAR_H + 2 + m * 24;
                if (view.hoveredMenuItem == m) {
                    RECT itemRc = { 5, my, 4 + menuW - 1, my + 24 };
                    HBRUSH hovBr = CreateSolidBrush(RGB(9, 71, 113));
                    FillRect(memDC, &itemRc, hovBr);
                    DeleteObject(hovBr);
                }
                SetTextColor(memDC, RGB(235, 235, 235));
                TextOutW(memDC, 12, my + 3, menuItems[m], (int)wcslen(menuItems[m]));
            }
        }

        BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

        SelectObject(memDC, oldFont);
        SelectObject(memDC, oldBmp);
        DeleteObject(bmp);
        DeleteDC(memDC);
        ReleaseDC(hWnd, hdc);
    }
}