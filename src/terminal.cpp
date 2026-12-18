#include "ui.hpp"
namespace {
string urlAt(GdkEventButton *ev) {
  auto e = (GdkEvent *)ev;
  g_autofree auto link = vte_terminal_hyperlink_check_event(terminal, e);
  g_autofree auto match = vte_terminal_match_check_event(terminal, e, nullptr);
  string url = link ? link : match ? match : "";
  if (!link) {
    while (!url.empty() && string(".,!?:;").find(url.back()) != string::npos)
      url.pop_back();
    while (url.ends_with(')') && count(url.begin(), url.end(), ')') >
                                     count(url.begin(), url.end(), '('))
      url.pop_back();
  }
  auto l = lower(url);
  return l.starts_with("https://") || l.starts_with("http://") ? url : "";
}
void browse(string url) {
  GError *err = nullptr;
  gtk_show_uri_on_window(GTK_WINDOW(win), url.c_str(), GDK_CURRENT_TIME, &err);
  if (err) {
    status(err->message);
    g_error_free(err);
  }
}
string pressed;
int x, y;
gboolean press(GtkWidget *w, GdkEventButton *e, gpointer) {
  pressed.clear();
  if (e->button == 1) {
    pressed = urlAt(e);
    x = e->x;
    y = e->y;
    return false;
  }
  if (e->button != 3)
    return false;
  auto uri = urlAt(e);
  auto m = gtk_menu_new();
  if (!uri.empty()) {
    menuEntry(m, "Open Link", [uri] { browse(uri); });
    menuEntry(m, "Copy Link", [uri] { copyText(uri); });
  }
  menuEntry(m, "Copy", [] {
    vte_terminal_copy_clipboard_format(terminal, VTE_FORMAT_TEXT);
  });
  menuEntry(m, "Paste", [] { vte_terminal_paste_clipboard(terminal); });
  popup(m, (GdkEvent *)e, w);
  return true;
}
gboolean release(GtkWidget *w, GdkEventButton *e, gpointer) {
  if (e->button == 1 && !pressed.empty() &&
      !gtk_drag_check_threshold(w, x, y, e->x, e->y) && urlAt(e) == pressed)
    browse(pressed);
  pressed.clear();
  return false;
}
gboolean keys(GtkWidget *, GdkEventKey *e, gpointer) {
  auto key = gdk_keyval_to_lower(e->keyval);
  auto mod = e->state & gtk_accelerator_get_default_mod_mask();
  if ((key == GDK_KEY_v && (mod == GDK_CONTROL_MASK ||
                            mod == (GDK_CONTROL_MASK | GDK_SHIFT_MASK))) ||
      (key == GDK_KEY_Insert && mod == GDK_SHIFT_MASK)) {
    vte_terminal_paste_clipboard(terminal);
    return true;
  }
  if (key == GDK_KEY_c && mod == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
    vte_terminal_copy_clipboard_format(terminal, VTE_FORMAT_TEXT);
    return true;
  }
  return false;
}
guint pendingActivity = 0;
bool connected = false;
void setActivity(string value) {
  if (value != gtk_label_get_text(GTK_LABEL(activityLabel)))
    gtk_label_set_text(GTK_LABEL(activityLabel), value.c_str());
}
gboolean activity(gpointer) {
  pendingActivity = 0;
  if (!terminal || !connected)
    return G_SOURCE_REMOVE;
  glong row = 0, col = 0;
  vte_terminal_get_cursor_position(terminal, &col, &row);
  g_autofree auto content = vte_terminal_get_text_range_format(
      terminal, VTE_FORMAT_TEXT, max(0L, row - 11), 0, row,
      vte_terminal_get_column_count(terminal), nullptr);
  if (!content)
    return G_SOURCE_REMOVE;
  string s = lower(content);
  size_t end = s.size();
  for (int n = 0; n < 12 && end; n++) {
    auto start = s.rfind('\n', end - 1);
    auto line = s.substr(start + 1, end - start - 1);
    end = start == string::npos ? 0 : start;
    if (line.find("thinking") != string::npos ||
        line.find("reasoning") != string::npos ||
        line.find("pondering") != string::npos) {
      setActivity("THINKING");
      break;
    }
    if (line.starts_with("• ") || line.starts_with("● ")) {
      setActivity(line.find("ran ") != string::npos ||
                          line.find("running ") != string::npos ||
                          line.find("command ") != string::npos
                      ? "COMMAND"
                      : "TALKING");
      break;
    }
    if (line.starts_with("› ")) {
      setActivity("READY");
      break;
    }
  }
  return G_SOURCE_REMOVE;
}
} // namespace
namespace {
GtkWidget *parked[providers::Count]{};
string cloudSession;
bool cloudConnected = false;
string cloudState;
bool exited(GtkWidget *w) {
  return g_object_get_data(G_OBJECT(w), "exited") != nullptr;
}
void resetActivity() {
  if (pendingActivity) {
    g_source_remove(pendingActivity);
    pendingActivity = 0;
  }
  viewSession({});
  connected = false;
}
} // namespace

void toggleTerminal(providers::Id target) {
  if (!providers::local()) {
    cloudConnected = connected;
    cloudState = gtk_label_get_text(GTK_LABEL(activityLabel));
  }
  resetActivity();
  if (termWidget)
    gtk_widget_hide(termWidget);
  parked[providers::current]=termWidget;
  termWidget=exchange(parked[target],nullptr);
  terminal = termWidget ? VTE_TERMINAL(termWidget) : nullptr;
  providers::current=target;
  if (!termWidget) {
    if (providers::local())
      openLocal();
    else
      openTerminal(project(), "", "bash");
    return;
  }
  applyTheme();
  gtk_widget_show(termWidget);
  gtk_widget_grab_focus(termWidget);
  if (exited(termWidget)) {
    setActivity("EXITED");
  } else if (providers::local()) {
    setActivity(providers::copilot()?"COPILOT":"HERMES");
  } else {
    connected = cloudConnected;
    setActivity(cloudState);
    if (connected)
      viewSession(cloudSession);
  }
}

