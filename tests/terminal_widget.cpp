// Build with g++ tests/terminal_widget.cpp $(pkg-config --cflags --libs vte-2.91)
// Run under Xvfb with the same GTK and VTE libraries as the target package.
#include "../src/terminal_widget.hpp"
#include <vte/vte.h>
#include <cstdio>

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  auto window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  auto box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(window), box);
  gtk_widget_show_all(window);
  for (int i = 0; i < 40; ++i) {
    auto terminal = vte_terminal_new();
    gtk_container_add(GTK_CONTAINER(box), terminal);
    gtk_widget_show(terminal);
    auto parent = gtk_widget_get_parent_window(terminal);
    if (i % 2)
      gtk_widget_hide(terminal); // parked tab
    destroyTerminalWidget(terminal);
    auto children = gdk_window_get_children(parent);
    bool stale = false;
    for (auto it = children; it; it = it->next) {
      gpointer owner = nullptr;
      gdk_window_get_user_data(GDK_WINDOW(it->data), &owner);
      stale |= owner == terminal;
    }
    g_list_free(children);
    if (stale) {
      std::fprintf(stderr, "Stale terminal input window on iteration %d\n", i);
      return 1;
    }
  }
  gtk_widget_destroy(window);
}
