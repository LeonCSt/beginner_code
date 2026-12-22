/*   leon725.cpp | UTF8 Freetype2 text rendering.               [261127]
          Alt F4  or mouse click [X] to close

    - - - - in a UCRT64 terminal - - - - 
    g++ -I/ucrt64/include/freetype2 leon725.cpp -o leon.exe -lgdi32 -mwindows -municode -lfreetype

        * or *
g++ -static -g -O1 leon725.cpp -o leon.exe -lgdi32 -mwindows -municode \
    -I/ucrt64/include/freetype2 -lfreetype

     - - - - - -   prefix with the following for debug   - - - - - -
     g++ -fanalyzer -g -O1 . . .

     - - - - or - change into a CLANG64 terminal and  - - - - -
     clang++ -fsanitize=address -fno-omit-frame-pointer -g -O1 . . . 
  */

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <thread>
using namespace std;

HWND hwnd;
HDC mhdc;
HANDLE hMapFile;
HBITMAP hBitmap;
BITMAPINFO bmi;
FT_Library lbrry;
FT_Face face;
RECT rct;
unsigned *p;         // pixel array for window
bool commit, redraw = true;
int monW, monH, waW, waH, wW, wH, bufW, bufH;
int txtH, mX, mY;
unsigned char gct[256];  // gamma correction table


void microview() {
  redraw = false;
  int src, dst, end, mvx, mvy;
  int i, j, k, m, n;
  src = (mY - 10) * bufW + mX - 8;
  mvx = (bufW - 192) / 2; mvy = bufH - 240;
  dst = mvy * bufW + mvx;
  end = bufW * bufH;
  n = 0;
  while (dst < end) {
    i = dst; j = dst + 192; k = 0; m = src;
    while (i < j) {
      p[i] = p[m];
      if (k % 12 == 10) {
        m++; i++; k++;
      }
      i++; k++;	    
    }
    if (n % 12 == 10) {
      dst += bufW; n++;
      src += bufW;
    }
    dst += bufW; n++;
  }
  commit = true;
  rct.left = mvx; rct.top = mvy;
  rct.right = mvx + 192; rct.bottom = mvy + 240;
  InvalidateRect(hwnd, &rct, FALSE); 
}

void draw_glyph(int X, int Y, unsigned fg, unsigned bg) {
  if (Y < 0 || Y > bufH - face->glyph->bitmap.rows
          || X < 0 || X > bufW - face->glyph->bitmap.width) return;
  if(FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL)) return;
  unsigned char fR, fG, fB, bR, bG, bB;
  unsigned char *b = &face->glyph->bitmap.buffer[0];
  unsigned d;
  int i, j, k = 0, n, o;
  double r;
  fR = ((fg & 0xff0000) >> 16); fG = ((fg & 0xff00) >> 8);
  fB = (fg & 0xff); bR = ((bg & 0xff0000) >> 16);
  bG = ((bg & 0xff00) >> 8); bB = (bg & 0xff);
  j = Y + face->glyph->bitmap.rows;
  i = X + face->glyph->bitmap.width;
  for (Y; Y < j; Y++) {
    for (n = X; n < i; n++) {
      if (b[k] == 0) {}
      else if (b[k] == 255) {
        p[Y * bufW + n] = fg;
      }
      else {
        d = 0xff000000;
        r = gct[b[k]] / 255.0;
        o = r * fR + (1 - r) * bR + 0.5;
        d += o << 16;
        o = r * fG + (1 - r) * bG + 0.5;
        d += o << 8;
        o = r * fB + (1 - r) * bB + 0.5;
        d += o;
        p[Y * bufW + n] = d;
      }
      k++;
    }
  }
}