bool hasParkedTerminal() { return parked[providers::Hermes] || parked[providers::Copilot]; }

void dropCloudTerminal() {
  if (providers::local() && parked[providers::Cloud]) {
    gtk_widget_destroy(parked[providers::Cloud]);
    parked[providers::Cloud]=nullptr;
    cloudSession.clear();
    cloudConnected=false;
  }
}

void openLocal(string sid, string profile, bool setup) {
  if (termWidget && !exited(termWidget)) {
    auto dialog = gtk_message_dialog_new(GTK_WINDOW(win), GTK_DIALOG_MODAL,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "Replace the running %s terminal?",providers::name());
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
        "This closes the current local terminal and can interrupt a running task.");
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL,
        "Replace", GTK_RESPONSE_ACCEPT, nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    decorate(dialog);
    int result = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    if (result != GTK_RESPONSE_ACCEPT)
      return;
  }
  if (!profile.empty() || setup) {
    if(!providers::copilot())hermes::profile = profile;
    hermes::setup = setup;
    gtk_entry_set_text(GTK_ENTRY(searchBox), "");
    refresh();
  }
  openTerminal("", sid, "local");
}

void openTerminal(string path, string sid, string mode) {
  resetActivity();
  if (mode != "local")
    cloudSession = sid;
  if (termWidget)
    gtk_widget_destroy(termWidget);
  termWidget = vte_terminal_new();
  terminal = VTE_TERMINAL(termWidget);
  pack(frameBox, termWidget, true);
  vte_terminal_set_scrollback_lines(terminal, 10000);
  vte_terminal_set_allow_hyperlink(terminal, true);
  auto re = vte_regex_new_for_match(R"link((?i)https?://[^\s<>"'`]+)link", -1,
                                    VTE_REGEX_FLAGS_DEFAULT | 0x400, nullptr);
  if (re) {
    auto tag = vte_terminal_match_add_regex(terminal, re, 0);
    vte_terminal_match_set_cursor_name(terminal, tag, "pointer");
    vte_regex_unref(re);
  }
  g_signal_connect(termWidget, "button-press-event", G_CALLBACK(press),
                   nullptr);
  g_signal_connect(termWidget, "button-release-event", G_CALLBACK(release),
                   nullptr);
  g_signal_connect(termWidget, "key-press-event", G_CALLBACK(keys), nullptr);
  auto current = termWidget;
  action(termWidget, "window-title-changed", [current, mode, sid] {
    if (mode == "local" || (current != termWidget && current != parked[providers::Cloud]))
      return;
    auto t = vte_terminal_get_window_title(VTE_TERMINAL(current));
    if (!t)
      return;
    string title = t, prefix = "NeuralDeck · ";
    if (current == parked[providers::Cloud]) {
      if (title.starts_with(prefix)) {
        cloudState = title.substr(prefix.size());
        cloudConnected = cloudState == "READY";
      } else if (cloudState == "CONNECTING") {
        cloudConnected = mode != "bash";
        cloudState = cloudConnected ? "READY" : "SHELL";
      }
      return;
    }
    if (title.starts_with(prefix)) {
      auto state = title.substr(prefix.size());
      connected = state == "READY";
      viewSession(connected ? sid : string{});
      setActivity(state);
    } else {
      // VTE can coalesce the bridge's READY and the program's first OSC title.
      if (string(gtk_label_get_text(GTK_LABEL(activityLabel))) ==
          "CONNECTING") {
        connected = mode != "bash";
        if (connected)
          viewSession(sid);
        setActivity(connected ? "READY" : "SHELL");
        if (connected && !pendingActivity)
          pendingActivity = g_timeout_add(150, activity, nullptr);
      }
      if (title != gtk_label_get_text(GTK_LABEL(statusLabel)))
        status(title);
    }
  });
  if (mode == "codex" || mode == "reattach")
    action(termWidget, "contents-changed", [current] {
      if (current == termWidget && connected && !pendingActivity)
        pendingActivity = g_timeout_add(150, activity, nullptr);
    });
  g_signal_connect(termWidget, "child-exited",
                   G_CALLBACK(+[](GtkWidget *w, int, gpointer) {
                     g_object_set_data(G_OBJECT(w), "exited", GINT_TO_POINTER(1));
                     if (w == termWidget) {
                       viewSession({});
                       connected = false;
                       setActivity("EXITED");
                       status("Shell exited");
                     }
                   }),
                   nullptr);
  bindTerminal();
  gtk_widget_show(termWidget);
  gtk_widget_grab_focus(termWidget);
  if (mode == "local") {
    setActivity(providers::copilot()?"COPILOT":"HERMES");
    hermes::spawn(terminal, sid);
    return;
  }
  string exe = fs::canonical("/proc/self/exe");
  char *args[] = {exe.data(),  const_cast<char *>("--shell"),
                  path.data(), sid.data(),
                  mode.data(), nullptr};
  setActivity("CONNECTING");
  status(path);
  vte_terminal_spawn_async(
      terminal, VTE_PTY_DEFAULT, nullptr, args, nullptr, G_SPAWN_DEFAULT,
      nullptr, nullptr, nullptr, -1, nullptr,
      [](VteTerminal *t, GPid, GError *e, gpointer) {
        if (t == terminal && e)
          status(e->message);
      },
      nullptr);
}
