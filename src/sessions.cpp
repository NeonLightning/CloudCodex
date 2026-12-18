#include "ui.hpp"
#include "unread.hpp"
namespace {
vector<J> sessions, buffer;
unsigned revision = 0;
string base = "/api/providers/sessions/";
string titleOf(const J &row) {
  auto title = str(row, "sessionTitle");
  return title.empty() ? str(row, "sessionId") : title;
}
J &item(GtkListBoxRow *row) {
  return *static_cast<J *>(g_object_get_data(G_OBJECT(row), "item"));
}
J pins;
bool recentDone = false;
void publish() {
  if (!recentDone || pins.is_null())
    return;
  sessions.clear();
  set<string> seen;
  for (auto &r : pins.at("sessions"))
    if (str(r, "provider") == "codex") {
      r["pinned"] = true;
      seen.insert(str(r, "sessionId"));
      sessions.push_back(r);
    }
  for (auto &r : buffer)
    if (seen.insert(str(r, "sessionId")).second)
      sessions.push_back(move(r));
  if (unread::initialize(config))
    savePreferences();
  showRows();
  status(to_string(sessions.size()) + " sessions loaded");
}
void page(unsigned gen, size_t offset) {
  get(base + "recent?limit=100&offset=" + to_string(offset),
      [gen, offset](J d) {
        if (gen != revision)
          return;
        auto &list = d.at("conversations");
        for (auto &r : list)
          if (str(r, "provider") == "codex")
            buffer.push_back(r);
        if (!list.empty() && d.value("hasMore", false) &&
            offset + list.size() < 1000)
          return page(gen, offset + list.size());
        recentDone = true;
        publish();
      });
}
void openId(string sid) {
  get(base + escape(sid),
      [sid](J d) { if (!providers::local()) openTerminal(d.at("project").at("path"), sid); });
}
void command(J row, string op) {
  auto sid = str(row, "sessionId"), path = base + escape(sid);
  auto reload = [](J) { refresh(); };
  if (op == "copy")
    return get(path + "/provider-id", [](J d) {
      copyText(d.at("sessionId"));
      status("Codex session ID copied");
    });
  if (op == "pin")
    return api("PUT", path + "/pin",
               {{"isPinned", !row.value("pinned", false)}}, reload);
  if (op == "fork")
    return api("POST", path + "/fork", J::object(), [](J d) {
      refresh();
      openId(d.at("sessionId"));
    });
  auto d = gtk_dialog_new_with_buttons(
      (op + " session").c_str(), GTK_WINDOW(win), GTK_DIALOG_MODAL, "Cancel",
      GTK_RESPONSE_CANCEL, op.c_str(), GTK_RESPONSE_OK, nullptr);
  gtk_container_set_border_width(GTK_CONTAINER(d), 15);
  decorate(d);
  auto area = gtk_dialog_get_content_area(GTK_DIALOG(d));
  auto entry = gtk_entry_new();
  if (op == "Rename") {
    gtk_entry_set_text(GTK_ENTRY(entry), titleOf(row).c_str());
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 38);
    pack(area, entry);
    gtk_entry_set_activates_default(GTK_ENTRY(entry), true);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
  } else {
    auto note = label(
        titleOf(row) +
        (op == "Delete" ? "\nPermanently delete this session and its history?"
                        : "\nArchive this session?"));
    gtk_label_set_max_width_chars(GTK_LABEL(note), 48);
    gtk_label_set_line_wrap(GTK_LABEL(note), true);
    pack(area, note);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CANCEL);
    g_object_ref_sink(entry);
  }
  gtk_widget_show_all(d);
  bool ok = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
  auto name = text(entry);
  if (op != "Rename")
    g_object_unref(entry);
  gtk_widget_destroy(d);
  if (!ok)
    return;
  if (op == "Rename") {
    if (name.find_first_not_of(" \n\t") != string::npos)
      api("PUT", path, {{"summary", name}}, reload);
  } else
    api("DELETE", path + (op == "Delete" ? "?force=true" : "?force=false"),
        nullptr, reload);
}
} // namespace
void clearSessions() {
  ++revision;
  sessions.clear();
  showRows();
}
void refresh() {
  if (providers::local()) {
    ++revision;
    sessions.clear();
    try {
      sessions = hermes::sessions();
      status(to_string(sessions.size()) + " local "+providers::name()+" sessions");
    } catch (const exception &e) {
      status(e.what());
    }
    showRows();
    return;
  }
  if (!sessions.empty() && str(sessions.front(), "provider") != "codex") {
    sessions.clear();
    showRows();
  }
  buffer.clear();
  status("Loading sessions…");
  unsigned gen = ++revision;
  pins = nullptr;
  recentDone = false;
  page(gen, 0);
  get(base + "pinned", [gen](J response) {
    if (gen == revision) {
      pins = move(response);
      publish();
    }
  });
}
void sessionMenu(GtkListBoxRow *row, GdkEvent *event) {
  if (!row)
    return;
  auto r = item(row);
  auto m = gtk_menu_new();
  if (providers::local()) {
    auto id = str(r, "sessionId");
    menuEntry(m, string("Resume in ")+providers::name(), [id] { openLocal(id); });
    menuEntry(m, string("Copy ")+providers::name()+" session ID", [id] { copyText(id); });
    popup(m, event, GTK_WIDGET(row));
    return;
  }
  auto head = gtk_menu_item_new();
  auto b = box(true, 2);
  auto t = label(titleOf(r));
  gtk_label_set_max_width_chars(GTK_LABEL(t), 34);
  gtk_label_set_ellipsize(GTK_LABEL(t), PANGO_ELLIPSIZE_END);
  pack(b, t);
  auto sub = label("Codex session");
  styleClass(sub, "dim-label");
  pack(b, sub);
  gtk_container_add(GTK_CONTAINER(head), b);
  gtk_widget_set_sensitive(head, false);
  gtk_menu_shell_append(GTK_MENU_SHELL(m), head);
  divider(m);
  auto add = [&](string title, string op) {
    menuEntry(m, title, [r, op] { command(r, op); });
  };
  add(r.value("pinned", false) ? "Unpin" : "Pin to top", "pin");
  add("Rename session", "Rename");
  add("Copy Codex session ID", "copy");
  add("Fork session\nContinue from a copy, leaving this one untouched.",
      "fork");
  divider(m);
  add("Archive session", "Archive");
  add("Delete session", "Delete");
  popup(m, event, GTK_WIDGET(row));
}
void viewSession(const string &id) {
  if (!unread::viewing(config, id))
    return;
  savePreferences();
  if (id.empty())
    return;
  for (int i = 0;
       auto row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listing), i++);) {
    if (str(item(row), "sessionId") != id)
      continue;
    auto marker =
        static_cast<GtkWidget *>(g_object_get_data(G_OBJECT(row), "unread"));
    if (marker) {
      auto normal = homeDir / "themes" / (themeName + "1.png");
      if (GTK_IS_IMAGE(marker) && fs::exists(normal))
        gtk_image_set_from_file(GTK_IMAGE(marker), normal.c_str());
      else {
        gtk_widget_set_no_show_all(marker, true);
        gtk_widget_hide(marker);
      }
      gtk_widget_set_tooltip_text(marker, nullptr);
      g_object_set_data(G_OBJECT(row), "unread", nullptr);
    }
    break;
  }
}
void showRows() {
  auto kids = gtk_container_get_children(GTK_CONTAINER(listing));
  for (auto it = kids; it; it = it->next)
    gtk_widget_destroy(GTK_WIDGET(it->data));
  g_list_free(kids);
  int idx = 0;
  for (auto &r : sessions) {
    auto row = gtk_list_box_row_new();
    g_object_set_data_full(G_OBJECT(row), "item", new J(r),
                           [](gpointer p) { delete static_cast<J *>(p); });
    auto line = box(false, 4);
    gtk_container_set_border_width(GTK_CONTAINER(line), 7);
    bool marked = !providers::local() &&
        unread::marked(config, str(r, "sessionId"), str(r, "lastActivity"));
    auto image =
        homeDir / "themes" / (themeName + (marked ? "0.png" : "1.png"));
    if (marked || fs::exists(image)) {
      auto icon = fs::exists(image) ? gtk_image_new_from_file(image.c_str())
                                    : label("●");
      if (marked) {
        gtk_widget_set_tooltip_text(icon, "Unread activity");
        g_object_set_data(G_OBJECT(row), "unread", icon);
      }
      pack(line, icon);
    }
    if (themeName == "Blade" || themeName == "Acid Burn") {
      auto num = label((idx < 9 ? "0" : string()) + to_string(idx + 1));
      styleClass(num, "dim-label");
      if (themeName == "Acid Burn") {
        styleClass(num, "index");
        gtk_widget_set_valign(num, GTK_ALIGN_START);
      }
      pack(line, num);
    }
    ++idx;
    if (r.value("pinned", false))
      pack(line, gtk_image_new_from_icon_name("starred-symbolic",
                                              GTK_ICON_SIZE_MENU));
    auto b = box(true, 2);
    auto title = label(titleOf(r)), sub = label(str(r, "projectDisplayName"));
    styleClass(sub, "dim-label");
    for (auto l : {title, sub}) {
      gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
      pack(b, l);
    }
    pack(line, b, true);
    gtk_container_add(GTK_CONTAINER(row), line);
    gtk_container_add(GTK_CONTAINER(listing), row);
  }
  gtk_widget_show_all(listing);
}
void bindSessions() {
  gtk_list_box_set_filter_func(
      GTK_LIST_BOX(listing),
      [](GtkListBoxRow *r, gpointer) -> gboolean {
        auto &j = item(r);
        return lower(titleOf(j) + " " + str(j, "projectDisplayName"))
                   .find(lower(text(searchBox))) != string::npos;
      },
      nullptr, nullptr);
  action(searchBox, "search-changed",
         [] { gtk_list_box_invalidate_filter(GTK_LIST_BOX(listing)); });
  g_signal_connect(listing, "row-activated",
                   G_CALLBACK(+[](GtkListBox *, GtkListBoxRow *r, gpointer) {
                     auto id = str(item(r), "sessionId");
                     if (str(item(r), "provider") != providers::key())
                       return;
                     if (providers::local())
                       openLocal(id);
                     else
                       openId(id);
                   }),
                   nullptr);
  g_signal_connect(
      listing, "button-press-event",
      G_CALLBACK(+[](GtkListBox *b, GdkEventButton *e, gpointer) -> gboolean {
        if (e->button != 3)
          return false;
        sessionMenu(gtk_list_box_get_row_at_y(b, int(e->y)), (GdkEvent *)e);
        return true;
      }),
      nullptr);
  g_signal_connect(listing, "popup-menu",
                   G_CALLBACK(+[](GtkListBox *b, gpointer) -> gboolean {
                     sessionMenu(gtk_list_box_get_selected_row(b), nullptr);
                     return true;
                   }),
                   nullptr);
}
