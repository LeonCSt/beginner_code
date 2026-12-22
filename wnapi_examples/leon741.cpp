/*  leon741.cpp | Launch a popup dialog.        [260115]
            This handles the code for the main parent window.
            Dialog is launched by calling   wnDialog();
              from anywhere in this file.
            Execution resumes in   dialogReturn()  when popup closes.
    Get user's input for a simple On or Off 'setting'.
      [Tab]  or  [Enter] or [Space] keyboard interact, or use mouse.  
        [Esc]  or  [Q]  or  Alt F4  or mouse click [X] to close

    Needs  leon740.h  and  leon742.cpp  residing in working directory

  g++ leon741.cpp leon742.cpp -o leon.exe -lgdi32 -mwindows -municode

     - - - - - -   prefix with the following for debug   - - - - - -
     g++ -fanalyzer -g -O1 . . .

     - - - - or - in a CLANG64 environment - - - - -
     clang++ -fsanitize=address -fno-omit-frame-pointer -g -O1 . . . 

*/

#include "leon740.h"
using namespace std;

            //Section: defining extern variables declared in leon740.h
HWND hwnd, dhwnd;
HINSTANCE sharedInstance;
HFONT hfont;
HCURSOR hand;
bool setting;
int txthght, bufW, bufH;
int pX, pY;
            //End Section

HDC mhdc;
HANDLE hMapFile;
HBITMAP hBitmap;
BITMAPINFO bmi;
HBRUSH bg, hl, fg;
RECT brc, rct;
unsigned *p;         // pixel array for window
atomic <bool> commit, redraw = true, btnfocus;
atomic <bool> mini, popup;
mutex mtx;
int monW, monH, waW, waH, wW, wH;
int tp;
short mx, my;
wchar_t prompt[] = L"Click to open pop-up dialog";

void refresh_button() {
  redraw = false;
  lock_guard<mutex> lock(mtx);
  if (btnfocus) FillRect(mhdc, &brc, hl);
  else FillRect(mhdc, &brc, bg);
  TextOut(mhdc, tp, tp, prompt, wcslen(prompt)); 
  FrameRect(mhdc, &brc, fg);
  rct = brc;
  commit = true;
  InvalidateRect(hwnd, &rct, FALSE);
}

void dialogReturn() {
  popup = false;
  refresh_button();
  printf("'SETTING'  is  now  ");
  if (setting) printf("TRUE\n"); else printf("FALSE\n");
  fflush(stdout);
  SetFocus(hwnd); 
}

