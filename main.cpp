#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <vector>
#include <string>
#include <vector>
#include <cwctype>

#ifndef OMASTRO_WINRE
#define OMASTRO_WINRE 0
#endif

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")

static const COLORREF BG = RGB(18, 20, 27);
static const COLORREF PANEL = RGB(29, 33, 43);
static const COLORREF WHITE = RGB(240, 242, 246);
static const COLORREF MUTED = RGB(165, 174, 190);

static HFONT g_font = nullptr;
static HFONT g_titleFont = nullptr;
static HWND g_logBox = nullptr;
static HWND g_processList = nullptr;
static HWND g_processWindow = nullptr;
static HWND g_autoWindow = nullptr;
static HWND g_autoList = nullptr;

enum { ID_QUICK = 1, ID_FULL, ID_SFC, ID_VERIFY, ID_FONTS, ID_SECURITY, ID_TASKS, ID_AUTOSTART, ID_SCHEDULER };
enum { ID_AUTO_REFRESH = 200, ID_AUTO_OPEN_FOLDER, ID_AUTO_SCHEDULER };
enum { ID_REFRESH = 100, ID_END = 101, ID_SUSPEND = 102, ID_RESUME = 103, ID_LOCATION = 104 };

struct ProcessEntry {
    DWORD pid{};
    std::wstring name;
    bool critical{};
};

static std::vector<ProcessEntry> g_processes;

static void ApplyFont(HWND control, HFONT font = nullptr) {
    if (control) SendMessageW(control, WM_SETFONT, (WPARAM)(font ? font : g_font), TRUE);
}

static void LogMessage(const std::wstring& message) {
    if (!g_logBox) return;
    int n = GetWindowTextLengthW(g_logBox);
    SendMessageW(g_logBox, EM_SETSEL, n, n);
    std::wstring line = L"\r\n• " + message;
    SendMessageW(g_logBox, EM_REPLACESEL, FALSE, (LPARAM)line.c_str());
}

static void RunElevated(const wchar_t* exe, const wchar_t* args, const std::wstring& note) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.lpVerb = L"runas";
    info.lpFile = exe;
    info.lpParameters = args;
    info.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&info))
        LogMessage(note + L" Запущено. Дочекайтеся завершення.");
    else
        LogMessage(L"Не вдалося запустити дію або запит прав було скасовано.");
}

static bool IsCriticalProcess(const std::wstring& name, DWORD pid) {
    if (pid <= 4) return true;
    static const wchar_t* protectedNames[] = {
        L"system", L"registry", L"smss.exe", L"csrss.exe", L"wininit.exe",
        L"services.exe", L"lsass.exe", L"winlogon.exe", L"svchost.exe"
    };
    std::wstring lower = name;
    for (auto& ch : lower) ch = (wchar_t)towlower(ch);
    for (const wchar_t* item : protectedNames)
        if (lower == item) return true;
    return false;
}

static std::wstring GetProcessPath(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return L"";
    std::vector<wchar_t> buffer(32768);
    DWORD size = (DWORD)buffer.size();
    std::wstring result;
    if (QueryFullProcessImageNameW(process, 0, buffer.data(), &size))
        result.assign(buffer.data(), size);
    CloseHandle(process);
    return result;
}

static int SelectedProcessIndex() {
    if (!g_processList) return -1;
    return ListView_GetNextItem(g_processList, -1, LVNI_SELECTED);
}

static bool GetSelectedProcess(ProcessEntry& out) {
    int index = SelectedProcessIndex();
    if (index < 0 || index >= (int)g_processes.size()) return false;
    out = g_processes[index];
    return true;
}

static void AddColumn(HWND list, int index, const wchar_t* title, int width) {
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.pszText = const_cast<LPWSTR>(title);
    col.cx = width;
    col.iSubItem = index;
    ListView_InsertColumn(list, index, &col);
}

