
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <winreg.h>
#include <string>
#include <vector>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <algorithm>

namespace fs = std::filesystem;

// =====================================================
// OMASTRO RESCUE 2.0
// =====================================================

HWND mainWindow = nullptr;
HWND tabs = nullptr;
HWND listView = nullptr;
HWND statusBar = nullptr;
HWND pathEdit = nullptr;
HWND goButton = nullptr;
HWND refreshButton = nullptr;

int currentPage = 0;
std::wstring currentPath = L"C:\\";

const wchar_t* APP_NAME = L"OMASTRO RESCUE";

enum Pages
{
    PAGE_HOME,
    PAGE_PROCESSES,
    PAGE_EXPLORER,
    PAGE_REGISTRY,
    PAGE_STARTUP,
    PAGE_SECURITY,
    PAGE_SETTINGS
};

// =====================================================
// UI HELPERS
// =====================================================

void Status(const std::wstring& text)
{
    if (statusBar)
        SetWindowTextW(statusBar, text.c_str());
}

void ClearColumns()
{
    SendMessageW(listView, LVM_DELETEALLITEMS, 0, 0);

    HWND header = (HWND)SendMessageW(
        listView, LVM_GETHEADER, 0, 0
    );

    if (header)
    {
        int count = Header_GetItemCount(header);

        for (int i = count - 1; i >= 0; --i)
            SendMessageW(listView, LVM_DELETECOLUMN, i, 0);
    }
}

void AddColumn(int index, const wchar_t* name, int width)
{
    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.pszText = const_cast<LPWSTR>(name);
    col.cx = width;
    col.iSubItem = index;

    SendMessageW(
        listView,
        LVM_INSERTCOLUMNW,
        index,
        reinterpret_cast<LPARAM>(&col)
    );
}

void AddRow(
    const std::wstring& a,
    const std::wstring& b = L"",
    const std::wstring& c = L"")
{
    int index = (int)SendMessageW(
        listView, LVM_GETITEMCOUNT, 0, 0
    );

    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = index;
    item.pszText = const_cast<LPWSTR>(a.c_str());

    SendMessageW(
        listView,
        LVM_INSERTITEMW,
        0,
        reinterpret_cast<LPARAM>(&item)
    );

    LVITEMW sub{};
    sub.iSubItem = 1;
    sub.pszText = const_cast<LPWSTR>(b.c_str());

    SendMessageW(
        listView,
        LVM_SETITEMTEXTW,
        index,
        reinterpret_cast<LPARAM>(&sub)
    );

    sub.iSubItem = 2;
    sub.pszText = const_cast<LPWSTR>(c.c_str());

    SendMessageW(
        listView,
        LVM_SETITEMTEXTW,
        index,
        reinterpret_cast<LPARAM>(&sub)
    );
}

void PrepareList(
    const wchar_t* first = L"Назва",
    const wchar_t* second = L"Інформація",
    const wchar_t* third = L"Деталі")
{
    ClearColumns();

    AddColumn(0, first, 260);
    AddColumn(1, second, 220);
    AddColumn(2, third, 430);
}

std::wstring GetWindowsDirectory()
{
    wchar_t buffer[MAX_PATH]{};
    GetWindowsDirectoryW(buffer, MAX_PATH);
    return buffer;
}

// =====================================================
// HOME
// =====================================================

void ShowHome()
{
    PrepareList();

    AddRow(L"OMASTRO RESCUE", L"Версія 2.0", L"Системний помічник");

    OSVERSIONINFOEXW os{};
    os.dwOSVersionInfoSize = sizeof(os);

    AddRow(
        L"Система",
        L"Windows",
        GetWindowsDirectory()
    );

    wchar_t computer[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD computerSize = MAX_COMPUTERNAME_LENGTH + 1;

    if (GetComputerNameW(computer, &computerSize))
        AddRow(L"Комп'ютер", computer);

    wchar_t user[256]{};
    DWORD userSize = 256;

    if (GetUserNameW(user, &userSize))
        AddRow(L"Користувач", user);

    SYSTEM_INFO info{};
    GetSystemInfo(&info);

    AddRow(
        L"Архітектура",
        info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64
            ? L"x64" : L"Інша"
    );

    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);

    if (GlobalMemoryStatusEx(&memory))
    {
        AddRow(
            L"Оперативна пам'ять",
            std::to_wstring(
                memory.ullTotalPhys / (1024 * 1024)
            ) + L" MB"
        );

        AddRow(
            L"Вільна пам'ять",
            std::to_wstring(
                memory.ullAvailPhys / (1024 * 1024)
            ) + L" MB"
        );
    }

    AddRow(L"Статус", L"Програма запущена");
    AddRow(L"Режим", L"Перегляд системи");
    AddRow(L"Реєстр", L"Тільки читання");
    AddRow(L"Захист", L"Без автоматичного видалення");

    Status(L"OMASTRO RESCUE готовий.");
}