void resizeDraw() {
  redraw = false; 
  bufW = wW; bufH = wH;
              //Section: Direct pixel drawing
  int i, j;
  j = bufW * bufH;
  for (i = 0; i < j; i++) p[i] = 0xff000022;
              //Section: Selecting bitmap into memory DC
  bmi.bmiHeader.biWidth = bufW;
  bmi.bmiHeader.biHeight = -bufH;
  if (hBitmap) {
    SelectObject(mhdc, GetStockObject(NULL_BRUSH));
    DeleteObject(hBitmap);
    hBitmap = NULL;
  }
  void* bits;
  HBITMAP hNew = CreateDIBSection(mhdc, &bmi, DIB_RGB_COLORS,
          &bits, hMapFile, 0x0);
  SelectObject(mhdc, hNew);
  hBitmap = hNew; 
              //Section: GDI drawing
  TextOut(mhdc, tp, tp, prompt, wcslen(prompt)); 
  lock_guard<mutex> lock(mtx);
  FrameRect(mhdc, &brc, fg);
  rct.left = 0; rct.top = 0;
  rct.right = bufW; rct.bottom = bufH;
  mini = false; commit = true;
  InvalidateRect(hwnd, &rct, FALSE); 
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam,
        LPARAM lParam) {
  switch (uMsg) {
    case WM_GETMINMAXINFO: {
      MINMAXINFO* mmi = (MINMAXINFO*)lParam;
      RECT rect;
      if (popup && !mini) {
        GetWindowRect(hwnd, &rect);
        mmi->ptMinTrackSize.x = rect.right - rect.left;
        mmi->ptMinTrackSize.y = rect.bottom - rect.top;
        mmi->ptMaxTrackSize = mmi->ptMinTrackSize;
      }
      else {
        rect = {0, 0, txthght * 16, txthght * 9};//min client size
        AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
        mmi->ptMinTrackSize.x = rect.right - rect.left;
        mmi->ptMinTrackSize.y = rect.bottom - rect.top;
        mmi->ptMaxTrackSize.x = waW;
        mmi->ptMaxTrackSize.y = waH;
      }
      return 0; }
    case WM_KEYDOWN:
      //printf("KEYDOWN: %d\n", wParam); fflush(stdout);
      if (wParam == 27 || wParam == 81) PostQuitMessage(0); //Esc or [Q]
      return 0;
    case WM_KEYUP:
      if (popup || !redraw) break;
      if (wParam == 9) { // Tab
        btnfocus = !btnfocus;
        if (redraw) { thread t2(refresh_button); t2.detach(); }
      }
      else if ((wParam == 13 || wParam == 32) && btnfocus) { // Enter
        btnfocus = false;
	pX = mx - txthght * 7; pY = my + txthght * 0.3;
        thread t3(wnDialog); t3.detach();
        popup = true;
      }
      return 0;
    case WM_LBUTTONDOWN:
      if (popup) PostMessage(dhwnd, WM_CLOSE, 0, 0); 
      return 0;
    case WM_LBUTTONUP:
      if (redraw && btnfocus) {
        btnfocus = false;
	pX = mx - txthght * 7; pY = my + txthght * 0.3;
        thread t3(wnDialog); t3.detach();
        popup = true;
      }
      return 0;
    case WM_MOUSEMOVE: {
      if (popup) break;
      mx = (short)LOWORD(lParam); my = (short)HIWORD(lParam);
      bool pflag = false;
      if (!redraw) break;
      lock_guard<mutex> lock(mtx);
      if (btnfocus) {
        if (mx < brc.left || mx >= brc.right ||
                my < brc.top || my >= brc.bottom) {
          btnfocus = false; pflag = true;
        }
      }
      else if (mx >= brc.left && mx < brc.right &&
              my >= brc.top && my < brc.bottom) {
        btnfocus = true; pflag = true;
      }
      if (pflag && redraw) { thread t2(refresh_button); t2.detach(); }
      return 0; }
    case WM_MOVE: {
      if (popup) {
	POINT client = {0, 0};
        ClientToScreen(hwnd, &client);
        SetWindowPos(dhwnd, NULL, pX + client.x, pY + client.y,
                0, 0, SWP_NOSIZE | SWP_NOZORDER);
      }
      return 0;}
    case WM_PAINT: {
      if (!commit) break;
      commit = false;
      HDC hdc;
      PAINTSTRUCT ps;
      hdc = BeginPaint(hwnd, &ps);
      lock_guard<mutex> lock(mtx);
      BitBlt(hdc, rct.left, rct.top, rct.right - rct.left,
              rct.bottom - rct.top, mhdc, rct.left, rct.top, SRCCOPY);
      EndPaint(hwnd, &ps);
      redraw = true;
      if (popup) { SetFocus(dhwnd); dDraw(); }
      return 0; }
    case WM_SETCURSOR:
      if (!btnfocus) break;
      SetCursor(hand); return 0;
    case WM_SIZE: 
      wW = LOWORD(lParam); wH = HIWORD(lParam);
      if (wW < 160 || wH < 90) { mini = true; return 0; } // minimized
      if (redraw && (bufW != wW || bufH != wH || mini)) { 
              thread t1(resizeDraw); t1.detach(); }
      return 0; 
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int init() {
  hand = LoadCursor(NULL, IDC_HAND);
                //Section: Getting output spaces
  RECT workArea;
  SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0);
  waW = workArea.right - workArea.left;
  waH = workArea.bottom - workArea.top;
  DEVMODE dm = { 0 };
  dm.dmSize = sizeof(dm);
  for (int i = 0; EnumDisplaySettings(NULL, i, &dm); ++i) {
    if (dm.dmPelsWidth > monW
            || (dm.dmPelsWidth == monW && dm.dmPelsHeight > monH)) {
      monW = dm.dmPelsWidth;
      monH = dm.dmPelsHeight;
    }
  }
                //Section: Prep DC and GDI objects
  mhdc = CreateCompatibleDC(NULL);
  SetTextColor(mhdc, RGB(172, 172, 85));
  SetBkColor(mhdc, RGB(0, 0, 34)); 
  SetBkMode(mhdc, TRANSPARENT);
  fg = CreateSolidBrush(RGB(0, 70, 210));
  bg = CreateSolidBrush(RGB(0, 0, 34));
  hl = CreateSolidBrush(RGB(20, 40, 80));
  txthght = 36;  // <-- this sets the overall scale for everything
  hfont = CreateFont(txthght, 0, 0, 0, FW_DONTCARE, FALSE, FALSE, FALSE,
          DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
          TEXT("Times New Roman"));
  SelectObject(mhdc,hfont);
  SIZE sz;
  GetTextExtentPoint32(mhdc, prompt, wcslen(prompt), &sz);
  tp = 2.5 * txthght;
  brc.left = 2 * txthght; brc.top = 2 * txthght;
  brc.right = 3 * txthght + sz.cx; brc.bottom = 4 * txthght;
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;
                //Section: Prep memory
  hMapFile = CreateFileMapping( INVALID_HANDLE_VALUE, NULL,
          PAGE_READWRITE, 0, monW * monH * 4, L"leon01-shm");
  if (!hMapFile) {
    printf("Shared memory mapping failed\n"); fflush(stdout); return 1;
  }
  p = (unsigned*)MapViewOfFile( hMapFile, FILE_MAP_ALL_ACCESS,
          0, 0, monW * monH * 4);
  return 0;
}

void clean_up() {
  if (hBitmap) {
    SelectObject(mhdc, GetStockObject(NULL_BRUSH));
    DeleteObject(hBitmap);
  }
  if (hfont) {
    SelectObject(mhdc, GetStockObject(DEFAULT_GUI_FONT));
    DeleteObject(hfont);
  }
  if (bg) {
    SelectObject(mhdc, GetStockObject(NULL_BRUSH));
    DeleteObject(bg);
    DeleteObject(fg);
    DeleteObject(hl);
  }
  if (mhdc) DeleteDC(mhdc);
  if (hMapFile) {
    UnmapViewOfFile(hMapFile);
    CloseHandle(hMapFile);
  }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR,
        int nShowCmd) {
  sharedInstance = hInstance;
  if (init()) { clean_up(); return 1; }
  if (waW / txthght < 36 || txthght < 10) {
    printf("txthght out of limit\n"); fflush(stdout);
    clean_up(); return 1;
  }
  WNDCLASS wc = {};
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = L"Main Window";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClass(&wc);
  hwnd = CreateWindowEx(0, wc.lpszClassName,
          L"Test GUI - Title Bar Text", WS_OVERLAPPEDWINDOW,
          txthght * 10, txthght * 7, txthght * 24, txthght * 13,
          NULL, NULL, hInstance, NULL);
  if (hwnd == NULL) { clean_up(); return 1; }
  ShowWindow(hwnd, nShowCmd);
  MSG msg = {};
  while (GetMessage(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  if (popup) clean_d();
  clean_up();
  return 0;
} 
