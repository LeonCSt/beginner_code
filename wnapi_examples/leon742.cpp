/*  leon742.cpp | Launch a popup dialog.        [260115]
                  This handles the code for the popup dialog
      Get user's input for a simple On or Off 'setting'.
        [Tab]  and  [Enter] or [Space] keyboard interact, or use mouse.
          [Esc]  or  [Q]  or  Alt F4  or clicking on [Exit] or
            clicking on the parent client area will close it.

      Needs  leon740.h  and  leon741.cpp  residing in working directory

  g++ leon741.cpp leon742.cpp -o leon.exe -lgdi32 -mwindows -municode

     - - - - - -   prefix with the following for debug   - - - - - -
     g++ -fanalyzer -g -O1 . . .

     - - - - or - in a CLANG64 environment - - - - -
     clang++ -fsanitize=address -fno-omit-frame-pointer -g -O1 . . . 

*/

#include "leon740.h"
using namespace std;

      /*//Section: extern variables declared in leon740.h
    HWND hwnd, dhwnd;
    HINSTANCE sharedInstance;
    HFONT hfont;
    HCURSOR hand;
    bool setting;
    int txthght, bufW, bufH;
    int pX, pY;
        //End Section */

HDC dmhdc;
BITMAPINFO dbmi;
HBITMAP dBitmap;
HBRUSH dbg, dhl, dfg;
RECT drct;
unsigned *d;         // pixel array for window
SIZE dsz;
mutex dmtx;
atomic <bool> dcommit, d_draw = true;
int dX, dY, dW, dH;
int btns_x, btns_y, btns_w, btns_h, btns_tb, btns_o;
atomic <int> d_btn;
wchar_t title[] = L"Would you like to toggle option 'X'?";
wchar_t s[] = L"OFF\0ON\0\0Exit";


void draw_btns() {
  HBRUSH hb;
  SIZE bsz;
  RECT dbrc;
  int i, j, k, l, n;
  j = btns_x + 1; k = 0;
  for (i = 0; i < 3; i++) {
    if (i == d_btn) hb = dhl; else hb = dbg; 
    dbrc = {j, btns_y + 1, j + btns_w - 2, btns_y + btns_h - 1};
    FillRect(dmhdc, &dbrc, hb);
    if ((i == 0 && !setting) || (i == 1 && setting)) {
      dbrc = {j + int(txthght * 0.85 + 0.5),
              btns_y + int(txthght * 1.7 + 0.5),
              j + int(txthght * 2.5 + 0.5),
              btns_y + int(txthght * 1.79 + 0.5)};
      FillRect(dmhdc, &dbrc, dfg);
    }
    if (i == 0) n = 3; else if (i == 1) n = 2; else n = 4;
    GetTextExtentPoint32(dmhdc, &s[k], n, &bsz);
    l = j + (btns_w - bsz.cx) / 2.0 - 1.5;
    TextOut(dmhdc, l, btns_y + btns_o, &s[k], n); 
    j += btns_tb;
    k += 4;
  }
}

void refresh_btns() {
  d_draw = false;
  draw_btns();
  lock_guard<mutex> lock(dmtx);
  drct = {btns_x + 1, btns_y + 1, btns_x + 2 * btns_tb + btns_w - 1,
          btns_y + btns_h - 1};
  dcommit = true;
  InvalidateRect(dhwnd, &drct, FALSE);
}

void user_input() {
  /*bool pflag = false;
  if (d_btn == 0) { setting = false; pflag = true; }
  else if (d_btn == 1) { setting = true; pflag = true; }
  else if (d_btn == 2) { PostMessage(dhwnd, WM_CLOSE, 0, 0);  return; }
  if (pflag && d_draw) refresh_btns(); */
  if (d_btn == 0) setting = false;
  else if (d_btn == 1) setting = true;
  PostMessage(dhwnd, WM_CLOSE, 0, 0);
}

void dDraw() {
  d_draw = false;
  int i, j;
  RECT dbrc;
              //Section: Direct pixel drawing
  j = dW * dH;
  for (i = 0; i < j; i++) d[i] = 0xff1d101d;
              //Section: GDI drawing
  TextOut(dmhdc, txthght * 0.5, txthght * 0.5, title, wcslen(title));
  j = btns_x;
  for (i = 0; i < 3; i++) {
    dbrc = {j, btns_y, j + btns_w, btns_y + btns_h};
    FrameRect(dmhdc, &dbrc, dfg);
    j += btns_tb;
  }
  draw_btns();
  lock_guard<mutex> lock(dmtx);
  drct.left = 0; drct.top = 0;
  drct.right = dW; drct.bottom = dH;
  FrameRect(dmhdc, &drct, dfg);
  dcommit = true;
  InvalidateRect(dhwnd, &drct, FALSE);
}  

