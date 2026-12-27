
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <taskschd.h>
#include <oleauto.h>

#include <string>
#include <filesystem>
#include <system_error>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "shell32.lib")

namespace fs = std::filesystem;

HWND hTabs = nullptr;
HWND hList = nullptr;
HWND hStatus = nullptr;
HWND hMain = nullptr;

const wchar_t* APP_TITLE = L"OMASTRO RESCUE";
int currentPage = 0;

void SetStatus(const std::wstring& value)
{
    if (hStatus)
        SetWindowTextW(hStatus, value.c_str());
}

void ClearList()
{
    SendMessageW(hList, LVM_DELETEALLITEMS, 0, 0);
}

void AddColumn(int index, const wchar_t* title, int width)
{
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    column.pszText = const_cast<LPWSTR>(title);
    column.cx = width;
    column.iSubItem = index;

    SendMessageW(
        hList,
        LVM_INSERTCOLUMNW,
        index,
        reinterpret_cast<LPARAM>(&column)
    );
}

void AddRow(
    const std::wstring& first,
    const std::wstring& second,
    const std::wstring& third)
{
    int index = (int)SendMessageW(hList, LVM_GETITEMCOUNT, 0, 0);

    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = index;
    item.pszText = const_cast<LPWSTR>(first.c_str());

    SendMessageW(
        hList,
        LVM_INSERTITEMW,
        0,
        reinterpret_cast<LPARAM>(&item)
    );

    LVITEMW sub{};
    sub.iSubItem = 1;
    sub.pszText = const_cast<LPWSTR>(second.c_str());

    SendMessageW(
        hList,
        LVM_SETITEMTEXTW,
        index,
        reinterpret_cast<LPARAM>(&sub)
    );

    sub.iSubItem = 2;
    sub.pszText = const_cast<LPWSTR>(third.c_str());

    SendMessageW(
        hList,
        LVM_SETITEMTEXTW,
        index,
        reinterpret_cast<LPARAM>(&sub)
    );
}

void PrepareColumns()
{
    SendMessageW(hList, LVM_DELETEALLITEMS, 0, 0);

    while (SendMessageW(hList, LVM_GETHEADER, 0, 0))
    {
        int count = Header_GetItemCount(
            (HWND)SendMessageW(hList, LVM_GETHEADER, 0, 0)
        );

        if (count <= 0)
            break;

        SendMessageW(hList, LVM_DELETECOLUMN, 0, 0);
    }

    AddColumn(0, L"Назва", 260);
    AddColumn(1, L"Інформація", 220);
    AddColumn(2, L"Розташування", 430);
}

void ShowProcesses()
{
    PrepareColumns();

    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPPROCESS, 0
    );

    if (snapshot == INVALID_HANDLE_VALUE)
    {
        SetStatus(L"Не вдалося отримати список процесів.");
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
                L"Процес Windows"
            );
        }
        while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    SetStatus(L"Список запущених процесів.");
}

void ShowFiles()
{
    PrepareColumns();

    std::error_code error;
    fs::path root = L"C:\\";

    if (!fs::exists(root, error))
    {
        SetStatus(L"Диск C: недоступний.");
        return;
    }

    for (const auto& item :
        fs::directory_iterator(root, error))
    {
        if (error)
            break;

        std::wstring name =
            item.path().filename().wstring();

        std::wstring type =
            item.is_directory(error) ? L"Папка" : L"Файл";

        AddRow(
            name,
            type,
            item.path().wstring()
        );
    }

    SetStatus(L"Перегляд файлів диска C:.");
}

void ShowStartup()
{
    PrepareColumns();

    const wchar_t* paths[] = {
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce"
    };

    HKEY roots[] = {
        HKEY_CURRENT_USER,
        HKEY_LOCAL_MACHINE
    };

    for (HKEY root : roots)
    {
        for (const wchar_t* path : paths)
        {
            HKEY key = nullptr;

            if (RegOpenKeyExW(
                root, path, 0, KEY_READ, &key
            ) != ERROR_SUCCESS)
                continue;

            DWORD index = 0;
            wchar_t name[512];
            BYTE data[2048];

            while (true)
            {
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

                std::wstring value;

                if (type == REG_SZ ||
                    type == REG_EXPAND_SZ)
                {
                    value.assign(
                        reinterpret_cast<wchar_t*>(data),
                        dataSize / sizeof(wchar_t)
                    );

                    while (!value.empty() &&
                        value.back() == L'\0')
                        value.pop_back();
                }
                else
                {
                    value = L"Інші дані реєстру";
                }

                AddRow(name, value, path);
            }

            RegCloseKey(key);
        }
    }

    SetStatus(L"Перегляд записів автозапуску.");
}

void ShowRegistry()
{
    PrepareColumns();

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
        SetStatus(L"Не вдалося відкрити розділ реєстру.");
        return;
    }

    DWORD index = 0;
    wchar_t name[512];

    while (true)
    {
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
            L"Розділ реєстру",
            L"HKEY_LOCAL_MACHINE\\SOFTWARE"
        );
    }

    RegCloseKey(key);

    SetStatus(L"Реєстр Windows — режим перегляду.");
}

std::wstring TaskStateName(TASK_STATE state)
{
    switch (state)
    {
    case TASK_STATE_DISABLED:
        return L"Вимкнене";

    case TASK_STATE_QUEUED:
        return L"У черзі";

    case TASK_STATE_READY:
        return L"Готове";

    case TASK_STATE_RUNNING:
        return L"Виконується";

    default:
        return L"Невідомо";
    }
}

