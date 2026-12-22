/*   leon750.cpp | Using the windows clipboard.            [260116]
      [Ctrl] [C]  to cut      [Ctrl] [V]  to paste
      hold[Ctrl] [C]then[V]  to copy
        (Textbox starts out empty so you have to copy
        from somewhere else then paste in to get started.)
      Use mouse to highlight or place caret in text.
        (Not implemented: Keyboard keys to highlight or move caret.)
      [Q] or [ESC] or  Alt F4  or mouse click [X] to close

     g++ leon750.cpp -o leon.exe -lgdi32 -mwindows -municode

     - - - - - -   prefix with the following for debug   - - - - - -
     g++ -fanalyzer -g -O1 . . .

     - - - - or - in a CLANG64 environment - - - - -
     clang++ -fsanitize=address -fno-omit-frame-pointer -g -O1 . . . 
  */

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <thread>
#include <vector>
#include <atomic>
#include <mutex>
using namespace std;

HWND hwnd;
HDC mhdc;
HANDLE hMapFile;
HBITMAP hBitmap; 
BITMAPINFO bmi;
HCURSOR Ibeam;
HFONT hfont;
HBRUSH fg, hl, tb;
RECT rct;
mutex mtx;
unsigned *p; // pixel array for window
vector<wchar_t> doc = {0};
vector<unsigned> ls = {0}; // ls[]  each lines start pos within doc[]
vector<unsigned short> ll = {0}; //  ll[]   pixel length of each line
int monW, monH, waW, waH, wW, wH, bufW, bufH;
int txtH;
short mX, mY;
int doclength, caret, clp_size, nlines, enddoc;
int tbX, tbY, tbW, tbH, leftM, tabW, lineH, ln_o;
int caretx, carety, histcaret, histcaretx, histcarety;
bool txtbxfocus, txtbxactive, highlight, cursorcaret;
bool mousedown, blinker;
bool mini, lftctl, refresh, resumeblinker;
atomic <bool> commit, redraw = true, blinkeractive;

void text_run(int X, int Y, int pos, int end) {
  SIZE sz;
  int histpos = pos;
  while (pos < end) {
    if (doc[pos] == 9) {
      X += tabW - (X - leftM) % tabW;
      histpos++;
    }
    else {
      if (doc[pos + 1] == 9 || pos == end - 1) {
        GetTextExtentPoint32(
                mhdc, &doc[histpos], pos - histpos + 1, &sz);
        TextOut(mhdc, X, Y, &doc[histpos], pos - histpos + 1);
        //ExtTextOut(mhdc, X, Y, ETO_IGNORELANGUAGE, nullptr,
                //&doc[histpos], pos - histpos + 1, nullptr);
        X += sz.cx; histpos = pos + 1;
      }
    }
    pos++;
  }
}

