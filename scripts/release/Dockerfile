# The build image for the Linux release (scripts/release-linux.sh): Ubuntu 24.04, so the program needs glibc 2.38,
# with clang 18 and CMake from pip. glslang is fetched and linked in by the SDK (XBE_GLSLANG_STATIC).
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      clang-18 lld-18 ninja-build git ca-certificates python3 python3-pip pkg-config \
      libvulkan-dev zlib1g-dev \
      libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev \
      libwayland-dev libxkbcommon-dev wayland-protocols libegl1-mesa-dev libgl-dev libdrm-dev libgbm-dev \
      libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev libibus-1.0-dev \
    && rm -rf /var/lib/apt/lists/* \
    && pip3 install --break-system-packages cmake==3.31.6 \
    && ln -s /usr/bin/clang-18 /usr/local/bin/clang && ln -s /usr/bin/clang++-18 /usr/local/bin/clang++
