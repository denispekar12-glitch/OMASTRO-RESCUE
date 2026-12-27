
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <taskschd.h>
#include <oleauto.h>
#include <string>
#include <filesystem>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "shell32.lib")

namespace fs = std::filesystem;

HWND hTabs, hList, hStatus, hRefresh;
HFONT hFont;
int currentTab = 0;

const wchar_t* tabNames[] = {
    L"Процеси",
    L"Файли",
    L"Автозапуск",
    L"Реєстр",
    L"Планувальник",
    L"Налаштування"
};

void AddRow(const std::wstring& a,
            const std::wstring& b,
            const std::wstring& c)
{
    int index = ListView_GetItemCount(hList);

    LVITEMW item = {};
    item.mask = LVIF_TEXT;
    item.iItem = index;
    item.pszText = const_cast<LPWSTR>(a.c_str());

    ListView_InsertItem(hList, &item);
    ListView_SetItemText(hList, index, 1,
        const_cast<LPWSTR>(b.c_str()));
    ListView_SetItemText(hList, index, 2,
        const_cast<LPWSTR>(c.c_str()));
}

void ClearList()
{
    ListView_DeleteAllItems(hList);
}

void SetStatus(const wchar_t* text)
{
    SetWindowTextW(hStatus, text);
}

void ShowProcesses()
{
    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPPROCESS, 0);

    if (snapshot == INVALID_HANDLE_VALUE)
    {
        SetStatus(L"Не вдалося отримати список процесів.");
        return;
    }

    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snapshot, &entry))
    {
        do
        {
            AddRow(
                entry.szExeFile,
                std::to_wstring(entry.th32ProcessID),
                std::to_wstring(entry.cntThreads)
            );
        }
        while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    SetStatus(L"Список процесів оновлено.");
}

void ShowFiles()
{
    std::error_code error;

    for (const auto& item :
         fs::directory_iterator(L"C:\\", error))
    {
        std::wstring name =
            item.path().filename().wstring();

        std::wstring type =
            item.is_directory(error) ? L"Папка" : L"Файл";

        std::wstring size = L"-";

        if (item.is_regular_file(error))
        {
            auto bytes = item.file_size(error);
            if (!error)
                size = std::to_wstring(bytes) + L" байт";
        }

        AddRow(name, type, size);
    }

    SetStatus(L"Перегляд диска C:\\. ");
}

