#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace Graf {
    struct Selection {
        bool active = false;
        int startLine = 0;
        int startChar = 0;
        int endLine = 0;
        int endChar = 0;
    };

    enum class SyntaxLang {
        PlainText,
        Cpp,
        Python
    };

    struct EditorViewData {
        std::wstring filePath;
        bool isModified = false;
        SyntaxLang lang = SyntaxLang::PlainText;
        const std::vector<std::wstring>* lines = nullptr;
        int curLine = 0;
        int curCol = 0;
        int scrollY = 0;
        bool fileMenuOpen = false;
        int hoveredMenuItem = -1;
        const std::vector<std::wstring>* suggestions = nullptr;
        int selectedSuggestion = 0;

        bool hasSelection = false;
        int selStartLine = 0;
        int selStartCol = 0;
        int selEndLine = 0;
        int selEndCol = 0;
    };

    bool Init(int width, int height, const std::wstring& title);
    void Shutdown();
    HWND GetWindowHandle();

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
    );

    void RenderEditor(const EditorViewData& view);

    int GetMaxLines();
    int HitTestChar(const std::wstring& text, int targetX);
    void ScreenToTextPos(int mouseX, int mouseY, const std::vector<std::wstring>& lines, int scrollOffset, int& outLine, int& outChar);
}