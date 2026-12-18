#pragma once
#include <gtk/gtk.h>

// VTE 0.80.1 can dispose its private state before GTK calls unrealize.
// Release the input window while VTE can still unregister it. Otherwise
// pointer events can target a freed terminal after a session change.
inline void destroyTerminalWidget(GtkWidget *widget) {
  if (gtk_widget_get_realized(widget))
    gtk_widget_unrealize(widget);
  gtk_widget_destroy(widget);
}
