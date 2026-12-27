
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <shellapi.h>
#include <string>

#pragma comment(lib, "shell32.lib")

#define ID_TASKMGR 101
#define ID_REGEDIT 102
#define ID_EXPLORER 103
#define ID_EXIT 104

HWND hStatus;

void OpenProgram(const wchar_t* program, const wchar_t* name)
{
    HINSTANCE result = ShellExecuteW(
        NULL,
        L"open",
        program,
        NULL,
        NULL,
        SW_SHOWNORMAL
    );

    if ((INT_PTR)result <= 32)
    {
        SetWindowTextW(hStatus, L"Не вдалося запустити програму.");
    }
    else
    {
        std::wstring message = L"Запущено: ";
        message += name;
        SetWindowTextW(hStatus, message.c_str());
    }
}

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT msg,
    WPARAM wp,
    LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        HFONT font = CreateFontW(
            20, 0, 0, 0, FW_NORMAL,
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
            WS_VISIBLE | WS_CHILD | SS_CENTER,
            20, 20, 440, 45,
            hwnd, NULL, NULL, NULL
        );

        SendMessageW(title, WM_SETFONT, (WPARAM)font, TRUE);

        HWND subtitle = CreateWindowW(
            L"STATIC",
            L"Інструменти відновлення Windows",
            WS_VISIBLE | WS_CHILD | SS_CENTER,
            20, 65, 440, 30,
            hwnd, NULL, NULL, NULL
        );

        SendMessageW(subtitle, WM_SETFONT, (WPARAM)font, TRUE);

        HWND task = CreateWindowW(
            L"BUTTON",
            L"Диспетчер завдань",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            90, 120, 300, 45,
            hwnd, (HMENU)ID_TASKMGR, NULL, NULL
        );

        HWND registry = CreateWindowW(
            L"BUTTON",
            L"Редактор реєстру",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            90, 180, 300, 45,
            hwnd, (HMENU)ID_REGEDIT, NULL, NULL
        );

        HWND explorer = CreateWindowW(
            L"BUTTON",
            L"Провідник Windows",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            90, 240, 300, 45,
            hwnd, (HMENU)ID_EXPLORER, NULL, NULL
        );

        HWND exitButton = CreateWindowW(
            L"BUTTON",
            L"Вихід",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            90, 300, 300, 40,
            hwnd, (HMENU)ID_EXIT, NULL, NULL
        );

        SendMessageW(task, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(registry, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(explorer, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(exitButton, WM_SETFONT, (WPARAM)font, TRUE);

        hStatus = CreateWindowW(
            L"STATIC",
            L"Система готова до роботи.",
            WS_VISIBLE | WS_CHILD | SS_CENTER,
            20, 360, 440, 35,
            hwnd, NULL, NULL, NULL
        );

        SendMessageW(hStatus, WM_SETFONT, (WPARAM)font, TRUE);

        break;
    }

    case WM_COMMAND:
        switch (LOWORD(wp))
        {
        case ID_TASKMGR:
            OpenProgram(L"taskmgr.exe", L"Диспетчер завдань");
            break;

        case ID_REGEDIT:
            OpenProgram(L"regedit.exe", L"Редактор реєстру");
            break;

        case ID_EXPLORER:
            OpenProgram(L"explorer.exe", L"Провідник Windows");
            break;

        case ID_EXIT:
            DestroyWindow(hwnd);
            break;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    return 0;
}

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    LPSTR,
    int nCmdShow)
{
    const wchar_t CLASS_NAME[] = L"OMASTRO_RESCUE_WINDOW";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"OMASTRO RESCUE.",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        500,
        460,
        NULL,
        NULL,
        hInstance,
        NULL
    );

    if (!hwnd)
        return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};

    while (GetMessageW(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}