// =====================================================
// PROCESS MANAGER
// =====================================================

void ShowProcesses()
{
    PrepareList(
        L"Процес",
        L"PID",
        L"Потік процесів"
    );

    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPPROCESS, 0
    );

    if (snapshot == INVALID_HANDLE_VALUE)
    {
        Status(L"Не вдалося отримати процеси.");
        return;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snapshot, &entry))
    {
        do
        {
            AddRow(
                entry.szExeFile,
                std::to_wstring(entry.th32ProcessID),
                std::to_wstring(entry.cntThreads) + L" потоків"
            );
        }
        while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    Status(L"Список процесів оновлено.");
}

// =====================================================
// FILE EXPLORER
// =====================================================

void ShowExplorer()
{
    PrepareList(
        L"Файл або папка",
        L"Тип",
        L"Повний шлях"
    );

    std::error_code error;

    if (!fs::exists(currentPath, error) ||
        !fs::is_directory(currentPath, error))
    {
        Status(L"Папку не знайдено або доступ заборонено.");
        return;
    }

    for (fs::directory_iterator it(
        currentPath,
        fs::directory_options::skip_permission_denied,
        error), end;
        !error && it != end;
        it.increment(error))
    {
        const auto& entry = *it;

        std::wstring type =
            entry.is_directory(error) ? L"Папка" : L"Файл";

        AddRow(
            entry.path().filename().wstring(),
            type,
            entry.path().wstring()
        );
    }

    Status(L"Поточна папка: " + currentPath);
}

void NavigateExplorer()
{
    wchar_t buffer[2048]{};

    GetWindowTextW(pathEdit, buffer, 2048);

    if (buffer[0] == L'\0')
        return;

    currentPath = buffer;
    ShowExplorer();
}

// =====================================================
// REGISTRY VIEWER
// =====================================================

void ShowRegistry()
{
    PrepareList(
        L"Розділ",
        L"Тип",
        L"Шлях"
    );

    HKEY key = nullptr;

    LONG result = RegOpenKeyExW(
        HKEY_LOCAL_MACHINE,
        L"SOFTWARE",
        0,
        KEY_READ,
        &key
    );

    if (result != ERROR_SUCCESS)
    {
        Status(L"Не вдалося прочитати реєстр.");
        return;
    }

    DWORD index = 0;

    while (true)
    {
        wchar_t name[512]{};
        DWORD size = 512;

        result = RegEnumKeyExW(
            key,
            index++,
            name,
            &size,
            nullptr,
            nullptr,
            nullptr,
            nullptr
        );

        if (result != ERROR_SUCCESS)
            break;

        AddRow(
            name,
            L"Розділ",
            L"HKEY_LOCAL_MACHINE\\SOFTWARE"
        );
    }

    RegCloseKey(key);

    Status(L"Реєстр відкрито в режимі читання.");
}

// =====================================================
// STARTUP VIEWER
// =====================================================

void ReadStartupKey(HKEY root, const wchar_t* path)
{
    HKEY key = nullptr;

    if (RegOpenKeyExW(
        root, path, 0, KEY_READ, &key
    ) != ERROR_SUCCESS)
        return;

    DWORD index = 0;

    while (true)
    {
        wchar_t name[512]{};
        BYTE data[2048]{};

        DWORD nameSize = 512;
        DWORD dataSize = sizeof(data);
        DWORD type = 0;

        LONG result = RegEnumValueW(
            key,
            index++,
            name,
            &nameSize,
            nullptr,
            &type,
            data,
            &dataSize
        );

        if (result != ERROR_SUCCESS)
            break;

        std::wstring value = L"Інші дані";

        if (type == REG_SZ || type == REG_EXPAND_SZ)
        {
            value.assign(
                reinterpret_cast<wchar_t*>(data),
                dataSize / sizeof(wchar_t)
            );

            while (!value.empty() && value.back() == L'\0')
                value.pop_back();
        }

        AddRow(name, value, path);
    }

    RegCloseKey(key);
}