void draw_textbox() {
  redraw = false;
  RECT trc;
  int i, j, k, t;
  trc = {tbX, tbY, tbX + tbW, tbY + tbH};
  if (txtbxfocus || txtbxactive) FillRect(mhdc, &trc, hl);
  else FillRect(mhdc, &trc, tb);
  if (doclength > 0) {
    j = ln_o + tbY; t = tbY;
    for (i = 0; i < nlines; i++) {
      if (i == 12) break;
      if (!highlight || ls[i + 1] <= histcaret || ls[i] >= caret) {
        k = ls[i + 1] - ls[i];
        if (doc[ls[i + 1] - 1] == 10) k--;
        if (doc[ls[i + 1] - 2] == 13) k--;
        SetTextColor(mhdc, RGB(170, 170, 102));
        text_run(leftM, j, ls[i], ls[i] + k);
      }
      else if (histcaret <= ls[i] && caret >= ls[i + 1]) {
        trc = {leftM, t, leftM + ll[i], t + lineH};
        FillRect(mhdc, &trc, fg);
        k = ls[i + 1] - ls[i];
        if (doc[ls[i + 1] - 1] == 10) k--;
        if (doc[ls[i + 1] - 2] == 13) k--;
        SetTextColor(mhdc, RGB(16, 16, 49)); 
        text_run(leftM, j, ls[i], ls[i] + k);
      }
      else if (histcaret <= ls[i] && caret < ls[i + 1]) {
        trc = {leftM, t, caretx, t + lineH};
        FillRect(mhdc, &trc, fg);
        k = caret - ls[i];
        SetTextColor(mhdc, RGB(16, 16, 49)); 
        text_run(leftM, j, ls[i], ls[i] + k);
        k = ls[i + 1] - caret;
        if (doc[ls[i + 1] - 1] == 10) k--;
        if (doc[ls[i + 1] - 2] == 13) k--;
        SetTextColor(mhdc, RGB(170, 170, 102));
        text_run(caretx, j, caret, caret + k);
      }
      else if (histcaret > ls[i] && caret >= ls[i + 1]) {
        k = histcaret - ls[i];
        SetTextColor(mhdc, RGB(170, 170, 102));
        text_run(leftM, j, ls[i], ls[i] + k);
        trc = {histcaretx, t, leftM + ll[i], t + lineH};
        FillRect(mhdc, &trc, fg);
        k = ls[i + 1] - histcaret;
        if (doc[ls[i + 1] - 1] == 10) k--;
        if (doc[ls[i + 1] - 2] == 13) k--;
        SetTextColor(mhdc, RGB(16, 16, 49)); 
        text_run(histcaretx, j, histcaret, histcaret + k);
      }
      else {
        k = histcaret - ls[i];
        SetTextColor(mhdc, RGB(170, 170, 102));
        text_run(leftM, j, ls[i], ls[i] + k);
        k = ls[i + 1] - caret;
        if (doc[ls[i + 1] - 1] == 10) k--;
        if (doc[ls[i + 1] - 2] == 13) k--;
        text_run(caretx, j, caret, caret + k);
        trc = {histcaretx, t, caretx, t + lineH};
        FillRect(mhdc, &trc, fg);
        k = caret - histcaret;
        SetTextColor(mhdc, RGB(16, 16, 49)); 
        text_run(histcaretx, j, histcaret, histcaret + k);
      }
      j += lineH; t += lineH;
    }
  } 
  if (refresh) {
    lock_guard<mutex> lock(mtx);
    rct = {tbX, tbY, tbX + tbW, tbY + tbH};
    commit = true;
    InvalidateRect(hwnd, &rct, FALSE); 
  }
}

void castlines() {
  if (nlines != 0) {
    ls.erase(ls.begin(), ls.begin() + nlines);
    ll.erase(ll.begin(), ll.begin() + nlines);
    nlines = 0;
  }
  ABC abc;
  int pos = 0, tally = 0, spc = 0, spPos, histpos = 0, advance;
  ls[0] = doclength;
  while (pos < doclength) {
    if (pos == caret) {
      caretx = tally + leftM;
      carety = nlines * lineH + tbY;
    }
    if (doc[pos] == 10) {
      ls.insert(ls.begin() + nlines, histpos);
      ll.insert(ll.begin() + nlines, tally);
      histpos = pos + 1;
      tally = 0; spc = 0;
      nlines ++;
      pos ++;
      continue;
    }
    if (doc[pos]== 9) {
      tally += tabW - tally % tabW;
      spc = tally;
      spPos = pos;
    }
    else if (doc[pos] < 32 || (doc[pos] > 127 && doc[pos] < 161)) {
      pos ++; continue;
    }
    else {
      if (GetCharABCWidths(mhdc, doc[pos], doc[pos], &abc))
              advance = abc.abcA + abc.abcB + abc.abcC;
      else advance = 0;
      tally += advance;
      if (doc[pos] == 32) {
        spc = tally;
        spPos = pos;
      }
    }
    if (tally > 23.4 * txtH) {
      ls.insert(ls.begin() + nlines, histpos);
      if (spc == 0) {
        ll.insert(ll.begin() + nlines, tally);
        histpos = pos + 1;
      }
      else {
        ll.insert(ll.begin() + nlines, spc);
        histpos = spPos + 1;
        pos = spPos;
      }
      tally = 0; spc = 0;
      nlines ++;
    }
    else if (pos == doclength - 1) {
      if (caret == doclength) {
        caretx = tally + leftM;
        carety = nlines * lineH + tbY;
      }
      ls.insert(ls.begin() + nlines, histpos);
      ll.insert(ll.begin() + nlines, tally);
      nlines ++;
    }
    pos++;
  } 
  if (nlines > 12) enddoc = tbY + 12 * lineH;
  else enddoc = tbY + nlines * lineH;
  if (carety > tbY + 11 * lineH) {
    caret = 0;
    carety = tbY;
    caretx = leftM;
  } 
  refresh = true; draw_textbox();
} 