void text_run(int X, int Y, unsigned char *str, int length,
        unsigned fg) {
  int pos = 0, num, i;
  unsigned u, gi, bg;
  if (X > bufW - 50 || X < 0 || Y > bufH - 10 || Y < 30) return;
                    //Section: start run
  while (pos < length) {
    if (str[pos] < 128) {
      num = 1;
      u = str[pos];
    }
    else if ((str[pos] & 224) == 192) {
      num = 2;
      u = ((str[pos] & 31) << 6) + (str[pos + 1] & 63);
    }
    else if ((str[pos] & 240) == 224) {
      num = 3;
      u = ((str[pos] & 15) << 12) + ((str[pos + 1] & 63) << 6)
              + (str[pos + 2] & 63);
    }
    else if ((str[pos] & 248) == 240) {
      num = 4;
      u = ((str[pos] & 7) << 18) + ((str[pos + 1] & 63) << 12)
              + ((str[pos + 2] & 63) << 6) + (str[pos + 3] & 63);
    }
    else {
      pos++; continue;
    }
    if (u == 0) break;
    else if (u == 10) {
      X = 30; Y += txtH + 5;
      if (Y > bufH - 10) break;
    }
    else if(u == 9) {
      X += 100 - X % 100;
      if (X > bufW - 50) {
        X = 30; Y += txtH + 5;
        if (Y > bufH - 10) break;
      }
    }
    else if (u < 32 || (u > 127 && u < 161)) {
      pos += num; continue;
    }
    else {
      gi = FT_Get_Char_Index(face, u);
      if (FT_Load_Glyph(face, gi, 0)) break;
      if (face->glyph->bitmap.width != 0) {
        bg = p[(Y - (txtH / 3)) * bufW +
                X + ((face->glyph->advance.x >> 6) / 2)];
        draw_glyph(face->glyph->bitmap_left + X,
                Y - face->glyph->bitmap_top, fg, bg);
      }
      X += face->glyph->advance.x >> 6;
      if (X > bufW - 50) {
        X = 30; Y += txtH + 5;
        if (Y > bufH - 10) break;
      }
    }
    pos += num;
  }
}

int text_width(unsigned char* str, int length) {
  int pos = 0, num, i = 0;
  unsigned u, gi;
  while (pos < length) {
    if (str[pos] < 128) {
      num = 1;
      u = str[pos];
    }
    else if ((str[pos] & 224) == 192) {
      num = 2;
      u = ((str[pos] & 31) << 6) + (str[pos + 1] & 63);
    }
    else if ((str[pos] & 240) == 224) {
      num = 3;
      u = ((str[pos] & 15) << 12) + ((str[pos + 1] & 63) << 6)
              + (str[pos + 2] & 63);
    }
    else if ((str[pos] & 248) == 240) {
      num = 4;
      u = ((str[pos] & 7) << 18) + ((str[pos + 1] & 63) << 12)
              + ((str[pos + 2] & 63) << 6) + (str[pos + 3] & 63);
    }
    else {
      pos++; continue;
    }
    if (u == 0) break;
    else if (u < 32 || (u > 127 && u < 161)) {
      pos += num; continue;
    }
    else {
      gi = FT_Get_Char_Index(face, u);
      if (FT_Load_Glyph(face, gi, 0)) break;
      i += face->glyph->advance.x >> 6;
    }
    pos += num;
  }
  return i;
}