void ShowStartup()
{
    PrepareList(
        L"Програма",
        L"Команда",
        L"Розділ"
    );

    const wchar_t* paths[] = {
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce"
    };

    for (const wchar_t* path : paths)
    {
        ReadStartupKey(HKEY_CURRENT_USER, path);
        ReadStartupKey(HKEY_LOCAL_MACHINE, path);
    }

    Status(L"Перегляд автозапуску завершено.");
}

// =====================================================
// BASIC FILE CHECK
// =====================================================

bool HasSuspiciousExtension(const std::wstring& name)
{
    std::wstring lower = name;

    std::transform(
        lower.begin(), lower.end(),
        lower.begin(),
        towlower
    );

    const wchar_t* extensions[] = {
        L".scr",
        L".pif",
        L".bat",
        L".cmd",
        L".vbs",
        L".js"
    };

    for (const wchar_t* ext : extensions)
    {
        size_t position = lower.rfind(ext);

        if (position != std::wstring::npos &&
            position + wcslen(ext) == lower.size())
            return true;
    }

    return false;
}

void ScanFolder(const fs::path& folder)
{
    std::error_code error;

    if (!fs::exists(folder, error) ||
        !fs::is_directory(folder, error))
        return;

    for (fs::directory_iterator it(
        folder,
        fs::directory_options::skip_permission_denied,
        error), end;
        !error && it != end;
        it.increment(error))
    {
        const auto& entry = *it;

        if (entry.is_directory(error))
            continue;

        std::wstring name =
            entry.path().filename().wstring();

        if (HasSuspiciousExtension(name))
        {
            AddRow(
                name,
                L"Потрібна перевірка",
                entry.path().wstring()
            );
        }
    }
}

void ShowSecurity()
{
    PrepareList(
        L"Файл",
        L"Результат",
        L"Шлях"
    );

    AddRow(
        L"Перевірка",
        L"Починається",
        L"Документи користувача"
    );

    wchar_t profile[MAX_PATH]{};

    if (SHGetFolderPathW(
        nullptr,
        CSIDL_PROFILE,
        nullptr,
        SHGFP_TYPE_CURRENT,
        profile
    ) == S_OK)
    {
        fs::path base(profile);

        ScanFolder(base / L"Desktop");
        ScanFolder(base / L"Downloads");
        ScanFolder(base / L"Documents");
    }

    Status(
        L"Перевірка завершена. Знайдені файли не видаляються."
    );
}

// =====================================================
// SETTINGS
// =====================================================

void ShowSettings()
{
    PrepareList();

    AddRow(L"Назва", L"OMASTRO RESCUE");
    AddRow(L"Версія", L"2.0");
    AddRow(L"Мова", L"Українська");
    AddRow(L"Реєстр", L"Тільки читання");
    AddRow(L"Автозапуск", L"Тільки перегляд");
    AddRow(L"Перевірка", L"Базова перевірка розширень");
    AddRow(L"Видалення файлів", L"Не виконується");
    AddRow(L"Режим", L"Windows / обмежений WinRE");

    Status(L"Налаштування OMASTRO RESCUE.");
}

// =====================================================
// PAGE ROUTER
// =====================================================

void ShowPage(int page)
{
    currentPage = page;

    if (page == PAGE_HOME)
        ShowHome();
    else if (page == PAGE_PROCESSES)
        ShowProcesses();
    else if (page == PAGE_EXPLORER)
        ShowExplorer();
    else if (page == PAGE_REGISTRY)
        ShowRegistry();
    else if (page == PAGE_STARTUP)
        ShowStartup();
    else if (page == PAGE_SECURITY)
        ShowSecurity();
    else if (page == PAGE_SETTINGS)
        ShowSettings();

    bool explorer = (page == PAGE_EXPLORER);

    ShowWindow(pathEdit, explorer ? SW_SHOW : SW_HIDE);
    ShowWindow(goButton, explorer ? SW_SHOW : SW_HIDE);
}

// =====================================================
// INTERFACE
// =====================================================

