#pragma once
#include "../image_upload.hpp"

// Preserve an existing PNG, including its alpha channel. Windows can also
// synthesize CF_BITMAP for DIB screenshots from the Snipping Tool.
inline string clipboardPng(UINT format) {
  check(OpenClipboard(mainWin), "Clipboard busy. Try again.");
  struct Close { ~Close() { CloseClipboard(); } } close;
  if (auto png = GetClipboardData(format)) {
    auto size = GlobalSize(png);
    if (size > cloudcli::maxImage) throw runtime_error("Clipboard PNG exceeds 10 MiB.");
    if (auto data = static_cast<const char *>(GlobalLock(png))) {
      string bytes(data, size);
      GlobalUnlock(png);
      if (bytes.starts_with("\x89PNG\r\n\x1a\n")) return bytes;
    }
  }
  auto handle = static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
  check(handle, "Clipboard image unavailable.");
  Gdiplus::Bitmap bitmap(handle, nullptr);
  IStream *raw = nullptr;
  check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &raw)), "Cannot create image stream.");
  auto release = [](IStream *stream) { stream->Release(); };
  unique_ptr<IStream, decltype(release)> stream(raw, release);
  const CLSID encoder{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
  check(bitmap.Save(raw, &encoder, nullptr) == Gdiplus::Ok, "Cannot encode clipboard image.");
  STATSTG info{};
  check(SUCCEEDED(raw->Stat(&info, STATFLAG_NONAME)), "Cannot read image size.");
  check(info.cbSize.QuadPart <= cloudcli::maxImage, "Clipboard PNG exceeds 10 MiB.");
  string bytes(info.cbSize.LowPart, '\0');
  ULONG n = 0;
  check(SUCCEEDED(raw->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(raw->Read(bytes.data(), info.cbSize.LowPart, &n)) && n == bytes.size(),
        "Cannot read clipboard image.");
  return bytes;
}

inline void pasteClipboard() {
  try {
    static const UINT png = RegisterClipboardFormatW(L"PNG");
    bool image = IsClipboardFormatAvailable(png) || IsClipboardFormatAvailable(CF_BITMAP);
    if (!image || (providers::local() ? localSetup[providers::current] : !paged)) {
      paste(utf(clipboard()));
      return;
    }
    if (providers::local()) {
      input("\x16");
      return;
    }
    if (!active) return status("Connect to Codex first.");
    auto bytes = clipboardPng(png);
    auto url = field(config, "url"), token = field(config, "auth_token");
    auto current = [session = active, login = account, generation = pasteGeneration] {
      return session == active && login == account && generation == pasteGeneration;
    };
    status("Uploading image to CloudCLI…");
    thread([current, url, token, bytes = move(bytes)] {
      string path;
      try {
        cloudcli::ImageUpload image(bytes);
        auto response = Request(url + image.endpoint, token, "POST", move(image.body),
                                false, false, image.contentType).read();
        path = image.path(response);
      } catch (...) {
        post([current] {
          if (current()) status("Image upload failed. Check CloudCLI and your connection.");
        });
        return;
      }
      post([current, path] {
        if (!current()) return;
        paste(path);
        status("Image uploaded · press Enter when ready");
      });
    }).detach();
  } catch (const exception &e) {
    status(e.what());
  }
}
