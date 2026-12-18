#include "ui.hpp"
#include "window_controls.hpp"

namespace {
enum Control { Minimize, Maximize, Close };

void syncMaximize(GtkWidget *window, GtkWidget *button) {
  bool full = gtk_window_is_maximized(GTK_WINDOW(window));
  auto title = full ? "Restore" : "Maximize";
  gtk_widget_set_tooltip_text(button, title);
  atk_object_set_name(gtk_widget_get_accessible(button), title);
  gtk_widget_queue_draw(button);
}

// Draw the symbols independently of the selected terminal font.
gboolean symbol(GtkWidget *w, cairo_t *cr, gpointer data) {
  int id = GPOINTER_TO_INT(data);
  auto button = gtk_widget_get_parent(w);
  GdkRGBA ink;
  gtk_style_context_get_color(gtk_widget_get_style_context(button),
                              gtk_widget_get_state_flags(button), &ink);
  gdk_cairo_set_source_rgba(cr, &ink);
  cairo_translate(cr, gtk_widget_get_allocated_width(w) / 2,
                  gtk_widget_get_allocated_height(w) / 2);
  cairo_set_line_width(cr, 1.6);
  if (id == Minimize) {
    cairo_move_to(cr, -5, 4);
    cairo_line_to(cr, 5, 4);
  } else if (id == Close) {
    cairo_move_to(cr, -4.5, -4.5);
    cairo_line_to(cr, 4.5, 4.5);
    cairo_move_to(cr, 4.5, -4.5);
    cairo_line_to(cr, -4.5, 4.5);
  } else if (gtk_window_is_maximized(GTK_WINDOW(gtk_widget_get_toplevel(w)))) {
    cairo_rectangle(cr, -5, -2, 7, 7);
    cairo_move_to(cr, -2, -2);
    cairo_line_to(cr, -2, -5);
    cairo_line_to(cr, 5, -5);
    cairo_line_to(cr, 5, 2);
    cairo_line_to(cr, 2, 2);
  } else {
    cairo_rectangle(cr, -4.5, -4.5, 9, 9);
  }
  cairo_stroke(cr);
  return false;
}
} // namespace

void decorate(GtkWidget *window, GtkWidget *bar) {
  auto target = GTK_WINDOW(window);
  if (!bar) {
    bar = box();
    css(bar, "bar");
    auto title = label(gtk_window_get_title(target));
    styleClass(title, "app-title");
    pack(bar, title, true);
  }
  // GTK handles title-bar dragging, double-clicks and compositor resize grips.
  gtk_window_set_titlebar(target, bar);
  auto group = box(false, 4);
  gtk_widget_set_valign(group, GTK_ALIGN_CENTER);
  gtk_widget_set_margin_start(group, 6);
  pack(bar, group);
  for (int id : {Minimize, Maximize, Close}) {
    if (id == Minimize && gtk_window_get_transient_for(target))
      continue;
    if (id == Maximize && !gtk_window_get_resizable(target))
      continue;
    const char *tip = id == Minimize ? "Minimize" : id == Close ? "Close" : "Maximize";
    auto b = gtk_button_new();
    styleClass(b, "window-control");
    styleClass(b, id == Close ? "close-window" : id == Maximize ? "zoom-window" : "min-window");
    gtk_widget_set_tooltip_text(b, tip);
    gtk_widget_set_focus_on_click(b, false);
    atk_object_set_name(gtk_widget_get_accessible(b), tip);
    auto icon = gtk_drawing_area_new();
    gtk_widget_set_size_request(icon, 16, 16);
    gtk_container_add(GTK_CONTAINER(b), icon);
    g_signal_connect(icon, "draw", G_CALLBACK(symbol), GINT_TO_POINTER(id));
    if (id == Maximize)
      g_signal_connect_object(window, "notify::is-maximized",
          G_CALLBACK(+[](GtkWidget *w, GParamSpec *, gpointer p) {
            syncMaximize(w, GTK_WIDGET(p));
          }), b, GConnectFlags(0));
    action(b, "clicked", [target, id] {
      if (id == Close)
        gtk_window_close(target);
      else if (id == Minimize)
        gtk_window_iconify(target);
      else if (gtk_window_is_maximized(target))
        gtk_window_unmaximize(target);
      else
        gtk_window_maximize(target);
    });
    pack(group, b);
  }
  gtk_widget_show_all(bar);
}

string windowStyle(const string &name) {
  string rules = R"(
    #bar.titlebar {min-height: 28px; box-shadow: none;}
    #bar button.window-control {min-width: 27px; min-height: 24px; padding: 0; margin: 0;}
  )";
  switch (controlTrim(name)) {
  case Trim::Round:
    rules += "#bar button.window-control {min-width:24px; border-radius:50%;}";
    if (name == "Acid Burn")
      rules += R"(
        #bar button.window-control {border:1px solid #090709;color:#080619;background:radial-gradient(ellipse at 35% 25%,#cfceff,#7471da 55%,#2b285a);}
        #bar button.zoom-window {background:radial-gradient(ellipse at 35% 25%,#a3faff,#47bcd7 55%,#175668);}
        #bar button.close-window {background:radial-gradient(ellipse at 35% 25%,#ffaa93,#dd3924 55%,#671513);}
        #bar button.window-control:hover {color:white;}
      )";
    if (name == "Cereal Killer")
      rules += "#bar button.window-control {background:#ffcd45; color:#24172b; border:2px solid #24172b;}";
    break;
  case Trim::Bevel:
    rules += "#bar button.window-control {border-radius:0; border:1px solid #1e2630; box-shadow:inset 1px 1px white,inset -1px -1px #788490;}";
    break;
  case Trim::Cut:
    rules += "#bar button.window-control {border-radius:8px 0 8px 0; border-left-width:3px;}";
    break;
  case Trim::Outline:
    rules += "#bar button.window-control {border-radius:0; border-width:0 1px;}";
    break;
  default:
    break;
  }
  return rules + "#bar button.close-window:hover {background:#a22636;color:white;}";
}
