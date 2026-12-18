#pragma once
#include "../acid.hpp"
#include "../window_controls.hpp"

static void acidTrim(HDC dc, int x, int width, int height) {
  using namespace Gdiplus;
  if (width <= 0 || height <= 0)
    return;
  Graphics g(dc);
  static acid::Frame bar(acid::Part::Toolbar);
  bar.render(W, 48);
  Bitmap top(W, 48, W * 4, PixelFormat32bppRGB,
             reinterpret_cast<BYTE *>(bar.pixels.data()));
  g.DrawImage(&top, 0, 0, W, 48);
  if (x == 285) {
    static acid::Frame rail(acid::Part::Sidebar);
    rail.render(x, height);
    Bitmap panel(x, height, x * 4, PixelFormat32bppRGB,
                 reinterpret_cast<BYTE *>(rail.pixels.data()));
    g.DrawImage(&panel, 0, 48, x, height);
  }
  static acid::Frame frame;
  frame.render(width, height);
  Bitmap rim(width, height, width * 4, PixelFormat32bppRGB,
             reinterpret_cast<BYTE *>(frame.pixels.data()));
  g.SetClip(Rect(x + acid::side, 48 + acid::cap, width - 2 * acid::side,
                 height - 2 * acid::cap),
            CombineModeExclude);
  g.DrawImage(&rim, x, 48, width, height);
}

static void windowSymbol(const DRAWITEMSTRUCT &item) {
  using namespace Gdiplus;
  auto dc = item.hDC;
  int id = item.CtlID;
  bool pressed = item.itemState & (ODS_SELECTED | ODS_FOCUS);
  auto trim = controlTrim(utf(themeName));
  auto rgbColor = [](COLORREF c) {
    return Color(GetRValue(c), GetGValue(c), GetBValue(c));
  };
  Color edge = rgbColor(accent), face = rgbColor(bg);
  if (themeName == L"Acid Burn") {
    edge = face;
    face = id == MinWindow   ? Color(157, 155, 244)
           : id == MaxWindow ? Color(84, 199, 218)
                             : Color(245, 103, 84);
  }
  if (themeName == L"Cereal Killer")
    swap(edge, face);
  if (pressed)
    swap(edge, face);
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  SolidBrush brush(face);
  Pen line(edge, 1.5f);
  GraphicsPath path;
  if (trim == Trim::Round)
    path.AddEllipse(3, 2, 24, 24);
  else if (trim == Trim::Cut) {
    Point points[] = {{1, 8}, {8, 1}, {29, 1}, {29, 20}, {22, 27}, {1, 27}};
    path.AddPolygon(points, 6);
  } else
    path.AddRectangle(Rect(1, 1, 28, 26));
  g.FillPath(&brush, &path);
  if (trim == Trim::Outline) {
    g.DrawLine(&line, 1, 2, 1, 26);
    g.DrawLine(&line, 29, 2, 29, 26);
  } else
    g.DrawPath(&line, &path);
  if (trim == Trim::Bevel) {
    Pen light(Color(240, 245, 252));
    g.DrawLine(&light, 2, 2, 27, 2);
    g.DrawLine(&light, 2, 2, 2, 25);
  }
  if (id == MinWindow)
    g.DrawLine(&line, 10, 18, 20, 18);
  else if (id == CloseWindowId) {
    g.DrawLine(&line, 11, 10, 19, 18);
    g.DrawLine(&line, 11, 18, 19, 10);
  } else if (IsZoomed(mainWin)) {
    g.DrawRectangle(&line, 10, 12, 7, 7);
    g.DrawLine(&line, 13, 9, 20, 9);
    g.DrawLine(&line, 20, 9, 20, 16);
  } else
    g.DrawRectangle(&line, 10, 9, 10, 10);
}

static LRESULT hitTest(HWND w, LPARAM l) {
  POINT p{short(LOWORD(l)), short(HIWORD(l))};
  ScreenToClient(w, &p);
  if (!IsZoomed(w)) {
    bool left = p.x < 6, right = p.x >= W - 6;
    if (p.y < 6)
      return left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
    if (p.y >= H - 6)
      return left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
    if (left || right)
      return left ? HTLEFT : HTRIGHT;
  }
  return p.y < 46 ? HTCAPTION : HTCLIENT;
}
