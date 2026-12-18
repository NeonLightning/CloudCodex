#include "client.hpp"
#include "updates.hpp"
#include <fontconfig/fontconfig.h>

bool login() {
  auto d = gtk_dialog_new_with_buttons(
      "CloudCodex — CloudCLI sign in", win ? GTK_WINDOW(win) : nullptr,
      GTK_DIALOG_MODAL, "Cancel", GTK_RESPONSE_CANCEL, "Sign in",
      GTK_RESPONSE_OK, nullptr);
  gtk_container_set_border_width(GTK_CONTAINER(d), 20);
  decorate(d);
  auto b = gtk_dialog_get_content_area(GTK_DIALOG(d));
  gtk_box_set_spacing(GTK_BOX(b), 8);
  auto brand = label("");
  gtk_label_set_markup(
      GTK_LABEL(brand),
      "<span size='x-large' weight='bold'>&gt; CLOUDCODEX_</span>");
  pack(b, brand);
  auto field = [&](string name, string key) {
    pack(b, label(name));
    auto e = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(e), 40);
    if (!key.empty())
      gtk_entry_set_text(GTK_ENTRY(e), str(config, key.c_str()).c_str());
    gtk_entry_set_activates_default(GTK_ENTRY(e), true);
    pack(b, e);
    return e;
  };
  auto url = field("CloudCLI server URL", "url"),
       user = field("Username", "username"), pw = field("Password", ""),
       project = field("Project path on the server", "project");
  gtk_entry_set_visibility(GTK_ENTRY(pw), false);
  gtk_entry_set_input_purpose(GTK_ENTRY(pw), GTK_INPUT_PURPOSE_PASSWORD);
  auto err = label("");
  gtk_label_set_max_width_chars(GTK_LABEL(err), 44);
  gtk_label_set_line_wrap(GTK_LABEL(err), true);
  pack(b, err);
  gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
  gtk_widget_show_all(d);
  gtk_widget_grab_focus(text(url).empty()    ? url
                        : text(user).empty() ? user
                                             : pw);
  bool ok = false;
  while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
    try {
      auto address = text(url);
      while (!address.empty() && address.back() == '/')
        address.pop_back();
      g_autoptr(GUri) uri =
          g_uri_parse(address.c_str(), G_URI_FLAGS_NONE, nullptr);
      if (!uri || !g_uri_get_host(uri) || g_uri_get_userinfo(uri) ||
          g_uri_get_query(uri) || g_uri_get_fragment(uri) ||
          !(address.starts_with("https://") || address.starts_with("http://")))
        throw runtime_error("Enter a valid http:// or https:// address.");
      if (text(user).empty() || text(pw).empty() ||
          !text(project).starts_with("/"))
        throw runtime_error("Enter credentials and an absolute project path.");
      if (address.starts_with("http://") &&
          string(g_uri_get_host(uri)) != "localhost" &&
          string(g_uri_get_host(uri)) != "127.0.0.1") {
        auto warn = gtk_message_dialog_new(
            GTK_WINDOW(d), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
            GTK_BUTTONS_YES_NO,
            "HTTP sends credentials unencrypted. Continue?");
        int answer = gtk_dialog_run(GTK_DIALOG(warn));
        gtk_widget_destroy(warn);
        if (answer != GTK_RESPONSE_YES)
          continue;
      }
      g_autoptr(SoupMessage) msg =
          request("POST", address + "/api/auth/login",
                  {{"username", text(user)}, {"password", text(pw)}}, false);
      gtk_entry_set_text(GTK_ENTRY(pw), "");
      gtk_label_set_text(GTK_LABEL(err), "Signing in…");
      for (auto field : {url, user, pw, project})
        gtk_widget_set_sensitive(field, false);
      gtk_dialog_set_response_sensitive(GTK_DIALOG(d), GTK_RESPONSE_OK, false);
      g_autoptr(GCancellable) cancel = g_cancellable_new();
      struct Result {
        GtkWidget *dialog;
        GBytes *bytes = nullptr;
        GError *error = nullptr;
        bool done = false;
      };
      Result result{d};
      soup_session_send_and_read_async(
          http, msg, 0, cancel,
          [](GObject *source, GAsyncResult *res, gpointer data) {
            auto &result = *static_cast<Result *>(data);
            result.bytes = soup_session_send_and_read_finish(
                SOUP_SESSION(source), res, &result.error);
            result.done = true;
            if (result.dialog)
              gtk_dialog_response(GTK_DIALOG(result.dialog),
                                  GTK_RESPONSE_APPLY);
          },
          &result);
      int response = gtk_dialog_run(GTK_DIALOG(d));
      result.dialog = nullptr;
      if (response != GTK_RESPONSE_APPLY) {
        g_cancellable_cancel(cancel);
        while (!result.done)
          g_main_context_iteration(nullptr, true);
        if (result.bytes)
          g_bytes_unref(result.bytes);
        g_clear_error(&result.error);
        break;
      }
      for (auto field : {url, user, pw, project})
        gtk_widget_set_sensitive(field, true);
      gtk_dialog_set_response_sensitive(GTK_DIALOG(d), GTK_RESPONSE_OK, true);
      g_autoptr(GBytes) bytes = result.bytes;
      auto r = decode(msg, bytes, result.error);
      if (str(r, "token").empty())
        throw runtime_error("No login token received.");
      auto old = config;
      config = {{"url", address},
                {"username", text(user)},
                {"project", text(project)},
                {"theme", str(old, "theme", "terminal 80")},
                {"auth_token", r["token"]}};
      config["show_sessions"] = old.value("show_sessions", true);
      if (old.contains(updates::preference))
        config[updates::preference] = old[updates::preference];
      if (old.contains("font"))
        config["font"] = old["font"];
      try {
        save();
      } catch (...) {
        config = old;
        throw;
      }
      ++account;
      ok = true;
      break;
    } catch (const exception &e) {
      gtk_label_set_text(GTK_LABEL(err), e.what());
      gtk_entry_set_text(GTK_ENTRY(pw), "");
      gtk_widget_grab_focus(pw);
    }
  }
  gtk_widget_destroy(d);
  return ok;
}

