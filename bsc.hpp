#pragma once
#include <windows.h>
#include <string>

namespace BSC {
    void OpenInline(const std::wstring& filePath);
    int RunStandalone(const std::wstring& filePath);

    bool IsActive();
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void Redraw();

    void CopySelection();
    void PasteClipboard();
    void CutSelection();
}