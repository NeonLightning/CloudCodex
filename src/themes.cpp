#include "contrast.hpp"
#include "ui.hpp"
#include "acid.hpp"
static map<string, cairo_surface_t *> images;
static GtkCssProvider *provider;
// The frame and the sidebar use the same source image at different sizes.
// Keep one device-resolution raster per layer, including on HiDPI displays.
struct Raster {
  int width = 0, height = 0, scale = 0;
  cairo_surface_t *surface = nullptr;
  ~Raster() {
    if (surface)
      cairo_surface_destroy(surface);
  }
};
static map<string, Raster> layers;
static GdkRGBA color(string s) {
  GdkRGBA c{};
  gdk_rgba_parse(&c, s.c_str());
  return c;
}
static gboolean draw(GtkWidget *w, cairo_t *c, gpointer data) {
  string key = (const char *)data;
  if (!images.count(key))
    return false;
  auto surface = images[key];
  auto width = gtk_widget_get_allocated_width(w),
       height = gtk_widget_get_allocated_height(w);
  int iw = cairo_image_surface_get_width(surface),
      ih = cairo_image_surface_get_height(surface);
  cairo_save(c);
  if (key == "bar") {
    int target = min(width, iw);
    cairo_translate(c, (width - target) / 2., 0);
    width = target;
  }
  if (width <= 0 || height <= 0) {
    cairo_restore(c);
    return false;
  }
  int scale = gtk_widget_get_scale_factor(w);
  string slot = w == frameBox ? "frame" : key;
  // Retain the expanded and collapsed rasters across sidebar toggles.
  if (w != sidebar && !gtk_widget_get_visible(sidebar))
    slot += "-wide";
  auto &layer = layers[slot];
  if (!layer.surface || layer.width != width || layer.height != height ||
      layer.scale != scale) {
    if (layer.surface)
      cairo_surface_destroy(layer.surface);
    layer.width = width;
    layer.height = height;
    layer.scale = scale;
    layer.surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                               width * scale, height * scale);
    cairo_surface_set_device_scale(layer.surface, scale, scale);
    auto painter = cairo_create(layer.surface);
    bool logo = themeName == "Acid Burn" && key == "screen";
    bool portrait = key == "screen" && str(theme, "screen_layout") == "right-fade";
    if (portrait) {
      auto base = color(str(theme, "background"));
      gdk_cairo_set_source_rgba(painter, &base);
      cairo_paint(painter);
      double ratio = min(double(width) / iw, double(height) / ih);
      cairo_translate(painter, width - iw * ratio, (height - ih * ratio) / 2);
      cairo_scale(painter, ratio, ratio);
    } else if (logo) {
      cairo_set_source_rgb(painter, .035, .027, .035);
      cairo_paint(painter);
      double ratio = min(double(width) / iw, double(height) / ih);
      cairo_translate(painter, (width - iw * ratio) / 2, (height - ih * ratio) / 2);
      cairo_scale(painter, ratio, ratio);
    } else
      cairo_scale(painter, double(width) / iw, double(height) / ih);
    cairo_set_source_surface(painter, surface, 0, 0);
    if (portrait) {
      auto mask = cairo_pattern_create_linear(0, 0, iw, 0);
      cairo_pattern_add_color_stop_rgba(mask, 0, 0, 0, 0, 0);
      cairo_pattern_add_color_stop_rgba(mask, .45, 0, 0, 0, .30);
      cairo_pattern_add_color_stop_rgba(mask, 1, 0, 0, 0, .42);
      cairo_mask(painter, mask);
      cairo_pattern_destroy(mask);
    } else
      cairo_paint_with_alpha(painter, logo ? .24 : 1.);
    cairo_destroy(painter);
  }
  cairo_set_source_surface(c, layer.surface, 0, 0);
  cairo_paint(c);
  cairo_restore(c);
  return false;
}
static void paintMetal(cairo_t *c, acid::Frame &frame, int width, int height) {
  frame.render(width, height);
  auto surface = cairo_image_surface_create_for_data(
      reinterpret_cast<unsigned char *>(frame.pixels.data()),
      CAIRO_FORMAT_RGB24, width, height, width * 4);
  cairo_set_source_surface(c, surface, 0, 0);
  cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST);
  cairo_paint(c);
  cairo_surface_destroy(surface);
}