static void RefreshProcesses() {
    if (!g_processList) return;
    ListView_DeleteAllItems(g_processList);
    g_processes.clear();

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            ProcessEntry item;
            item.pid = entry.th32ProcessID;
            item.name = entry.szExeFile;
            item.critical = IsCriticalProcess(item.name, item.pid);
            g_processes.push_back(item);
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    for (size_t i = 0; i < g_processes.size(); ++i) {
        const auto& p = g_processes[i];
        LVITEMW row{};
        row.mask = LVIF_TEXT;
        row.iItem = (int)i;
        row.pszText = const_cast<LPWSTR>(p.name.c_str());
        int inserted = ListView_InsertItem(g_processList, &row);

        wchar_t pidText[32]{};
        wsprintfW(pidText, L"%lu", p.pid);
        ListView_SetItemText(g_processList, inserted, 1, pidText);
        ListView_SetItemText(g_processList, inserted, 2,
            const_cast<LPWSTR>(p.critical ? L"Критичний" : L"Не критичний"));
    }
}

static bool ForEachProcessThread(DWORD pid, bool suspend) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;

    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    bool success = true;

    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID == pid) {
                found = true;
                HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
                if (!thread) { success = false; continue; }
                DWORD result = suspend ? SuspendThread(thread) : ResumeThread(thread);
                if (result == (DWORD)-1) success = false;
                CloseHandle(thread);
            }
        } while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found && success;
}

static void ShowProcessMenu(HWND owner, POINT pt) {
    ProcessEntry p;
    if (!GetSelectedProcess(p)) return;

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_REFRESH, L"Оновити список");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (p.critical ? MF_GRAYED : 0), ID_END, L"Завершити процес");
    AppendMenuW(menu, MF_STRING | (p.critical ? MF_GRAYED : 0), ID_SUSPEND, L"Призупинити процес");
    AppendMenuW(menu, MF_STRING | (p.critical ? MF_GRAYED : 0), ID_RESUME, L"Продовжити процес");
    AppendMenuW(menu, MF_STRING, ID_LOCATION, L"Відкрити розташування файлу");
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);
}

static void HandleProcessCommand(HWND hwnd, int command) {
    if (command == ID_REFRESH) { RefreshProcesses(); return; }
    ProcessEntry p;
    if (!GetSelectedProcess(p)) return;

    if (p.critical && command != ID_LOCATION) {
        MessageBoxW(hwnd, L"Цей процес позначено як критичний. Керування ним заблоковано для захисту Windows.",
                    L"OMASTRO RESCUE", MB_OK | MB_ICONWARNING);
        return;
    }

    if (command == ID_LOCATION) {
        std::wstring path = GetProcessPath(p.pid);
        if (path.empty()) {
            MessageBoxW(hwnd, L"Не вдалося отримати шлях. Можливо, доступ заборонено.", L"OMASTRO RESCUE", MB_OK | MB_ICONINFORMATION);
        } else {
            std::wstring args = L"/select,\"" + path + L"\"";
            ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
        }
        return;
    }

    if (command == ID_END) {
        std::wstring prompt = L"Завершити процес " + p.name + L" (PID " + std::to_wstring(p.pid) + L")?\nНезбережені дані програми можуть бути втрачені.";
        if (MessageBoxW(hwnd, prompt.c_str(), L"Підтвердження", MB_YESNO | MB_ICONWARNING) != IDYES) return;
        HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, p.pid);
        if (!process || !TerminateProcess(process, 1)) {
            MessageBoxW(hwnd, L"Не вдалося завершити процес. Можливо, потрібні права адміністратора.", L"OMASTRO RESCUE", MB_OK | MB_ICONERROR);
        } else {
            MessageBoxW(hwnd, L"Запит на завершення процесу виконано.", L"OMASTRO RESCUE", MB_OK | MB_ICONINFORMATION);
        }
        if (process) CloseHandle(process);
        RefreshProcesses();
    } else if (command == ID_SUSPEND || command == ID_RESUME) {
        std::wstring prompt = command == ID_SUSPEND
            ? L"Призупинити " + p.name + L"? Програма перестане відповідати, доки її не буде відновлено."
            : L"Продовжити виконання " + p.name + L"?";
        if (MessageBoxW(hwnd, prompt.c_str(), L"Підтвердження", MB_YESNO | MB_ICONWARNING) != IDYES) return;
        bool ok = ForEachProcessThread(p.pid, command == ID_SUSPEND);
        MessageBoxW(hwnd, ok ? L"Операцію виконано для доступних потоків." :
                    L"Не вдалося виконати операцію для всіх потоків. Деякі потоки можуть бути недоступні.",
                    L"OMASTRO RESCUE", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    }
}