void ReadRunKey(HKEY root, const wchar_t* path)
{
    HKEY key = nullptr;

    if (RegOpenKeyExW(
        root, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return;

    wchar_t name[512];
    wchar_t data[2048];

    for (DWORD i = 0; ; ++i)
    {
        DWORD nameSize = 512;
        DWORD dataSize = sizeof(data);
        DWORD type = 0;

        LONG result = RegEnumValueW(
            key, i, name, &nameSize,
            nullptr, &type,
            reinterpret_cast<LPBYTE>(data),
            &dataSize
        );

        if (result != ERROR_SUCCESS)
            break;

        if (type == REG_SZ || type == REG_EXPAND_SZ)
        {
            data[2047] = L'\0';
            AddRow(name, data, L"Автозапуск");
        }
    }

    RegCloseKey(key);
}

void ShowStartup()
{
    ReadRunKey(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
    );

    ReadRunKey(
        HKEY_LOCAL_MACHINE,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
    );

    SetStatus(
        L"Перегляд записів автозапуску. Режим читання."
    );
}

void ShowRegistry()
{
    AddRow(L"HKEY_CURRENT_USER",
           L"Поточний користувач",
           L"Доступний для перегляду");

    AddRow(L"HKEY_LOCAL_MACHINE",
           L"Налаштування комп'ютера",
           L"Доступний для перегляду");

    AddRow(L"HKEY_CLASSES_ROOT",
           L"Типи файлів і компоненти",
           L"Доступний для перегляду");

    AddRow(L"HKEY_USERS",
           L"Профілі користувачів",
           L"Доступний для перегляду");

    AddRow(L"HKEY_CURRENT_CONFIG",
           L"Поточна конфігурація",
           L"Доступний для перегляду");

    SetStatus(
        L"Реєстр: інформаційний режим. Зміни вимкнені."
    );
}

void ShowScheduledTasks()
{
    HRESULT hr = CoInitializeEx(
        nullptr, COINIT_APARTMENTTHREADED);

    bool initialized = SUCCEEDED(hr);

    ITaskService* service = nullptr;
    ITaskFolder* folder = nullptr;
    ITaskCollection* tasks = nullptr;

    hr = CoCreateInstance(
        CLSID_TaskScheduler,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_ITaskService,
        reinterpret_cast<void**>(&service)
    );

    if (FAILED(hr))
    {
        SetStatus(L"Не вдалося підключитися до планувальника.");
        if (initialized) CoUninitialize();
        return;
    }

    VARIANT empty;
    VariantInit(&empty);

    hr = service->Connect(empty, empty, empty, empty);

    if (SUCCEEDED(hr))
    {
        BSTR path = SysAllocString(L"\\");
        hr = service->GetFolder(path, &folder);
        SysFreeString(path);
    }

    if (SUCCEEDED(hr))
        hr = folder->GetTasks(TASK_ENUM_HIDDEN, &tasks);

    if (SUCCEEDED(hr))
    {
        LONG count = 0;
        tasks->get_Count(&count);

        for (LONG i = 1; i <= count; ++i)
        {
            VARIANT index;
            VariantInit(&index);
            index.vt = VT_I4;
            index.lVal = i;

            IRegisteredTask* task = nullptr;

            if (SUCCEEDED(tasks->get_Item(index, &task)))
            {
                BSTR name = nullptr;
                TASK_STATE state;

                task->get_Name(&name);
                task->get_State(&state);

                std::wstring stateText =
                    state == TASK_STATE_READY ? L"Готове" :
                    state == TASK_STATE_RUNNING ? L"Виконується" :
                    state == TASK_STATE_DISABLED ? L"Вимкнене" :
                    L"Інший стан";

                AddRow(
                    name ? name : L"Без назви",
                    stateText,
                    L"Заплановане завдання"
                );

                if (name) SysFreeString(name);
                task->Release();
            }

            VariantClear(&index);
        }

        SetStatus(L"Список завдань оновлено.");
    }
    else
    {
        SetStatus(L"Не вдалося прочитати список завдань.");
    }

    if (tasks) tasks->Release();
    if (folder) folder->Release();
    if (service) service->Release();

    if (initialized)
        CoUninitialize();
}

void ShowSettings()
{
    AddRow(L"Мова", L"Українська", L"Активна");
    AddRow(L"Шрифт", L"Segoe UI", L"Інтерфейс");
    AddRow(L"Тема", L"Світла", L"Поточна");
    AddRow(L"PowerShell", L"Не використовується",
           L"Системні функції через Windows API");

    SetStatus(L"Налаштування OMASTRO RESCUE.");
}

void RefreshPage()
{
    ClearList();

    switch (currentTab)
    {
    case 0: ShowProcesses(); break;
    case 1: ShowFiles(); break;
    case 2: ShowStartup(); break;
    case 3: ShowRegistry(); break;
    case 4: ShowScheduledTasks(); break;
    case 5: ShowSettings(); break;
    }
}

void CreateColumns()
{
    const wchar_t* names[] = {
        L"Назва",
        L"Інформація",
        L"Тип / стан"
    };

    int widths[] = { 270, 290, 220 };

    for (int i = 0; i < 3; ++i)
    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.pszText = const_cast<LPWSTR>(names[i]);
        col.cx = widths[i];

        ListView_InsertColumn(hList, i, &col);
    }
}

LRESULT CALLBACK WindowProc(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        hFont = CreateFontW(
            18, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE,
            DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY,
            DEFAULT_PITCH,
            L"Segoe UI"
        );

        HWND title = CreateWindowW(
            L"STATIC",
            L"OMASTRO RESCUE.",
            WS_CHILD | WS_VISIBLE,
            18, 12, 600, 38,
            hwnd, nullptr, nullptr, nullptr
        );

        SendMessageW(title, WM_SETFONT,
                     (WPARAM)hFont, TRUE);

        hTabs = CreateWindowW(
            WC_TABCONTROLW, L"",
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
            15, 55, 950, 45,
            hwnd, nullptr, nullptr, nullptr
        );

        for (int i = 0; i < 6; ++i)
        {
            TCITEMW item = {};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<LPWSTR>(tabNames[i]);
            TabCtrl_InsertItem(hTabs, i, &item);
        }

        hRefresh = CreateWindowW(
            L"BUTTON", L"Оновити",
            WS_CHILD | WS_VISIBLE,
            820, 110, 120, 35,
            hwnd, (HMENU)200, nullptr, nullptr
        );

        hList = CreateWindowW(
            WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE |
            LVS_REPORT | LVS_SINGLESEL,
            15, 155, 950, 440,
            hwnd, nullptr, nullptr, nullptr
        );

        ListView_SetExtendedListViewStyle(
            hList,
            LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES
        );

        CreateColumns();

        hStatus = CreateWindowW(
            L"STATIC",
            L"Система готова.",
            WS_CHILD | WS_VISIBLE,
            18, 605, 900, 30,
            hwnd, nullptr, nullptr, nullptr
        );

        SendMessageW(hRefresh, WM_SETFONT,
                     (WPARAM)hFont, TRUE);
        SendMessageW(hList, WM_SETFONT,
                     (WPARAM)hFont, TRUE);
        SendMessageW(hStatus, WM_SETFONT,
                     (WPARAM)hFont, TRUE);

        RefreshPage();
        break;
    }

    case WM_COMMAND:
        if (LOWORD(wp) == 200)
            RefreshPage();
        break;

    case WM_NOTIFY:
        if (((LPNMHDR)lp)->hwndFrom == hTabs &&
            ((LPNMHDR)lp)->code == TCN_SELCHANGE)
        {
            currentTab = TabCtrl_GetCurSel(hTabs);
            RefreshPage();
        }
        break;

    case WM_DESTROY:
        if (hFont) DeleteObject(hFont);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    return 0;
}

int WINAPI WinMain(
    HINSTANCE instance,
    HINSTANCE,
    LPSTR,
    int show)
{
    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&controls);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"OMASTRO_RESCUE_MAIN";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(
        wc.lpszClassName,
        L"OMASTRO RESCUE.",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        1000, 700,
        nullptr, nullptr, instance, nullptr
    );

    if (!hwnd)
        return 1;

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG message;

    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