int main(int argc, char **argv) {
  try {
    umask(0077);
    if (argc == 5 && string(argv[1]) == "--shell") {
      sigset_t signals;
      sigemptyset(&signals);
      sigaddset(&signals, SIGWINCH);
      pthread_sigmask(SIG_BLOCK, &signals, nullptr);
    }
    homeDir = fs::canonical("/proc/self/exe").parent_path();
    if (auto root = getenv("CLOUDCODEX_APPDIR"))
      homeDir = root;
    else if (!fs::exists(homeDir / "themes") &&
             fs::exists(homeDir.parent_path() / "themes"))
      homeDir = homeDir.parent_path();
    configFile = homeDir / "config.json";
#ifdef CLOUDCODEX_APPIMAGE
    // The mounted AppImage only holds read-only program and theme files.
    configFile = fs::path(g_get_user_config_dir()) / "cloudcodex/config.json";
    fs::create_directories(configFile.parent_path());
#endif
    config = J::parse(ifstream(configFile), nullptr, false);
    if (!config.is_object())
      config = J::object();
    unlockConfig();
    http = soup_session_new();
    soup_session_set_timeout(http, 20);
    soup_session_set_user_agent(http, "Mozilla/5.0 (X11; Linux x86_64; "
                                      "rv:145.0) Gecko/20100101 Firefox/145.0");
    if (argc == 5 && string(argv[1]) == "--shell")
      return shell(argc, argv);
    auto fonts = homeDir / "themes/fonts";
    if (fs::exists(fonts))
      FcConfigAppFontAddDir(nullptr, (const FcChar8 *)fonts.c_str());
    gtk_init(&argc, &argv);
    bool signin = str(config, "auth_token").empty() ||
                  str(config, "url").empty() || str(config, "project").empty();
    for (int i = 1; i < argc; i++) {
      string arg = argv[i];
      if (arg == "--login")
        signin = true;
      else if (arg == "--project" && i + 1 < argc)
        config["project"] = argv[++i];
      else {
        cout << "cloudcodex [--login] [--project PATH]" << endl;
        return 0;
      }
    }
    if (!signin) {
      try {
        auto token = str(config, "auth_token");
        auto pos = token.find('.');
        auto part = token.substr(pos + 1, token.find('.', pos + 1) - pos - 1);
        replace(part.begin(), part.end(), '-', '+');
        replace(part.begin(), part.end(), '_', '/');
        while (part.size() % 4)
          part += '=';
        gsize len;
        g_autofree auto bytes = g_base64_decode(part.c_str(), &len);
        auto jwt = J::parse(bytes, bytes + len, nullptr, false);
        if (!jwt.is_object() || jwt.value("exp", 0LL) < time(nullptr) + 86400) {
          auto r = syncRequest("POST", str(config, "url") + "/api/auth/refresh",
                               J::object(), true);
          if (str(r, "token").empty())
            throw runtime_error("Sign in again");
          config["auth_token"] = r["token"];
          save();
        }
      } catch (const exception &) {
        signin = true;
      }
    }
    if (signin && !login())
      return 0;
    if (!signin && argc > 1)
      save();
    return desktop();
  } catch (const exception &e) {
    fail(e.what());
    return 1;
  }
}