static LRESULT CALLBACK ProcessWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        HWND title = CreateWindowW(L"STATIC", L"ДИСПЕТЧЕР ПРОЦЕСІВ", WS_CHILD | WS_VISIBLE,
                                   18, 12, 500, 30, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(title, g_titleFont);
        HWND note = CreateWindowW(L"STATIC",
            L"Критичні процеси захищені. Позначка критичності — внутрішня оцінка OMASTRO.",
            WS_CHILD | WS_VISIBLE, 20, 46, 720, 24, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(note);

        HWND refresh = CreateWindowW(L"BUTTON", L"Оновити", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                     650, 12, 100, 32, hwnd, (HMENU)ID_REFRESH, nullptr, nullptr);
        ApplyFont(refresh);

        g_processList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            18, 80, 735, 420, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        ListView_SetExtendedListViewStyle(g_processList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        AddColumn(g_processList, 0, L"Процес", 360);
        AddColumn(g_processList, 1, L"PID", 100);
        AddColumn(g_processList, 2, L"Статус", 220);
        ApplyFont(g_processList);
        RefreshProcesses();
        return 0;
    }
    case WM_CONTEXTMENU: {
        if ((HWND)wParam == g_processList) {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (pt.x == -1 && pt.y == -1) {
                GetCursorPos(&pt);
            }
            ShowProcessMenu(hwnd, pt);
            return 0;
        }
        break;
    }
    case WM_COMMAND:
        HandleProcessCommand(hwnd, LOWORD(wParam));
        return 0;
    case WM_SIZE:
        if (g_processList) MoveWindow(g_processList, 18, 80, LOWORD(lParam) - 36, HIWORD(lParam) - 100, TRUE);
        return 0;
    case WM_DESTROY:
        g_processList = nullptr;
        g_processWindow = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void OpenProcessManager(HWND owner) {
    if (g_processWindow && IsWindow(g_processWindow)) {
        ShowWindow(g_processWindow, SW_SHOW);
        SetForegroundWindow(g_processWindow);
        RefreshProcesses();
        return;
    }
    WNDCLASSW wc{};
    wc.lpfnWndProc = ProcessWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"OMASTRO_PROCESS_MANAGER";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(BG);
    RegisterClassW(&wc);

    g_processWindow = CreateWindowExW(0, wc.lpszClassName, L"OMASTRO RESCUE — Процеси",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 790, 570,
        owner, nullptr, wc.hInstance, nullptr);
    if (g_processWindow) ShowWindow(g_processWindow, SW_SHOW);
}


struct AutoEntry { std::wstring source, name, value; };

static std::vector<AutoEntry> g_autoEntries;

static void AddRegistryEntries(HKEY root, const wchar_t* path, const wchar_t* label) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, path, 0, KEY_READ, &key) != ERROR_SUCCESS) return;
    for (DWORD i = 0; ; ++i) {
        wchar_t name[512]{};
        BYTE data[4096]{};
        DWORD nameLen = (DWORD)(sizeof(name) / sizeof(name[0]));
        DWORD dataLen = sizeof(data), type = 0;
        LONG rc = RegEnumValueW(key, i, name, &nameLen, nullptr, &type, data, &dataLen);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc != ERROR_SUCCESS) continue;
        std::wstring value;
        if (type == REG_SZ || type == REG_EXPAND_SZ) {
            value.assign(reinterpret_cast<wchar_t*>(data), dataLen / sizeof(wchar_t));
            while (!value.empty() && value.back() == L'\0') value.pop_back();
        } else if (type == REG_DWORD && dataLen >= sizeof(DWORD)) {
            value = L"DWORD: " + std::to_wstring(*reinterpret_cast<DWORD*>(data));
        } else {
            value = L"(тип даних: " + std::to_wstring(type) + L")";
        }
        g_autoEntries.push_back({ label, nameLen ? name : L"(за замовчуванням)", value });
    }
    RegCloseKey(key);
}

