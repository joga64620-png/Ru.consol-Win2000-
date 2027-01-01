#pragma once
#include <string>

namespace Console {
    bool Start(int width = 800, int height = 600, const std::wstring& title = L"Моя Консоль");
    void Stop();
    
    void Print(const std::wstring& text);
    void Clear();
    std::wstring Input();
    
    // Новые функции для работы с командами и путями
    void ProcessCommand(const std::wstring& cmd);
    std::wstring GetCurrentDir();
    
    bool IsRunning();
    void Update();
}