void ShowScheduledTasks()
{
    PrepareColumns();

    HRESULT initResult = CoInitializeEx(
        nullptr, COINIT_MULTITHREADED
    );

    bool initialized = SUCCEEDED(initResult);

    if (FAILED(initResult) &&
        initResult != RPC_E_CHANGED_MODE)
    {
        SetStatus(L"Не вдалося ініціалізувати COM.");
        return;
    }

    ITaskService* service = nullptr;

    HRESULT result = CoCreateInstance(
        CLSID_TaskScheduler,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_ITaskService,
        reinterpret_cast<void**>(&service)
    );

    if (FAILED(result) || !service)
    {
        SetStatus(L"Планувальник завдань недоступний.");
        if (initialized)
            CoUninitialize();
        return;
    }

    VARIANT empty;
    VariantInit(&empty);

    result = service->Connect(
        empty, empty, empty, empty
    );

    if (SUCCEEDED(result))
    {
        ITaskFolder* folder = nullptr;

        result = service->GetFolder(
            _bstr_t(L"\\"),
            &folder
        );

        if (SUCCEEDED(result) && folder)
        {
            IRegisteredTaskCollection* tasks = nullptr;

            result = folder->GetTasks(
                TASK_ENUM_HIDDEN,
                &tasks
            );

            if (SUCCEEDED(result) && tasks)
            {
                LONG count = 0;
                tasks->get_Count(&count);

                for (LONG i = 1; i <= count; i++)
                {
                    IRegisteredTask* task = nullptr;

                    if (FAILED(tasks->get_Item(
                        _variant_t(i), &task
                    )))
                        continue;

                    BSTR name = nullptr;
                    TASK_STATE state = TASK_STATE_UNKNOWN;

                    task->get_Name(&name);
                    task->get_State(&state);

                    std::wstring taskName =
                        name ? name : L"Без назви";

                    AddRow(
                        taskName,
                        TaskStateName(state),
                        L"Планувальник Windows"
                    );

                    if (name)
                        SysFreeString(name);

                    task->Release();
                }

                tasks->Release();
            }

            folder->Release();
        }
    }

    service->Release();

    if (initialized)
        CoUninitialize();

    SetStatus(L"Перегляд запланованих завдань.");
}

void ShowSettings()
{
    PrepareColumns();

    AddRow(L"Програма", L"OMASTRO RESCUE", L"Інформація");
    AddRow(L"Версія", L"1.0", L"Інформація");
    AddRow(L"Мова", L"Українська", L"Інтерфейс");
    AddRow(L"Режим", L"Перегляд системи", L"Безпечний режим");
    AddRow(L"Реєстр", L"Тільки читання", L"Захист");
    AddRow(L"Автозапуск", L"Тільки перегляд", L"Захист");

    SetStatus(L"Налаштування OMASTRO RESCUE.");
}

void ShowPage(int page)
{
    currentPage = page;

    switch (page)
    {
    case 0:
        ShowProcesses();
        break;

    case 1:
        ShowFiles();
        break;

    case 2:
        ShowStartup();
        break;

    case 3:
        ShowRegistry();
        break;

    case 4:
        ShowScheduledTasks();
        break;

    case 5:
        ShowSettings();
        break;

    default:
        ShowProcesses();
        break;
    }
}

void CreateInterface(HWND hwnd)
{
    hTabs = CreateWindowExW(
        0,
        WC_TABCONTROLW,
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        10, 10, 900, 35,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    const wchar_t* names[] = {
        L"Процеси",
        L"Файли",
        L"Автозапуск",
        L"Реєстр",
        L"Завдання",
        L"Налаштування"
    };

    for (int i = 0; i < 6; i++)
    {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<LPWSTR>(names[i]);

        SendMessageW(
            hTabs,
            TCM_INSERTITEMW,
            i,
            reinterpret_cast<LPARAM>(&item)
        );
    }

    hList = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        WC_LISTVIEWW,
        L"",
        WS_CHILD | WS_VISIBLE |
        LVS_REPORT | LVS_SINGLESEL |
        LVS_SHOWSELALWAYS,
        10, 55, 900, 450,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    ListView_SetExtendedListViewStyle(
        hList,
        LVS_EX_FULLROWSELECT |
        LVS_EX_GRIDLINES |
        LVS_EX_DOUBLEBUFFER
    );

    hStatus = CreateWindowExW(
        0,
        L"STATIC",
        L"OMASTRO RESCUE готовий до роботи.",
        WS_CHILD | WS_VISIBLE,
        10, 515, 900, 25,
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );

    ShowPage(0);
}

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

    case WM_SIZE:
    {
        int width = LOWORD(lParam);
        int height = HIWORD(lParam);

        if (hTabs)
            MoveWindow(hTabs, 10, 10, width - 20, 35, TRUE);

        if (hList)
            MoveWindow(
                hList,
                10, 55,
                width - 20,
                height - 95,
                TRUE
            );

        if (hStatus)
            MoveWindow(
                hStatus,
                10,
                height - 30,
                width - 20,
                22,
                TRUE
            );

        return 0;
    }

    case WM_NOTIFY:
    {
        NMHDR* header = reinterpret_cast<NMHDR*>(lParam);

        if (header->hwndFrom == hTabs &&
            header->code == TCN_SELCHANGE)
        {
            int selected = (int)SendMessageW(
                hTabs,
                TCM_GETCURSEL,
                0,
                0
            );

            ShowPage(selected);
        }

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

    hMain = CreateWindowExW(
        0,
        wc.lpszClassName,
        APP_TITLE,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1000,
        650,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!hMain)
        return 1;

    ShowWindow(hMain, show);
    UpdateWindow(hMain);

    MSG message{};

    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