void findcrsrpos() {
  ABC abc;
  int pos, tally = leftM, advance;
  if (mY > tbY + nlines * lineH) {
    caret = doclength;
    caretx = ll[nlines - 1] + leftM;
    carety = (nlines - 1) * lineH + tbY;
  }
  else {
    int j = (mY - tbY) / lineH;
    carety = j * lineH + tbY;
    if (mX - leftM > ll[j]) {
      caret = ls[j + 1];
      caretx = ll[j] + leftM;
    }
    else if (mX < leftM) {
      caret = ls[j];
      caretx = leftM;
    }
    else {
      pos = ls[j];
      while (pos < ls[j + 1]) {
        caretx = tally;
        if (doc[pos] == 9) tally += tabW - (tally - leftM) % tabW;
        else if (doc[pos] < 32 || (doc[pos] > 127 && doc[pos] < 161)) {
          pos ++; continue;
        }
        else {
    	  if (GetCharABCWidths(mhdc, doc[pos], doc[pos], &abc)) {
            advance = abc.abcA + abc.abcB + abc.abcC;
          } else advance = 0;
          tally += advance;
        }
        if (tally > mX) break;
        pos ++;
      }
      caret = pos;
    }
  }
}

void caretblinker() {
  blinker = true;
  int i = 0, j, k, x, y;
  unsigned h[lineH];
  x = caretx; y = carety; j = y * bufW + x;
  { lock_guard<mutex> lock(mtx);
          rct = {x, y, x + 1, y + lineH}; }
  for (k = 0; k < lineH; k++) { h[k] = p[j]; j += bufW; }
  while (blinkeractive) {
    if (i % 16 == 0 && redraw) {
      redraw = false; j = y * bufW + x;
      for (k = 0; k < lineH; k++) {
        if (blinker) p[j] = 0xffaaaa66; else p[j] = h[k];
	j += bufW;	  
      }
      blinker = !blinker;
      commit = true; 
      { lock_guard<mutex> lock(mtx);
              InvalidateRect(hwnd, &rct, FALSE); } 
    }
    this_thread::sleep_for(chrono::milliseconds(23));
    i++;
  }
}

void receive_clpbrd() {
  if (blinkeractive) resumeblinker = true;
  blinkeractive = false;
  this_thread::sleep_for(chrono::milliseconds(35));
  if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
          printf("CF_UNICODETEXT available\n"); fflush(stdout); }
  else if (IsClipboardFormatAvailable(CF_TEXT)) {
          printf("CF_TEXT available\n"); fflush(stdout); }
  else { printf("NO TEXT available\n"); fflush(stdout); return; }
  redraw = false;
  int i, j;
  OpenClipboard(nullptr);
  HANDLE hData = GetClipboardData(CF_UNICODETEXT);
  wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
  clp_size = lstrlenW(pszText);
  doc.resize(doclength + clp_size + 1);
  for (i = doclength; i >= caret; i--) doc[i + clp_size] = doc[i];
  j = caret;
  for (i = 0; i < clp_size; i++) { doc[j] = pszText[i]; j++; }
  caret += clp_size; doclength += clp_size;
  GlobalUnlock(hData);
  CloseClipboard();
  if (resumeblinker) blinkeractive = true;
  castlines();
}

