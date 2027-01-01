#include "console_internal.hpp"
#include <shellapi.h>

namespace Console {
    std::wstring FormatSize(DWORD high, DWORD low) {
        ULONGLONG size = ((ULONGLONG)high << 32) | low;
        if (size < 1024) return ToWString(size) + L" Б";
        if (size < 1024 * 1024) return ToWString(size / 1024) + L" КБ";
        return ToWString(size / (1024 * 1024)) + L" МБ";
    }

    void ListDirectory() {
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(L"*", &fd);
        if (hFind == INVALID_HANDLE_VALUE) {
            Print(L"Ошибка: не удалось прочитать содержимое папки.");
            return;
        }

        int dirCount = 0;
        int fileCount = 0;
        Print(L"Содержимое " + GetCurrentDir() + L":");

        do {
            Update();
            if (!isRunning || cancelRequested) break;

            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                Print(L"  [ПАПКА] " + name);
                dirCount++;
            } else {
                Print(L"  [ФАЙЛ]  " + name + L" (" + FormatSize(fd.nFileSizeHigh, fd.nFileSizeLow) + L")");
                fileCount++;
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);

        if (cancelRequested) {
            Print(L"[Операция прервана пользователем]");
        } else {
            Print(L"Итого: папок - " + ToWString(dirCount) + L", файлов - " + ToWString(fileCount));
        }
    }

    void SearchRecursive(const std::wstring& baseDir, const std::wstring& queryLower, int& foundCount) {
        if (!isRunning || cancelRequested) return;

        std::wstring searchMask = baseDir + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(searchMask.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return;

        do {
            Update();
            if (!isRunning || cancelRequested) break;

            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;

            std::wstring fullPath = baseDir + L"\\" + name;
            std::wstring nameLower = ToLower(name);

            if (nameLower.find(queryLower) != std::wstring::npos) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    Print(L"  [ПАПКА] " + fullPath);
                } else {
                    Print(L"  [ФАЙЛ]  " + fullPath);
                }
                foundCount++;
            }

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                SearchRecursive(fullPath, queryLower, foundCount);
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
    }

    bool MoveToRecycleBin(const std::wstring& targetPath) {
        wchar_t fullPath[MAX_PATH];
        if (!GetFullPathNameW(targetPath.c_str(), MAX_PATH, fullPath, nullptr)) return false;

        std::wstring doubleNullPath(fullPath);
        doubleNullPath.push_back(L'\0');

        SHFILEOPSTRUCTW fileOp = { 0 };
        fileOp.wFunc = FO_DELETE;
        fileOp.pFrom = doubleNullPath.c_str();
        fileOp.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;

        return (SHFileOperationW(&fileOp) == 0 && !fileOp.fAnyOperationsAborted);
    }
}