#include "ui.hpp"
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
    cairo_scale(painter, double(width) / iw, double(height) / ih);
    cairo_set_source_surface(painter, surface, 0, 0);
    cairo_paint(painter);
    cairo_destroy(painter);
  }
  cairo_set_source_surface(c, layer.surface, 0, 0);
  cairo_paint(c);
  cairo_restore(c);
  return false;
}
void loadThemes() {
  provider = gtk_css_provider_new();
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  for (auto &f : fs::directory_iterator(homeDir / "themes")) {
    if (f.path().extension() != ".json")
      continue;
    auto t = J::parse(ifstream(f.path()), nullptr, false);
    if (t.is_object())
      presets[f.path().stem().string()] = t;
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
  g_signal_connect(motif, "draw", G_CALLBACK(draw), (gpointer) "bar");
  g_signal_connect(sidebar, "draw", G_CALLBACK(draw), (gpointer) "sidebar");
  g_signal_connect(frameBox, "draw", G_CALLBACK(draw), (gpointer) "sidebar");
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
      if (fs::exists(f)) {
        auto s = cairo_image_surface_create_from_png(f.c_str());
        if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS)
          images[kind] = s;
        else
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
    gtk_css_provider_load_from_data(provider, cssData.c_str(), -1, nullptr);
    gtk_label_set_text(GTK_LABEL(brand),
                       themeName == "Terminal 80"      ? "> CLOUDCODEX_"
                       : themeName == "Cyberpunk 2077" ? "CLOUD / CODEX"
                                                       : "CLOUDCODEX");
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
