# What the Linux app is built with and tested in: docker build -t vopenkey-linux-test Sources/OpenKey/linux/tests
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends g++ make cmake pkg-config file dpkg-dev lintian \
 libgtk-3-dev libibus-1.0-dev libayatana-appindicator3-dev libcurl4-openssl-dev libsecret-1-dev libatspi2.0-dev \
 ibus ibus-gtk3 ibus-gtk4 ibus-gtk im-config dbus dbus-x11 gnome-keyring libsecret-tools \
 xvfb xdotool openbox xfce4-panel xterm xclip scrot wmctrl x11-utils x11-xkb-utils x11-xserver-utils \
 mousepad featherpad gnome-terminal python3 python3-gi gir1.2-gtk-3.0 gir1.2-ibus-1.0 gir1.2-atspi-2.0 at-spi2-core \
 fonts-dejavu fonts-noto-core adwaita-icon-theme papirus-icon-theme speech-dispatcher speech-dispatcher-espeak-ng espeak-ng \
 locales curl ca-certificates procps psmisc strace gdb valgrind desktop-file-utils libnss3 zstd libasound2t64 libgbm1 fonts-liberation xdg-utils \
 && locale-gen en_US.UTF-8 vi_VN.UTF-8
RUN useradd -m -u 1001 tester