void resizeDraw() {
  redraw = false;
  //RECT rct, txtRct; 
  bufW = wW; bufH = wH;
              //Section: Direct pixel drawing
  int i, j, m, n;
  j = bufW * bufH;
  for (i = 0; i < j; i++) p[i] = 0xff000022;
                //Section: Gradient
  j = (bufW - 256) / 2 - 30;
  m = (25 * bufW + j);
  for (i = 0; i < 60; i++) {
    for (n = 0; n < 256; n++) {
      p[m] = n;
      m++;
    }
    m += bufW - 255;
  }
                //Section: text rendering
  unsigned char ttl[] = "Text Rendering";
  i = strlen(reinterpret_cast<const char*>(ttl));
  j = (bufW - text_width(ttl, i)) / 2;
  text_run(j, 65, ttl, i, 0xffaaaa66);
  unsigned char doc[] = "\tSimple rendering with extra strengthening on edge pixels (pseudo gamma correction). No kerning. Assuming 'flat' or gradient background. Does not offer texture or gradient foreground.\n\tUtf8 encoding L♡VE, j☺y, Pe☮ce.\n\tBecause it uses FreeType2, almost any level of complexity can be added to this basic approach...like kerning, textured foreground and background, sub pixel rendering etc.\n\tRegards ←";
  i = strlen(reinterpret_cast<const char*>(doc));
  text_run(30, 120, &doc[0], i, 0xffaaaa66);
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
  commit = true;
  rct.left = 0; rct.top = 0;
  rct.right = bufW; rct.bottom = bufH;
  InvalidateRect(hwnd, &rct, FALSE); 
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam,
        LPARAM lParam) {
  switch (uMsg) {
    case WM_GETMINMAXINFO: {
      RECT rect = {0, 0, 640, 360};  // define minimum client size here
      AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
      MINMAXINFO* mmi = (MINMAXINFO*)lParam;
      mmi->ptMinTrackSize.x = rect.right - rect.left;
      mmi->ptMinTrackSize.y = rect.bottom - rect.top;
      mmi->ptMaxTrackSize.x = waW;
      mmi->ptMaxTrackSize.y = waH;
      return 0; }
    case WM_KEYDOWN:
      //printf("KEYDOWN: %d\n", wParam); fflush(stdout);
      if (wParam == 27 || wParam == 81) PostQuitMessage(0); //Esc or [Q]
      return 0;
    case WM_MOUSEMOVE: {
      mX = (short)LOWORD(lParam); mY = (short)HIWORD(lParam);
      if (redraw && mX > 7 && mX < bufW - 8
              && mY > 9 && mY < bufH - 10) {
        thread t2(microview); t2.detach();
      }
      return 0; }
    case WM_PAINT: {
      HDC hdc;
      PAINTSTRUCT ps;
      if (!commit) break;
      hdc = BeginPaint(hwnd, &ps);
      BitBlt(hdc, 0, 0, bufW, bufH, mhdc, 0, 0, SRCCOPY);
      EndPaint(hwnd, &ps);
      commit = false; redraw = true;
      return 0; }
    case WM_SIZE: 
      wW = LOWORD(lParam); wH = HIWORD(lParam);
      if (wW < 640 || wH < 360)  break; //window minimized
      if (redraw && (bufW != wW || bufH != wH)) { 
              thread t1(resizeDraw); t1.detach(); }
      return 0; 
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int init() {
  mhdc = CreateCompatibleDC(NULL);
              //Section: Getting output spaces
  RECT workArea;
  SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0);
  waW = workArea.right - workArea.left;
  waH = workArea.bottom - workArea.top;
  DEVMODE dm = { 0 };
  dm.dmSize = sizeof(dm);
  for (int i = 0; EnumDisplaySettings(NULL, i, &dm); ++i) {
    if (dm.dmPelsWidth > monW ||
        (dm.dmPelsWidth == monW && dm.dmPelsHeight > monH)) {
      monW = dm.dmPelsWidth;
      monH = dm.dmPelsHeight;
    }
  }
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;
                //Section: Prep memory
  //printf("Setting up shared memory\n"); fflush(stdout);
  hMapFile = CreateFileMapping( INVALID_HANDLE_VALUE, NULL,
          PAGE_READWRITE, 0, monW * monH * 4, L"leon01-shm");
  if (!hMapFile) {
    printf("Shared memory mapping failed\n"); fflush(stdout); return 1;
  }
  p = (unsigned*)MapViewOfFile( hMapFile, FILE_MAP_ALL_ACCESS,
          0, 0, monW * monH * 4);
                //Section: Prep font
  if (FT_Init_FreeType(&lbrry)) {
    printf("font library not loaded\n"); fflush(stdout); return 1;
  }
  if (FT_New_Face(lbrry,
          "/msys64/ucrt64/share/fonts/gnu-free/FreeSerif.otf",
          0, &face)) {
    printf("font not loaded\n"); fflush(stdout); return 1;
  }
  //printf("number of glyphs in this font = %d\n", face->num_glyphs);
  //fflush(stdout);
  txtH = 28;
  FT_Set_Pixel_Sizes(face, 0, txtH);
                //Section: make table
  int i, j = 0;
  double c, d;
  unsigned char cv[] = {5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20,
                        23, 27, 32, 39}; //curve
  d = 255.5;
  for (i = 255; i > -1; i--) {
    gct[i] = d;
    if (i % 16 == 15) {
       c = cv[j] / 16.0;
       j++;
    }
    d -= c;
  }
  return 0;
}

void clean_up() {
  if (hBitmap) {
    SelectObject(mhdc, GetStockObject(NULL_BRUSH));
    DeleteObject(hBitmap);
  }
  if (mhdc) DeleteDC(mhdc);
  if (face) FT_Done_Face(face);
  if (lbrry) FT_Done_FreeType(lbrry);
  if (hMapFile) {
    UnmapViewOfFile(hMapFile);
    CloseHandle(hMapFile);
  }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR,
        int nShowCmd) {
  if (init()) { clean_up(); return 1; }
  WNDCLASS wc = {};
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = L"Main Window";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClass(&wc);
  hwnd = CreateWindowEx(0, wc.lpszClassName,
          L"Test GUI - Title Bar Text", WS_OVERLAPPEDWINDOW,
          480, 270, 960, 640, NULL, NULL, hInstance, NULL);
  if (hwnd == NULL) return 0;
  ShowWindow(hwnd, nShowCmd);
  MSG msg = {};
  while (GetMessage(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  clean_up();
  return 0;
} 