static void AddStartupFolder(const std::wstring& folder, const wchar_t* label) {
    if (folder.empty()) return;
    std::wstring pattern = folder + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L"..") &&
            !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            g_autoEntries.push_back({ label, fd.cFileName, folder + L"\\" + fd.cFileName });
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void RefreshAutoEntries() {
    if (!g_autoList) return;
    ListView_DeleteAllItems(g_autoList);
    g_autoEntries.clear();
    AddRegistryEntries(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKCU\\...\\Run");
    AddRegistryEntries(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"HKCU\\...\\RunOnce");
    AddRegistryEntries(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKLM\\...\\Run");
    AddRegistryEntries(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"HKLM\\...\\RunOnce");
    AddRegistryEntries(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", L"Winlogon (перегляд)");
    AddRegistryEntries(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Windows", L"AppInit_DLLs (перегляд)");
    AddRegistryEntries(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", L"CmdLine (перегляд)");
    wchar_t path[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, SHGFP_TYPE_CURRENT, path)))
        AddStartupFolder(path, L"Автозавантаження користувача");
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_COMMON_STARTUP, nullptr, SHGFP_TYPE_CURRENT, path)))
        AddStartupFolder(path, L"Спільне автозавантаження");
    for (size_t i = 0; i < g_autoEntries.size(); ++i) {
        LVITEMW row{}; row.mask = LVIF_TEXT; row.iItem = (int)i;
        row.pszText = const_cast<LPWSTR>(g_autoEntries[i].source.c_str());
        int n = ListView_InsertItem(g_autoList, &row);
        ListView_SetItemText(g_autoList, n, 1, const_cast<LPWSTR>(g_autoEntries[i].name.c_str()));
        ListView_SetItemText(g_autoList, n, 2, const_cast<LPWSTR>(g_autoEntries[i].value.c_str()));
    }
}

