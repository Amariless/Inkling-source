#!/usr/bin/env bash
# What building the AppImage needs on a bare Ubuntu 22.04 (the CI builds
# inside that image: its older glibc lets the AppImage run on practically any
# distribution from the last years). Also installs gh, to attach the builds.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq git python3 python3-pip python-is-python3 curl ca-certificates ninja-build g++ \
    pkg-config make unzip file zsync libhunspell-dev libgl-dev libegl-dev libegl1 libxkbcommon-dev \
    libxkbcommon-x11-0 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 \
    libxcb-shape0 libxcb-randr0 libxcb-xfixes0 libxcb-sync1 libxcb-xkb1 libxcb-shm0 libxcb-xinput0 \
    libxcb-glx0 libx11-xcb1 libwayland-client0 libwayland-cursor0 libwayland-egl1 libglib2.0-0 \
    libfreetype6 libfontconfig1 libdbus-1-3 libssl3 libcups2 fonts-dejavu-core >/dev/null
# Qt 6.12 needs CMake 3.25 or newer; the distribution has 3.22.
python3 -m pip install --quiet --upgrade pip setuptools wheel
python3 -m pip install --quiet "cmake~=3.31"
curl -fsSL https://cli.github.com/packages/githubcli-archive-keyring.gpg -o /usr/share/keyrings/githubcli-archive-keyring.gpg
echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/githubcli-archive-keyring.gpg] https://cli.github.com/packages stable main" \
    > /etc/apt/sources.list.d/github-cli.list
apt-get update -qq && apt-get install -y -qq gh >/dev/null