LRESULT CALLBACK dialogProc(HWND dhwnd, UINT dMsg, WPARAM wParam,
        LPARAM lParam) {
  switch (dMsg) {
    case WM_KEYUP:
      if (!d_draw) break;
      if (wParam == 9) { // Tab
        d_btn++;
        if (d_btn == 3) d_btn = -1;
        thread t2(refresh_btns); t2.detach();
      }
      else if ((wParam == 13 || wParam == 32) && d_btn > -1) {  // Enter
              thread t3(user_input); t3.detach(); }
      else if (wParam == 27 || wParam == 81) { // Esc  or  [Q]
              PostMessage(dhwnd, WM_CLOSE, 0, 0); }
      return 0; 
    case WM_LBUTTONUP:
      if (d_draw && d_btn > -1) { thread t3(user_input); t3.detach(); }
      return 0;
    case WM_MOUSEMOVE: {
      int i = -1, j, X, Y;
      X = (short)LOWORD(lParam); Y = (short)HIWORD(lParam);
      bool pflag = false;
      if ((Y > btns_y) && (Y < btns_y + btns_h)
              && (X > btns_x)) {
        j = ((X - btns_x) % btns_tb);
        if  (j < btns_w) i = ((X - btns_x) / btns_tb);
      }
      if ((d_btn == -1) && (i > -1) && (i < 3)) pflag = true;
      else if ((d_btn > -1) && (i < 3) && (d_btn != i)) pflag = true;
      if (pflag && d_draw) {
        d_btn = i;
        thread t2(refresh_btns); t2.detach();
      }
      return 0;  }
    case WM_PAINT: {
      if (!dcommit) break;
      dcommit = false;
      PAINTSTRUCT dps;
      HDC dhdc = BeginPaint(dhwnd, &dps);
      lock_guard<mutex> lock(dmtx);
      BitBlt(dhdc, drct.left, drct.top, drct.right - drct.left,
              drct.bottom - drct.top, dmhdc, drct.left, drct.top,
              SRCCOPY);
      EndPaint(dhwnd, &dps);
      d_draw = true;
      return 0; }
    case WM_SETCURSOR:
      if (d_btn == -1) break;
      SetCursor(hand); return 0;
    case WM_SIZE: {
      void *bits = nullptr;
      dW = LOWORD(lParam); dH = HIWORD(lParam);
              //Section: Selecting bitmap into memory DC
      dbmi.bmiHeader.biWidth = dW;
      dbmi.bmiHeader.biHeight = -dH;
      dBitmap = CreateDIBSection(
              dmhdc, &dbmi, DIB_RGB_COLORS, &bits, NULL, 0x0);
      d = (unsigned*)bits;
      SelectObject(dmhdc, dBitmap);
      dDraw();
      return 0; }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProc(dhwnd, dMsg, wParam, lParam);
}

void dinit() {
  hand = LoadCursor(NULL, IDC_HAND);
                //Section: Positioning
  dsz.cx = txthght * 14; dsz.cy = txthght * 6;
    if (pX < 10) pX = 10;
  else if (pX > bufW - dsz.cx - 10) pX = bufW - dsz.cx - 10;
  if (pY < 10) pY = 10;
  else if (pY > bufH - dsz.cy - 10) pY = bufH - dsz.cy - 10;
  POINT client = {0, 0};
  ClientToScreen(hwnd, &client);
  dX = pX + client.x; dY = pY + client.y;
                //Section: Prep DC and GDI objects
  dmhdc = CreateCompatibleDC(NULL);
  SetTextColor(dmhdc, RGB(119, 153, 153));
  SetBkColor(dmhdc, RGB(29, 16, 29)); 
  SetBkMode(dmhdc, TRANSPARENT);
  dfg = CreateSolidBrush(RGB(119, 153, 153));
  dbg = CreateSolidBrush(RGB(29, 16, 29));
  dhl = CreateSolidBrush(RGB(46, 34, 46));
  SelectObject(dmhdc,hfont);
  dbmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  dbmi.bmiHeader.biPlanes = 1;
  dbmi.bmiHeader.biBitCount = 32;
  dbmi.bmiHeader.biCompression = BI_RGB;
                //Section: Prep buttons layout
  d_btn = -1; btns_x = txthght; btns_y = txthght * 2.4;
  btns_w = txthght * 3.4; btns_h = txthght * 2.3 + 0.5;
  btns_tb = txthght * 4.25; btns_o = txthght * 0.6 + 0.5;
}

void clean_d() {
  //printf("Clean_d before close\n"); fflush(stdout);
  if (dbg) DeleteObject(dbg);
  if (dhl) DeleteObject(dhl);
  if (dfg) DeleteObject(dfg);
  if (dBitmap) { DeleteObject(dBitmap); dBitmap = NULL; }
  if (dmhdc) { DeleteDC(dmhdc); dmhdc = NULL; }
  d = NULL;
  dhwnd = NULL;
}

void wnDialog() {
  dinit();
  WNDCLASS dwc = {};
  dwc.lpfnWndProc = dialogProc;
  dwc.hInstance = sharedInstance;
  dwc.lpszClassName = L"Dialog Window";
  dwc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClass(&dwc);
  dhwnd = CreateWindowEx(0, dwc.lpszClassName,
          NULL, WS_POPUP,
          dX, dY, dsz.cx, dsz.cy,
          hwnd, NULL, sharedInstance, NULL);
  if (dhwnd == NULL) { clean_d(); return; }  
  ShowWindow(dhwnd, SW_SHOW);
  if (!IsWindow(dhwnd)) { clean_d(); return; }
  MSG dmsg = {};
  while (GetMessage(&dmsg, NULL, 0, 0)) {
    TranslateMessage(&dmsg);
    DispatchMessage(&dmsg);
  }
  clean_d();
  thread t4(dialogReturn); t4.detach();
}
