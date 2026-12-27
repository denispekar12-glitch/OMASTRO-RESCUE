#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <string>
#ifndef OMASTRO_WINRE
#define OMASTRO_WINRE 0
#endif
HWND logBox; HFONT fontMain;
const COLORREF BG=RGB(18,20,27), PANEL=RGB(29,33,43), WHITE=RGB(240,242,246);
void logmsg(const std::wstring&s){int n=GetWindowTextLengthW(logBox);SendMessageW(logBox,EM_SETSEL,n,n);std::wstring t=L"\r\n• "+s;SendMessageW(logBox,EM_REPLACESEL,FALSE,(LPARAM)t.c_str());}
void runas(const wchar_t* exe,const wchar_t* args,const std::wstring& note){SHELLEXECUTEINFOW x{};x.cbSize=sizeof(x);x.lpVerb=L"runas";x.lpFile=exe;x.lpParameters=args;x.nShow=SW_SHOWNORMAL;if(ShellExecuteExW(&x))logmsg(note+L" Запущено. Дочекайтеся завершення.");else logmsg(L"Не вдалося запустити дію або запит прав було скасовано.");}
void button(HWND h,const wchar_t*t,int id,int x,int y){HWND b=CreateWindowW(L"BUTTON",t,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,x,y,220,42,h,(HMENU)(INT_PTR)id,0,0);SendMessageW(b,WM_SETFONT,(WPARAM)fontMain,TRUE);}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_CREATE){
  fontMain=CreateFontW(18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  HFONT big=CreateFontW(30,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  HWND t=CreateWindowW(L"STATIC",L"OMASTRO RESCUE",WS_CHILD|WS_VISIBLE,25,18,650,42,h,0,0,0);SendMessageW(t,WM_SETFONT,(WPARAM)big,TRUE);
#if OMASTRO_WINRE
  HWND s=CreateWindowW(L"STATIC",L"Режим відновлення WinRE • Українська мова",WS_CHILD|WS_VISIBLE,28,65,680,25,h,0,0,0);SendMessageW(s,WM_SETFONT,(WPARAM)fontMain,TRUE);
  button(h,L"Перевірка системних файлів",1,28,110);button(h,L"Командний рядок",2,265,110);button(h,L"Інструкція WinRE",3,502,110);
#else
  HWND s=CreateWindowW(L"STATIC",L"Захист Windows • Українська мова",WS_CHILD|WS_VISIBLE,28,65,680,25,h,0,0,0);SendMessageW(s,WM_SETFONT,(WPARAM)fontMain,TRUE);
  button(h,L"Швидке сканування",1,28,110);button(h,L"Повне сканування",2,265,110);button(h,L"Перевірка Windows (SFC)",3,502,110);
  button(h,L"Перевірка цілісності",4,28,162);button(h,L"Папка системних шрифтів",5,265,162);button(h,L"Безпека Windows",6,502,162);
#endif
  logBox=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"Програму запущено.\r\n• Дії не видаляють файли автоматично.",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY|WS_VSCROLL,28,225,694,265,h,0,0,0);SendMessageW(logBox,WM_SETFONT,(WPARAM)fontMain,TRUE);return 0;
 }
 if(m==WM_COMMAND){switch(LOWORD(w)){
#if OMASTRO_WINRE
 case 1:logmsg(L"Визначте правильну літеру Windows. Приклад для D: sfc /scannow /offbootdir=D:\\ /offwindir=D:\\Windows.");runas(L"cmd.exe",L"/k",L"Командний рядок для офлайн-перевірки");break;
 case 2:runas(L"cmd.exe",L"/k",L"Командний рядок");break;
 case 3:logmsg(L"У WinRE літера системного диска часто відрізняється від C:. Перевірте її командою dir C:\\Windows, dir D:\\Windows тощо. Не запускайте SFC з неправильною літерою.");break;
#else
 case 1:runas(L"powershell.exe",L"-NoProfile -Command Start-MpScan -ScanType QuickScan",L"Швидке сканування Microsoft Defender");break;
 case 2:runas(L"powershell.exe",L"-NoProfile -Command Start-MpScan -ScanType FullScan",L"Повне сканування Microsoft Defender");break;
 case 3:runas(L"cmd.exe",L"/k sfc /scannow",L"Перевірка та відновлення системних файлів");break;
 case 4:runas(L"cmd.exe",L"/k sfc /verifyonly",L"Перевірка цілісності без ремонту");break;
 case 5:ShellExecuteW(0,L"open",L"C:\\Windows\\Fonts",0,0,SW_SHOWNORMAL);logmsg(L"Не видаляйте системні шрифти вручну.");break;
 case 6:ShellExecuteW(0,L"open",L"windowsdefender:",0,0,SW_SHOWNORMAL);break;
#endif
 }return 0;}
 if(m==WM_CTLCOLORSTATIC){HDC d=(HDC)w;SetTextColor(d,WHITE);SetBkColor(d,BG);static HBRUSH b=CreateSolidBrush(BG);return(LRESULT)b;}
 if(m==WM_CTLCOLOREDIT){HDC d=(HDC)w;SetTextColor(d,WHITE);SetBkColor(d,PANEL);static HBRUSH b=CreateSolidBrush(PANEL);return(LRESULT)b;}
 if(m==WM_DESTROY){PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE i,HINSTANCE,PWSTR,int show){WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=i;c.lpszClassName=L"OMASTRO_RESCUE";c.hCursor=LoadCursor(0,IDC_ARROW);c.hbrBackground=CreateSolidBrush(BG);RegisterClassW(&c);HWND h=CreateWindowW(c.lpszClassName,L"OMASTRO RESCUE v2.0",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,770,555,0,0,i,0);if(!h)return 1;ShowWindow(h,show);MSG m;while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return(int)m.wParam;}