static gboolean drawBar(GtkWidget *w, cairo_t *c, gpointer) {
  if (themeName == "Acid Burn") {
    static acid::Frame bar(acid::Part::Toolbar), rail(acid::Part::Sidebar);
    cairo_save(c);
    paintMetal(c, w == toolbar ? bar : rail, gtk_widget_get_allocated_width(w),
               gtk_widget_get_allocated_height(w));
    cairo_restore(c);
  }
  return false;
}
static gboolean drawTrim(GtkWidget *w, cairo_t *c, gpointer) {
  if (themeName != "Acid Burn" || !termWidget)
    return false;
  int x, y;
  if (!gtk_widget_translate_coordinates(termWidget, w, 0, 0, &x, &y))
    return false;
  int width = gtk_widget_get_allocated_width(w);
  int height = gtk_widget_get_allocated_height(w);
  int right = x + gtk_widget_get_allocated_width(termWidget);
  int bottom = y + gtk_widget_get_allocated_height(termWidget);
  cairo_save(c);
  cairo_rectangle(c, 0, 0, width, height);
  cairo_rectangle(c, x, y, right - x, bottom - y);
  cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD);
  cairo_clip(c);
  cairo_set_fill_rule(c, CAIRO_FILL_RULE_WINDING);
  static acid::Frame frame;
  paintMetal(c, frame, width, height);
  cairo_restore(c);
  return false;
}

static void paintSkull(cairo_t *c, double width) {
  cairo_translate(c, width * .36, width * .94);
  cairo_scale(c, width * .32, width * .32);
  cairo_set_source_rgb(c, .024, .051, .031);
  cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_width(c, .16);
  cairo_arc(c, 0, -.18, .71, G_PI, 2 * G_PI);
  for (int sign : {1, -1}) {
    if (sign < 0)
      cairo_move_to(c, -.71, -.18);
    cairo_line_to(c, sign * .71, .22);
    cairo_line_to(c, sign * .47, .40);
    cairo_line_to(c, sign * .47, .58);
  }
  cairo_move_to(c, -.62, -.51);
  cairo_line_to(c, .70, -.06);
  for (double x : {-.09, .09}) {
    cairo_move_to(c, x, .35);
    cairo_line_to(c, x, .44);
  }
  for (double x : {-.33, -.11, .11, .33}) {
    cairo_move_to(c, x, .71);
    cairo_line_to(c, x, .97);
  }
  cairo_stroke(c);
  cairo_arc(c, -.32, -.03, .20, 0, 2 * G_PI);
  cairo_fill(c);
  cairo_arc(c, .25, -.16, .27, 0, 2 * G_PI);
  cairo_fill(c);
  cairo_set_line_width(c, .12);
  cairo_move_to(c, .18, -1.30);
  cairo_line_to(c, 1.87, .07);
  cairo_line_to(c, .45, 1.37);
  cairo_stroke(c);
  cairo_translate(c, 1.14, .07);
  cairo_set_line_width(c, .045);
  cairo_arc(c, 0, 0, .30, 0, 2 * G_PI);
  cairo_move_to(c, -.22, -.22);
  cairo_line_to(c, .22, .22);
  for (int i = 0; i < 12; ++i) {
    cairo_rotate(c, G_PI / 6);
    cairo_move_to(c, .14, 0);
    cairo_line_to(c, .22, 0);
  }
  cairo_stroke(c);
}

// Keep the watermark independent of the scrollable list's height and GTK's
// partial damage regions. Never composite over rows outside the artwork.
static gboolean drawWatermark(GtkWidget *w, cairo_t *c, gpointer) {
  if (themeName != "Crash Override")
    return false;
  const int width = gtk_widget_get_allocated_width(w);
  const int top = width / 2;
  const int scale = gtk_widget_get_scale_factor(w);
  double x1, y1, x2, y2;
  cairo_clip_extents(c, &x1, &y1, &x2, &y2);
  if (width <= 0 || y2 <= top || y1 >= top + width)
    return false;
  auto &layer = layers["crash-watermark"];
  if (!layer.surface || layer.width != width || layer.scale != scale) {
    if (layer.surface)
      cairo_surface_destroy(layer.surface);
    layer.width = layer.height = width;
    layer.scale = scale;
    layer.surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * scale,
                                                width * scale);
    cairo_surface_set_device_scale(layer.surface, scale, scale);
    auto painter = cairo_create(layer.surface);
    cairo_translate(painter, 0, -top);
    paintSkull(painter, width);
    cairo_destroy(painter);
  }
  cairo_save(c);
  cairo_rectangle(c, 0, top, width, width);
  cairo_clip(c);
  cairo_set_source_surface(c, layer.surface, 0, top);
  cairo_paint_with_alpha(c, .16);
  cairo_restore(c);
  return false;
}
static gboolean drawScrollGrip(GtkWidget *w, cairo_t *cr, gpointer) {
  gint start, end;
  gtk_range_get_slider_range(GTK_RANGE(w), &start, &end);
  if (end - start < 20)
    return FALSE;
  auto ink = color(str(theme, "background", "#111111"));
  gdk_cairo_set_source_rgba(cr, &ink);
  int x = gtk_widget_get_allocated_width(w) / 2;
  for (int dy : {-4, 0, 4})
    cairo_rectangle(cr, x - 4, (start + end) / 2 + dy, 8, 2);
  cairo_fill(cr);
  return FALSE;
}