void send_to_clpbrd() {
  blinkeractive = false;
  this_thread::sleep_for(chrono::milliseconds(35));
  redraw = false;
  OpenClipboard(nullptr);
  if (!OpenClipboard(nullptr)) return;
  EmptyClipboard();
  int i, j, k;
  j = histcaret;
  k = caret - histcaret;
  HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (k + 1) * 2);
  if (hMem == nullptr) { CloseClipboard(); return; }
  wchar_t *cData = static_cast<wchar_t*>(GlobalLock(hMem));
  if (cData == nullptr) { GlobalFree(hMem); CloseClipboard(); return; }
  for (i = 0; i < k; i++) {cData[i] = doc[j]; j++; }
  cData[k] = 0;
  GlobalUnlock(hMem);
  HANDLE hResult = SetClipboardData(CF_UNICODETEXT, hMem);
  if (hResult == nullptr) GlobalFree(hMem);
  CloseClipboard();
  printf("Send to Clipboard complete.\n"); fflush(stdout);
  for (i = caret; i <= doclength; i++) doc[i - k] = doc[i];
  doclength -= k; caret -= k;
  doc.resize(doclength + 1);
  highlight = false;
  if (doclength == 0) txtbxactive = false;
  else { blinkeractive = true; resumeblinker = true; }
  castlines();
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
  refresh = false; draw_textbox();
  RECT frct = {tbX - 1, tbY - 1, tbX + tbW + 1, tbY + tbH + 1}; 
  FrameRect(mhdc, &frct, fg);
  lock_guard<mutex> lock(mtx);
  rct = {0, 0, bufW, bufH};
  mini = false; commit = true;
  InvalidateRect(hwnd, &rct, FALSE); 
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam,
        LPARAM lParam) {
  switch (uMsg) {
    case WM_GETMINMAXINFO: {
      RECT rect = {0, 0, txtH * 29, txtH * 18}; //min client size
      AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
      MINMAXINFO* mmi = (MINMAXINFO*)lParam;
      mmi->ptMinTrackSize.x = rect.right - rect.left;
      mmi->ptMinTrackSize.y = rect.bottom - rect.top;
      mmi->ptMaxTrackSize.x = waW;
      mmi->ptMaxTrackSize.y = waH;
      return 0; }
    case WM_KEYDOWN:  //_ESC 27,  _Q 81,  _C 67,  _V 86,  _LEFTCTRL 17
        //printf("KEYDOWN: %d\n", wParam); fflush(stdout);
      if (wParam == 17) lftctl = true;
      return 0;
    case WM_KEYUP:
      if (wParam == 17) lftctl = false;
      else if (wParam == 27 || wParam == 81)
              PostMessage(hwnd, WM_CLOSE, 0, 0);
      else if (redraw && lftctl && wParam == 86 && txtbxfocus
              && !highlight) receive_clpbrd();
      else if (redraw && lftctl && wParam == 67 && highlight)
              send_to_clpbrd();
      return 0;
    case WM_LBUTTONDOWN:
      highlight = false;
      if (txtbxfocus) { 
        if (doclength != 0) {
          findcrsrpos();
          histcaret = caret;
          histcaretx = caretx; histcarety = carety;
          mousedown = true;
          txtbxactive = true;
          blinkeractive = false;
        }
      }
      else {
        txtbxactive = false;
        blinkeractive = false;
      }
      if (redraw) {refresh = true;
              thread t3(draw_textbox); t3.detach(); }
      return 0;
    case WM_LBUTTONUP: {
      if (txtbxactive) {
        mousedown = false;
        if (caret > histcaret) highlight = true;
        else highlight = false;
        blinkeractive = true;
        thread t1(caretblinker); t1.detach();
      }
      return 0; }
    case WM_MOUSEMOVE:
      mX = (short)LOWORD(lParam); mY = (short)HIWORD(lParam);
                //Section: mouse over textbox
      if (mX >= tbX && mX < tbX + tbW && mY >= tbY
              && mY < tbY + tbH && !txtbxfocus) {
        txtbxfocus = true;
        if (!txtbxactive && redraw) {
                refresh = true; thread t3(draw_textbox); t3.detach(); }
      }
      else if ((mX <= tbX || mX > tbX + tbW || mY <= tbY
              || mY > tbY + tbH) && txtbxfocus) {
        txtbxfocus = false;
        if (!txtbxactive && redraw) {
                refresh = true; thread t3(draw_textbox); t3.detach(); }
      }
                //section:  mouse over text
      int endline;
      if (doclength != 0) {
        if (mY < tbY || mY > enddoc || nlines == 0) endline = leftM;
        else endline = leftM + ll[(mY - tbY) / lineH];
        if (mY > tbY && mY < enddoc && mX > leftM
                && mX < endline && !cursorcaret) {
          cursorcaret = true;
        }
        else if ((mY < tbY || mY > enddoc || mX < leftM
                || mX > endline) && cursorcaret) {
          cursorcaret = false;
        }
      }
                //section: mouse drag to highlight text
      if (mousedown && mY > tbY && mY < enddoc && redraw) {
        findcrsrpos();
        if (caret > histcaret) highlight = true;
        else highlight = false;	
        if (redraw) { refresh = true;
                thread t3(draw_textbox); t3.detach(); }
      }  
      return 0;
    case WM_PAINT: {
      HDC hdc;
      PAINTSTRUCT ps;
      if (!commit) break;
      commit = false;
      hdc = BeginPaint(hwnd, &ps );
      lock_guard<mutex> lock(mtx);
      BitBlt(hdc, rct.left, rct.top,
              rct.right - rct.left, rct.bottom - rct.top,
              mhdc, rct.left, rct.top, SRCCOPY);
      EndPaint(hwnd, &ps);
      redraw = true;
      if (resumeblinker) { resumeblinker = false;
              thread t1(caretblinker); t1.detach(); }
      return 0; }
    case WM_SETCURSOR:
      if (!cursorcaret) break;
      SetCursor(Ibeam); return 0;
    case WM_SIZE: 
      wW = LOWORD(lParam); wH = HIWORD(lParam);
      if (wW < 290 || wH < 180) { mini = true; return 0; } //minimized
      if (redraw && (bufW != wW || bufH != wH || mini)) { 
              thread t2(resizeDraw); t2.detach(); }
      return 0; 
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

void init() {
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
  Ibeam = LoadCursor(NULL, IDC_IBEAM);
                //Section: Prep DC and GDI objects
  mhdc = CreateCompatibleDC(NULL);
  SetBkMode(mhdc, TRANSPARENT);
  fg = CreateSolidBrush(RGB(170, 170, 102));
  tb = CreateSolidBrush(RGB(9, 9, 42));
  hl = CreateSolidBrush(RGB(16, 16, 49));
  txtH = 36; // <- this sets the overall scale of everything
  hfont = CreateFont(txtH, 0, 0, 0, FW_DONTCARE, FALSE, FALSE,
          FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
          TEXT("Times New Roman"));
  SelectObject(mhdc,hfont);
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;
  tbX = txtH * 2; tbY = txtH * 2; tbW = txtH * 25;
  ABC abc;
  GetCharABCWidths(mhdc, '0', '0', &abc);
  tabW = 8 * (abc.abcA + abc.abcB + abc.abcC);
  lineH = 1.2 * txtH + 0.5; tbH = 12 * lineH;
  leftM = txtH * 2.7 + 0.5; ln_o = 0.05 * txtH + 0.5;
                //Section: Prep memory
  hMapFile = CreateFileMapping( INVALID_HANDLE_VALUE, NULL,
          PAGE_READWRITE, 0, monW * monH * 4, L"leon01-shm");
  p = (unsigned*)MapViewOfFile( hMapFile, FILE_MAP_ALL_ACCESS,
          0, 0, monW * monH * 4);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR,
        int nShowCmd) {
  init();
  if (waW / txtH < 34 || waH / txtH < 23 || txtH < 10) {
          printf("txtH out of limit\n"); fflush(stdout); return 1; }
  WNDCLASS wc = {};
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = L"Main Window";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClass(&wc);
  hwnd = CreateWindowEx(0, wc.lpszClassName,
          L"Test GUI - Title Bar Text", WS_OVERLAPPEDWINDOW,
          txtH * 3, txtH * 2, txtH * 30, txtH * 21,
          NULL, NULL, hInstance, NULL);
  if (hwnd == NULL) return 1;
  ShowWindow(hwnd, nShowCmd);
  MSG msg = {};
  while (GetMessage(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  SelectObject(mhdc, GetStockObject(NULL_BRUSH));
  DeleteObject(hBitmap);
  SelectObject(mhdc, GetStockObject(DEFAULT_GUI_FONT));
  DeleteObject(hfont);
  DeleteObject(tb);
  DeleteObject(fg);
  DeleteObject(hl);
  DeleteDC(mhdc);
  UnmapViewOfFile(hMapFile);
  CloseHandle(hMapFile);
  return 0;
} 


