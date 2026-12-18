#pragma once
#include "image_upload.hpp"
#include "ui.hpp"

namespace clipboard {
inline unsigned generation = 0;

struct Target {
  unsigned session = generation, login = account;
  bool current() const {
    return session == generation && login == account && termWidget &&
           !g_object_get_data(G_OBJECT(termWidget), "exited");
  }
};

struct Upload {
  Target target;
  string file;
  string url = str(config, "url"), token = str(config, "auth_token");
};

inline void encodeAndSend(GTask *task, gpointer source, gpointer data, GCancellable *) {
  auto &upload = *static_cast<Upload *>(data);
  try {
    g_autoptr(GdkPixbuf) loaded = nullptr;
    if (!upload.file.empty()) {
      int width = 0, height = 0;
      auto path = upload.file.c_str();
      if (!g_file_test(path, G_FILE_TEST_IS_REGULAR) ||
          !gdk_pixbuf_get_file_info(path, &width, &height) || width <= 0 || height <= 0 ||
          static_cast<int64_t>(width) * height > 40000000)
        throw runtime_error("Cannot paste this image. Use a local PNG or JPEG up to 40 MP.");
      loaded = gdk_pixbuf_new_from_file(path, nullptr);
      if (!loaded) throw runtime_error("Could not open the copied image.");
      source = loaded;
    }
    g_autofree gchar *png = nullptr;
    gsize n = 0;
    if (!gdk_pixbuf_save_to_buffer(GDK_PIXBUF(source), &png, &n, "png", nullptr,
                                   "compression", "3", nullptr))
      throw runtime_error("Cannot encode clipboard image.");
    cloudcli::ImageUpload image(string(png, n));
    g_autoptr(SoupSession) session = soup_session_new();
    soup_session_set_timeout(session, 45);
    g_autoptr(SoupMessage) msg = soup_message_new("POST", (upload.url + image.endpoint).c_str());
    if (!msg) throw runtime_error("Invalid CloudCLI URL.");
    soup_message_set_flags(msg, SOUP_MESSAGE_NO_REDIRECT);
    soup_message_headers_replace(soup_message_get_request_headers(msg), "Authorization",
                                 ("Bearer " + upload.token).c_str());
    g_autoptr(GBytes) bytes = g_bytes_new_static(image.body.data(), image.body.size());
    soup_message_set_request_body_from_bytes(msg, image.contentType.c_str(), bytes);
    g_autoptr(GBytes) response = soup_session_send_and_read(session, msg, nullptr, nullptr);
    if (!response || !SOUP_STATUS_IS_SUCCESSFUL(soup_message_get_status(msg)))
      throw runtime_error("Image upload failed. Check CloudCLI and your connection.");
    auto path = image.path(decode(msg, response, nullptr));
    g_task_return_pointer(task, g_strdup(path.c_str()), g_free);
  } catch (const runtime_error &e) {
    g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "%s", e.what());
  } catch (...) {
    g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "Invalid CloudCLI upload response.");
  }
}

inline void uploadImage(Target target, GdkPixbuf *image, string file = {}) {
  status("Uploading image to CloudCLI…");
  g_autoptr(GTask) task = g_task_new(image, nullptr,
      [](GObject *, GAsyncResult *res, gpointer) {
        auto task = G_TASK(res);
        auto &upload = *static_cast<Upload *>(g_task_get_task_data(task));
        if (!upload.target.current()) return;
        g_autoptr(GError) error = nullptr;
        g_autofree auto path = static_cast<char *>(g_task_propagate_pointer(task, &error));
        if (error) return status(error->message);
        vte_terminal_paste_text(terminal, path);
        status("Image uploaded · press Enter when ready");
      }, nullptr);
  g_task_set_task_data(task, new Upload{target, std::move(file)}, [](gpointer p) { delete static_cast<Upload *>(p); });
  g_task_run_in_thread(task, encodeAndSend);
}

// Dolphin and other file managers offer copied files as text/uri-list.
inline void pasteFile(GtkClipboard *, gchar **uris, gpointer data) {
  unique_ptr<Target> target(static_cast<Target *>(data));
  if (!target->current()) return;
  if (!uris || !uris[0]) return vte_terminal_paste_clipboard(terminal);
  if (uris[1]) return status("Copy one image at a time.");
  g_autofree gchar *host = nullptr;
  g_autofree gchar *file = g_filename_from_uri(uris[0], &host, nullptr);
  if (!file || (host && *host && g_ascii_strcasecmp(host, "localhost")) ||
      !g_utf8_validate(file, -1, nullptr) || strpbrk(file, "\r\n\033"))
    return status("Paste a local image file.");
  auto ext = lower(fs::path(file).extension().string());
  if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") {
    vte_terminal_paste_clipboard(terminal);
    return;
  }
  if (providers::local()) return vte_terminal_paste_text(terminal, file);
  uploadImage(*target, nullptr, file);
}

inline void paste() {
  auto clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
  if (!g_object_get_data(G_OBJECT(termWidget), "image-paste")) {
    vte_terminal_paste_clipboard(terminal);
    return;
  }
  gtk_clipboard_request_image(clip, [](GtkClipboard *clip, GdkPixbuf *image, gpointer data) {
    unique_ptr<Target> target(static_cast<Target *>(data));
    if (!target->current()) return;
    if (!image) {
      gtk_clipboard_request_uris(clip, pasteFile, target.release());
      return;
    }
    if (providers::local()) {
      vte_terminal_feed_child(terminal, "\x16", 1);
      return;
    }
    uploadImage(*target, image);
  }, new Target);
}
} // namespace clipboard