static LRESULT CALLBACK AutoWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HWND heading = CreateWindowW(L"STATIC", L"АВТОЗАПУСК WINDOWS — ПЕРЕГЛЯД",
            WS_CHILD | WS_VISIBLE, 18, 10, 700, 28, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(heading, g_titleFont);
        HWND warning = CreateWindowW(L"STATIC",
            L"Режим лише для перегляду. Системні ключі Winlogon, AppInit_DLLs і CmdLine не змінюються.",
            WS_CHILD | WS_VISIBLE, 20, 42, 900, 24, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(warning);
        HWND refresh = CreateWindowW(L"BUTTON", L"Оновити", WS_CHILD | WS_VISIBLE,
            20, 75, 120, 34, hwnd, (HMENU)ID_AUTO_REFRESH, nullptr, nullptr);
        ApplyFont(refresh);
        HWND scheduler = CreateWindowW(L"BUTTON", L"Планувальник завдань", WS_CHILD | WS_VISIBLE,
            150, 75, 210, 34, hwnd, (HMENU)ID_AUTO_SCHEDULER, nullptr, nullptr);
        ApplyFont(scheduler);
        HWND folder = CreateWindowW(L"BUTTON", L"Папка автозапуску", WS_CHILD | WS_VISIBLE,
            370, 75, 180, 34, hwnd, (HMENU)ID_AUTO_OPEN_FOLDER, nullptr, nullptr);
        ApplyFont(folder);
        g_autoList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            18, 120, 900, 480, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        ListView_SetExtendedListViewStyle(g_autoList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        AddColumn(g_autoList, 0, L"Джерело", 250);
        AddColumn(g_autoList, 1, L"Назва", 220);
        AddColumn(g_autoList, 2, L"Команда / шлях / дані", 420);
        ApplyFont(g_autoList);
        RefreshAutoEntries();
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_AUTO_REFRESH) RefreshAutoEntries();
        else if (LOWORD(wp) == ID_AUTO_SCHEDULER)
            ShellExecuteW(hwnd, L"open", L"taskschd.msc", nullptr, nullptr, SW_SHOWNORMAL);
        else if (LOWORD(wp) == ID_AUTO_OPEN_FOLDER) {
            wchar_t path[MAX_PATH]{};
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, SHGFP_TYPE_CURRENT, path)))
                ShellExecuteW(hwnd, L"open", path, nullptr, nullptr, SW_SHOWNORMAL);
        }
        return 0;
    case WM_SIZE:
        if (g_autoList) MoveWindow(g_autoList, 18, 120, LOWORD(lp) - 36, HIWORD(lp) - 140, TRUE);
        return 0;
    case WM_DESTROY: g_autoList = nullptr; g_autoWindow = nullptr; return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void OpenAutoManager(HWND owner) {
    if (g_autoWindow && IsWindow(g_autoWindow)) {
        ShowWindow(g_autoWindow, SW_SHOW); SetForegroundWindow(g_autoWindow); RefreshAutoEntries(); return;
    }
    WNDCLASSW wc{}; wc.lpfnWndProc = AutoWindowProc; wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"OMASTRO_AUTOSTART"; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(BG); RegisterClassW(&wc);
    g_autoWindow = CreateWindowExW(0, wc.lpszClassName, L"OMASTRO RESCUE — Автозапуск",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 960, 680, owner, nullptr, wc.hInstance, nullptr);
    if (g_autoWindow) ShowWindow(g_autoWindow, SW_SHOW);
}