void loadThemes() {
  g_signal_connect_after(termScroll, "draw", G_CALLBACK(drawScrollGrip), nullptr);
  provider = gtk_css_provider_new();
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  for (auto &f : fs::directory_iterator(homeDir / "themes")) {
    if (f.path().extension() != ".json")
      continue;
    auto t = J::parse(ifstream(f.path()), nullptr, false);
    if (!t.is_object())
      continue;
    // Legacy themes keep their CSS inside the JSON file.
    if (!t.contains("css")) {
      auto path = f.path();
      ifstream sheet(path.replace_extension(".css"));
      if (sheet)
        t["css"] = string(istreambuf_iterator<char>(sheet), {});
    } else if (f.path().stem() == "Acid Burn" && t["css"].is_string()) {
      t["css"] = str(t, "css") + "#bar.titlebar {background: transparent;}";
    }
    presets[f.path().stem().string()] = std::move(t);
  }
  if (presets.empty())
    throw runtime_error("Missing theme presets");
  int ix = 0, sel = 0;
  for (auto &[name, t] : presets) {
    if (lower(name) == lower(str(config, "theme")))
      sel = ix;
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), name.c_str());
    ix++;
  }
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo), sel);
  g_signal_connect(sidebar, "draw", G_CALLBACK(drawBar), nullptr);
  g_signal_connect(toolbar, "draw", G_CALLBACK(drawBar), nullptr);
  g_signal_connect(motif, "draw", G_CALLBACK(draw), (gpointer) "bar");
  g_signal_connect(sidebar, "draw", G_CALLBACK(draw), (gpointer) "sidebar");
  g_signal_connect(frameBox, "draw", G_CALLBACK(draw), (gpointer) "sidebar");
  g_signal_connect_after(frameBox, "draw", G_CALLBACK(drawTrim), nullptr);
  g_signal_connect_after(listing, "draw", G_CALLBACK(drawWatermark), nullptr);
  action(combo, "changed", [] {
    applyTheme();
    config["theme"] = lower(themeName);
    savePreferences();
    showRows();
    if (termWidget)
      gtk_widget_grab_focus(termWidget);
  });
  applyTheme();
}
void applyTheme() {
  g_autofree auto choice =
      gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
  if (!choice)
    return;
  if (themeName != choice) {
    themeName = choice;
    theme = presets[themeName];
    for (auto &[key, surface] : images)
      cairo_surface_destroy(surface);
    layers.clear();
    images.clear();
    for (string kind : {"bar", "sidebar", "screen"}) {
      auto f = homeDir / "themes" / (themeName + "." + kind + ".png");
      if (kind == "screen" && !fs::exists(f)) {
        f.replace_extension(".jpg");
        if (fs::exists(f)) {
          g_autoptr(GdkPixbuf) pix = gdk_pixbuf_new_from_file(f.c_str(), nullptr);
          if (pix) images[kind] = gdk_cairo_surface_create_from_pixbuf(pix, 1, nullptr);
        }
        continue;
      }
      if (fs::exists(f)) {
        auto s = cairo_image_surface_create_from_png(f.c_str());
        if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) {
          int contrast = theme.value("art_contrast", 100);
          if (contrast != 100 &&
              cairo_image_surface_get_format(s) == CAIRO_FORMAT_RGB24) {
            cairo_surface_flush(s);
            adjustContrast(cairo_image_surface_get_data(s),
                           cairo_image_surface_get_width(s),
                           cairo_image_surface_get_height(s),
                           cairo_image_surface_get_stride(s), contrast);
            cairo_surface_mark_dirty(s);
          }
          images[kind] = s;
        } else
          cairo_surface_destroy(s);
      }
    }
    string cssData = str(theme, "css");
    string face = str(theme, "ui_font", "monospace");
    cssData += "#sidebar row label, #bar button label, #sidebar entry, "
               "#sidebar button label, #status {font-family: '" +
               face + "', 'DejaVu Sans Mono', monospace; font-size: " +
               to_string(theme.value("ui_size", 15)) +
               "px;} #bar .app-title {font-family: '" + face + "', monospace;}";
    cssData += "button#reveal-sessions "
               "{padding:0;min-width:19px;min-height:50px;border-left:none;"
               "border-radius:0 5px 5px 0;} button#reveal-sessions label "
               "{font-family:'DejaVu Sans Mono';font-size:12px;}";
    cssData += "button#shortcut-help "
               "{min-width:22px;min-height:22px;padding:0;border-radius:12px;} "
               "button#shortcut-help label "
               "{font-family:Sans;font-weight:bold;font-size:14px;}";
    // Keep the rail distinct from both the wallpaper and the desktop GTK theme.
    const auto track = str(theme, "background", "#111111");
    const auto thumb = str(theme, "accent", "#eeeeee");
    const auto hover = str(theme, "foreground", "#ffffff");
    cssData +=
        "#terminal-rail {background:" + track + ";border-left:1px solid " + thumb + ";}"
        "#terminal-rail button, #terminal-rail button label {"
        "font: bold 12px Sans;min-width:20px;min-height:20px;padding:0;margin:0;"
        "border:0;border-radius:0;box-shadow:none;text-shadow:none;"
        "background:" + thumb + ";color:" + track + ";}"
        "#terminal-rail button:hover label {background:" + hover + ";}"
        "#terminal-scroll, #terminal-scroll contents, #terminal-scroll trough {"
        "background:" + track + ";border:none;box-shadow:none;min-width:20px;"
        "padding:0;margin:0;opacity:1;}"
        "#terminal-scroll slider {min-width:14px;min-height:36px;"
        "margin:3px;border:1px solid " + thumb + ";border-radius:4px;"
        "box-shadow:none;opacity:1;background:" + thumb + ";}"
        "#terminal-scroll slider:hover, #terminal-scroll slider:active "
        "{background:" + hover + ";}";
    if (themeName == "Cereal Killer")
      cssData += "#terminal-scroll slider {background:linear-gradient(to right,"
                 "#ea5839 0%,#ffbe0a 32%,#ffbe0a 68%,#ea5839 100%);}";
    cssData += "#file-list, #file-preview text {background:"+track+";color:"+hover+";} #file-list:selected {background:"+thumb+";color:"+track+";} #files-tab {padding: 1px 10px; min-height: 20px;}";
    cssData += windowStyle(themeName);
    gtk_css_provider_load_from_data(provider, cssData.c_str(), -1, nullptr);
    gtk_label_set_text(GTK_LABEL(brand),
                       themeName == "Terminal 80"      ? "> NEURALDECK_"
                       : themeName == "Cyberpunk 2077" ? "NEURAL / DECK"
                                                       : "NEURALDECK");
    gtk_widget_queue_draw(win);
  }
  if (!terminal)
    return;
  auto fg = color(str(theme, "foreground")),
       bg = color(str(theme, "background")),
       accent = color(str(theme, "accent"));
  vector<GdkRGBA> palette;
  if (theme.contains("palette"))
    for (auto &hex : theme["palette"])
      palette.push_back(color("#" + hex.get<string>()));
  if (palette.size() != 16)
    palette.clear();
  vte_terminal_set_colors(terminal, &fg, &bg, palette.data(), palette.size());
  vte_terminal_set_clear_background(terminal, !images.count("screen"));
  vte_terminal_set_color_cursor(terminal, &accent);
  vte_terminal_set_color_cursor_foreground(terminal, &bg);
  vte_terminal_set_color_highlight(terminal, &accent);
  vte_terminal_set_color_highlight_foreground(terminal, &bg);
  vte_terminal_set_color_bold(terminal, &accent);
  string shape = str(theme, "cursor");
  vte_terminal_set_cursor_shape(
      terminal, shape == "IBEAM"       ? VTE_CURSOR_SHAPE_IBEAM
                : shape == "UNDERLINE" ? VTE_CURSOR_SHAPE_UNDERLINE
                                       : VTE_CURSOR_SHAPE_BLOCK);
  auto font = pango_font_description_from_string(
      str(config, "font", str(theme, "font", "Monospace 11")).c_str());
  auto primary = pango_font_description_get_family(font);
  auto family = string(primary ? primary : "Monospace") +
                ", DejaVu Sans Mono, Hack, monospace";
  pango_font_description_set_family(font, family.c_str());
  vte_terminal_set_font(terminal, font);
  pango_font_description_free(font);
}
void bindTerminal() {
  g_signal_connect(termWidget, "draw", G_CALLBACK(draw), (gpointer) "screen");
  g_signal_connect_after(
      termWidget, "draw",
      G_CALLBACK(+[](GtkWidget *w, cairo_t *c, gpointer) -> gboolean {
        if (themeName == "Terminal 80") {
          cairo_set_source_rgba(c, 0, .03, 0, .13);
          for (int y = 0; y < gtk_widget_get_allocated_height(w); y += 3)
            cairo_rectangle(c, 0, y, gtk_widget_get_allocated_width(w), 1);
          cairo_fill(c);
        }
        return false;
      }),
      nullptr);
  applyTheme();
}