void CreateInterface(HWND hwnd)
{
    tabs = CreateWindowExW(
        0,
        WC_TABCONTROLW,
        L"",
        WS_CHILD | WS_VISIBLE,
        10, 10, 960, 35,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    const wchar_t* names[] = {
        L"Головна",
        L"Процеси",
        L"Провідник",
        L"Реєстр",
        L"Автозапуск",
        L"Безпека",
        L"Налаштування"
    };

    for (int i = 0; i < 7; i++)
    {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<LPWSTR>(names[i]);

        SendMessageW(
            tabs,
            TCM_INSERTITEMW,
            i,
            reinterpret_cast<LPARAM>(&item)
        );
    }

    pathEdit = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"C:\\",
        WS_CHILD | ES_AUTOHSCROLL,
        10, 52, 700, 28,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    goButton = CreateWindowExW(
        0,
        L"BUTTON",
        L"Перейти",
        WS_CHILD | BS_PUSHBUTTON,
        720, 52, 100, 28,
        hwnd,
        (HMENU)1001,
        GetModuleHandleW(nullptr),
        nullptr
    );

    refreshButton = CreateWindowExW(
        0,
        L"BUTTON",
        L"Оновити",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        830, 52, 110, 28,
        hwnd,
        (HMENU)1002,
        GetModuleHandleW(nullptr),
        nullptr
    );

    listView = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        WC_LISTVIEWW,
        L"",
        WS_CHILD | WS_VISIBLE |
        LVS_REPORT | LVS_SINGLESEL,
        10, 88, 960, 500,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    SendMessageW(
        listView,
        LVM_SETEXTENDEDLISTVIEWSTYLE,
        0,
        LVS_EX_FULLROWSELECT |
        LVS_EX_GRIDLINES |
        LVS_EX_DOUBLEBUFFER
    );

    statusBar = CreateWindowExW(
        0,
        L"STATIC",
        L"OMASTRO RESCUE готовий.",
        WS_CHILD | WS_VISIBLE,
        10, 595, 960, 25,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    ShowPage(PAGE_HOME);
}

// =====================================================
// WINDOW PROCEDURE
// =====================================================

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        CreateInterface(hwnd);
        return 0;

    case WM_COMMAND:
        if (LOWORD(wParam) == 1001)
        {
            NavigateExplorer();
            return 0;
        }

        if (LOWORD(wParam) == 1002)
        {
            ShowPage(currentPage);
            return 0;
        }
        break;

    case WM_NOTIFY:
    {
        NMHDR* header = reinterpret_cast<NMHDR*>(lParam);

        if (header->hwndFrom == tabs &&
            header->code == TCN_SELCHANGE)
        {
            int selected = (int)SendMessageW(
                tabs, TCM_GETCURSEL, 0, 0
            );

            ShowPage(selected);
        }

        return 0;
    }

    case WM_SIZE:
    {
        int width = LOWORD(lParam);
        int height = HIWORD(lParam);

        if (tabs)
            MoveWindow(tabs, 10, 10, width - 20, 35, TRUE);

        if (pathEdit)
            MoveWindow(pathEdit, 10, 52, width - 280, 28, TRUE);

        if (goButton)
            MoveWindow(goButton, width - 260, 52, 100, 28, TRUE);

        if (refreshButton)
            MoveWindow(refreshButton, width - 150, 52, 140, 28, TRUE);

        if (listView)
            MoveWindow(
                listView,
                10, 88,
                width - 20,
                height - 123,
                TRUE
            );

        if (statusBar)
            MoveWindow(
                statusBar,
                10,
                height - 30,
                width - 20,
                22,
                TRUE
            );

        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(
        hwnd, message, wParam, lParam
    );
}

// =====================================================
// APPLICATION ENTRY
// =====================================================

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int show)
{
    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC =
        ICC_LISTVIEW_CLASSES |
        ICC_TAB_CLASSES;

    InitCommonControlsEx(&controls);

    WNDCLASSW wc{};

    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = instance;
    wc.lpszClassName = L"OMASTRO_RESCUE_WINDOW";
    wc.hCursor = LoadCursorW(
        nullptr,
        MAKEINTRESOURCEW(32512)
    );
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    if (!RegisterClassW(&wc))
        return 1;

    mainWindow = CreateWindowExW(
        0,
        wc.lpszClassName,
        APP_NAME,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1000,
        700,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!mainWindow)
        return 1;

    ShowWindow(mainWindow, show);
    UpdateWindow(mainWindow);

    MSG msg{};

    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}
