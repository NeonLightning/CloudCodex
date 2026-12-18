FROM debian:trixie-slim
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    cmake g++ pkg-config libgtk-3-dev libvte-2.91-dev libsoup-3.0-dev \
    libfontconfig-dev libsodium-dev nlohmann-json3-dev glib-networking \
    librsvg2-common squashfs-tools desktop-file-utils && rm -rf /var/lib/apt/lists/*
RUN apt-get update && apt-get install -y --no-install-recommends make && rm -rf /var/lib/apt/lists/*
RUN apt-get update && apt-get install -y --no-install-recommends wl-clipboard xclip && rm -rf /var/lib/apt/lists/*
