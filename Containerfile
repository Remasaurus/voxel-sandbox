# GENERATED USING AI

FROM docker.io/library/ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

# Rootless with a single UID: no apt sandbox user, no fsync
RUN echo 'APT::Sandbox::User "root";' > /etc/apt/apt.conf.d/99sandbox && \
    echo 'force-unsafe-io' > /etc/dpkg/dpkg.cfg.d/unsafe-io

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl git cmake make ninja-build pkg-config

# Add the toolchain PPA manually (key fingerprint C8EC952E2A0E1FBDC5090F6A2C277A0A352154E5)
RUN mkdir -p /etc/apt/keyrings && \
    curl -fsSL "https://keyserver.ubuntu.com/pks/lookup?op=get&search=0xC8EC952E2A0E1FBDC5090F6A2C277A0A352154E5" \
        -o /etc/apt/keyrings/ubuntu-toolchain-r.asc && \
    echo "deb [signed-by=/etc/apt/keyrings/ubuntu-toolchain-r.asc] https://ppa.launchpadcontent.net/ubuntu-toolchain-r/test/ubuntu noble main" \
        > /etc/apt/sources.list.d/ubuntu-toolchain-r.list

RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc-16 g++-16 \
        libgl-dev libglx-dev libglvnd-dev libegl-dev \
        libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev \
        libx11-dev libxcursor-dev libxrandr-dev libxi-dev libxinerama-dev libxext-dev && \
    update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-16 100 && \
    update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-16 100 && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
CMD ["bash"]