static void CreateButton(HWND parent, const wchar_t* text, int id, int x, int y, int width = 220) {
    HWND b = CreateWindowW(L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                           x, y, width, 42, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    ApplyFont(b);
}

static LRESULT CALLBACK MainWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_CREATE) {
        g_font = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_titleFont = CreateFontW(30, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

        HWND title = CreateWindowW(L"STATIC", L"OMASTRO RESCUE", WS_CHILD | WS_VISIBLE,
                                   25, 18, 650, 42, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(title, g_titleFont);

#if OMASTRO_WINRE
        HWND subtitle = CreateWindowW(L"STATIC", L"Режим відновлення WinRE • Українська мова",
            WS_CHILD | WS_VISIBLE, 28, 65, 680, 25, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(subtitle);
        CreateButton(hwnd, L"Перевірка системних файлів", ID_SFC, 28, 110);
        CreateButton(hwnd, L"Командний рядок", ID_QUICK, 265, 110);
        CreateButton(hwnd, L"Інструкція WinRE", ID_FULL, 502, 110);
#else
        HWND subtitle = CreateWindowW(L"STATIC", L"Захист Windows • Українська мова",
            WS_CHILD | WS_VISIBLE, 28, 65, 680, 25, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(subtitle);
        CreateButton(hwnd, L"Швидке сканування", ID_QUICK, 28, 110);
        CreateButton(hwnd, L"Повне сканування", ID_FULL, 265, 110);
        CreateButton(hwnd, L"Перевірка Windows (SFC)", ID_SFC, 502, 110);
        CreateButton(hwnd, L"Перевірка цілісності", ID_VERIFY, 28, 162);
        CreateButton(hwnd, L"Папка системних шрифтів", ID_FONTS, 265, 162);
        CreateButton(hwnd, L"Безпека Windows", ID_SECURITY, 502, 162);
        CreateButton(hwnd, L"Диспетчер процесів", ID_TASKS, 28, 214);
        CreateButton(hwnd, L"Автозапуск і реєстр", ID_AUTOSTART, 265, 214);
        CreateButton(hwnd, L"Планувальник завдань", ID_SCHEDULER, 502, 214);
#endif

        g_logBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
            L"Програму запущено.\r\n• Інтерфейс використовує Segoe UI та Unicode.\r\n• Розробник: Omastro.",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            28, 275, 694, 245, hwnd, nullptr, nullptr, nullptr);
        ApplyFont(g_logBox);
        return 0;
    }

    if (msg == WM_COMMAND) {
        switch (LOWORD(wParam)) {
#if OMASTRO_WINRE
        case ID_SFC:
            LogMessage(L"Перевірте правильну літеру Windows. Приклад: sfc /scannow /offbootdir=D:\\\\ /offwindir=D:\\\\Windows.");
            RunElevated(L"cmd.exe", L"/k", L"Командний рядок для офлайн-перевірки");
            break;
        case ID_QUICK:
            RunElevated(L"cmd.exe", L"/k", L"Командний рядок");
            break;
        case ID_FULL:
            LogMessage(L"У WinRE літера системного диска може відрізнятися від C:. Перевірте наявність папки Windows перед запуском SFC.");
            break;
#else
        case ID_QUICK:
            RunElevated(L"powershell.exe", L"-NoProfile -Command Start-MpScan -ScanType QuickScan", L"Швидке сканування Microsoft Defender");
            break;
        case ID_FULL:
            RunElevated(L"powershell.exe", L"-NoProfile -Command Start-MpScan -ScanType FullScan", L"Повне сканування Microsoft Defender");
            break;
        case ID_SFC:
            RunElevated(L"cmd.exe", L"/k sfc /scannow", L"Перевірка та відновлення системних файлів");
            break;
        case ID_VERIFY:
            RunElevated(L"cmd.exe", L"/k sfc /verifyonly", L"Перевірка цілісності без ремонту");
            break;
        case ID_FONTS:
            ShellExecuteW(nullptr, L"open", L"C:\\Windows\\Fonts", nullptr, nullptr, SW_SHOWNORMAL);
            LogMessage(L"Не видаляйте системні шрифти вручну.");
            break;
        case ID_SECURITY:
            ShellExecuteW(nullptr, L"open", L"windowsdefender:", nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case ID_TASKS:
            OpenProcessManager(hwnd);
            break;
        case ID_AUTOSTART:
            OpenAutoManager(hwnd);
            break;
        case ID_SCHEDULER:
            OpenAutoManager(hwnd);
            break;
#endif
        }
        return 0;
    }

    if (msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, WHITE);
        SetBkColor(dc, msg == WM_CTLCOLOREDIT ? PANEL : BG);
        static HBRUSH bgBrush = CreateSolidBrush(BG);
        static HBRUSH panelBrush = CreateSolidBrush(PANEL);
        return (LRESULT)(msg == WM_CTLCOLOREDIT ? panelBrush : bgBrush);
    }

    if (msg == WM_DESTROY) {
        if (g_font) DeleteObject(g_font);
        if (g_titleFont) DeleteObject(g_titleFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&controls);

    WNDCLASSW wc{};
    wc.lpfnWndProc = MainWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"OMASTRO_RESCUE_MAIN";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(BG);
    RegisterClassW(&wc);

    HWND window = CreateWindowW(wc.lpszClassName, L"OMASTRO RESCUE v3.0",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 770, 590, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;

    ShowWindow(window, show);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return (int)message.wParam;
}
