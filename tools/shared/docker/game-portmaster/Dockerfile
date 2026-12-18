# TRX building toolchain for PortMaster: Linux handhelds on 64-bit ARM, which
# draw with OpenGL ES.
#
# The image runs on x86-64 and cross-compiles for aarch64, so building needs no
# emulation. Like the Linux image, each stage builds an external dependency
# and the last one gathers what they built. FFmpeg, Lua, PCRE2 and the rest are
# linked in statically; SDL2 and OpenGL ES come from the device, whose builds
# know its display and controllers, so the image only carries what links
# against them.

# The cross compiler: GCC 14 on a sysroot of Debian 10's glibc 2.28, so the
# game runs on older PortMaster systems as well as current ones. See
# cross-toolchain.sh.
FROM ubuntu:24.04 AS toolchain
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        wget \
        xz-utils \
        make \
        gcc \
        g++ \
        libc6-dev \
        libgmp-dev \
        libmpfr-dev \
        libmpc-dev \
        binutils-aarch64-linux-gnu \
        libgles-dev
COPY tools/shared/docker/game-portmaster/cross-toolchain.sh /cross-toolchain.sh
RUN /cross-toolchain.sh



FROM ubuntu:24.04 AS base

ENV DEBIAN_FRONTEND=noninteractive
ENV TZ=Europe/Warsaw

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        git \
        make \
        autoconf \
        automake \
        libtool \
        pkg-config \
        python3 \
        python3-pip \
        wget \
        binutils-aarch64-linux-gnu \
        gcc \
        libc6-dev \
        libgmp10 \
        libmpfr6 \
        libmpc3 \
    && python3 -m pip install --break-system-packages \
        meson \
        ninja

COPY --from=toolchain /opt/cross/ /opt/cross/
ENV PATH=/opt/cross/bin:$PATH
ENV CROSS=aarch64-linux-gnu
ENV CC=aarch64-linux-gnu-gcc
ENV CXX=aarch64-linux-gnu-g++
ENV AR=aarch64-linux-gnu-ar
ENV RANLIB=aarch64-linux-gnu-ranlib
ENV STRIP=aarch64-linux-gnu-strip
COPY tools/shared/docker/game-portmaster/meson_linux_aarch64.txt /cross/meson_linux_aarch64.txt



# pcre2
FROM base AS pcre2
RUN git clone --depth 1 --branch pcre2-10.45 https://github.com/PCRE2Project/pcre2
RUN cd pcre2 \
    && autoreconf -fi \
    && ./configure \
        --host=$CROSS \
        --prefix=/ext/ \
        --disable-shared \
        --enable-static \
    && make -j 4 \
    && make install



# libbacktrace
FROM base AS backtrace
RUN git clone https://github.com/LostArtefacts/libbacktrace/
RUN cd libbacktrace \
    && autoreconf -fi \
    && ./configure \
        --host=$CROSS \
        --prefix=/ext/ \
    && make -j 4 \
    && make install



# librubberband
FROM base AS rubberband
RUN git clone https://github.com/breakfastquay/rubberband --branch v4.0.0
RUN cd rubberband \
    && meson setup build \
        --cross-file /cross/meson_linux_aarch64.txt \
        --prefix=/ext/ \
        --libdir=lib \
        --default-library=static \
        -Dfft=builtin \
        -Dresampler=builtin \
        -Djni=disabled \
        -Dladspa=disabled \
        -Dlv2=disabled \
        -Dvamp=disabled \
        -Dcmdline=disabled \
        -Dtests=disabled \
    && ninja -C build \
    && ninja -C build install
# the generated file names neither the C++ runtime nor libm, which whoever
# links the static library has to be told about
RUN sed -i '/^Libs.private:/d' /ext/lib/pkgconfig/rubberband.pc \
    && echo 'Libs.private: -lstdc++ -lm' >> /ext/lib/pkgconfig/rubberband.pc



# zlib, linked in like the rest rather than taken from the device
FROM base AS zlib
RUN wget https://zlib.net/fossils/zlib-1.3.1.tar.gz \
    && tar xzf zlib-1.3.1.tar.gz \
    && cd zlib-1.3.1 \
    && CHOST=$CROSS ./configure --prefix=/ext/ --static \
    && make -j 4 \
    && make install



# libav
FROM base AS libav
COPY --from=rubberband /ext/ /ext/
COPY --from=zlib /ext/ /ext/
ENV PKG_CONFIG_LIBDIR=/ext/lib/pkgconfig/
RUN git clone --filter=blob:none https://github.com/FFmpeg/FFmpeg
RUN cd FFmpeg && git checkout 066432ebcf
COPY ./tools/ffmpeg_flags.txt /tmp/ffmpeg_flags.txt
RUN cd FFmpeg \
    && ./configure \
        --enable-cross-compile \
        --cross-prefix=$CROSS- \
        --cc=$CC \
        --cxx=$CXX \
        --arch=aarch64 \
        --target-os=linux \
        --pkg-config=pkg-config \
        --prefix=/ext/ \
        --enable-static \
        --disable-shared \
        --pkg-config-flags=--static \
        --extra-cflags=-I/ext/include \
        --extra-ldflags=-L/ext/lib \
        --extra-libs=-lpthread \
        $(cat /tmp/ffmpeg_flags.txt) \
    && make -j 4 \
    && make install



# SDL, only to link against: the game loads the device's own at runtime, so
# this matches the 2.28 that firmwares ship rather than offering any features.
FROM base AS sdl
RUN git clone --depth 1 --branch release-2.28.5 https://github.com/libsdl-org/SDL
RUN cd SDL \
    && mkdir sdl_build \
    && cd sdl_build \
    && ../configure \
        --host=$CROSS \
        --prefix=/ext/ \
        --enable-shared \
        --disable-static \
    && make -j 4 \
    && make install



## Lua
FROM base AS lua
RUN wget https://www.lua.org/ftp/lua-5.4.8.tar.gz \
    && tar xzf lua-5.4.8.tar.gz \
    && cd lua-5.4.8 \
    && make linux CC="$CC -std=gnu99" AR="$AR rcu" RANLIB="$RANLIB" \
    && make INSTALL_TOP=/ext install

# Provide pkg-config file for Lua
RUN mkdir -p /ext/lib/pkgconfig
COPY tools/shared/docker/lua.pc /ext/lib/pkgconfig/lua.pc
# Lua loads C modules with dlopen, which glibc 2.28 keeps in libdl.
RUN sed -i 's/^Libs: .*/& -ldl/' /ext/lib/pkgconfig/lua.pc





# TRX
FROM base

# set the build dir - actual files are mounted with a Docker volume
RUN mkdir /app
WORKDIR /app

# uthash is headers only; they go in the sysroot, where the cross compiler
# looks. (OpenGL ES to link against is in the sysroot already.)
RUN apt-get install -y --no-install-recommends \
        uthash-dev \
        ccache \
    && cp /usr/include/ut*.h /opt/cross/sysroot/usr/include/ \
    && python3 -m pip install --break-system-packages \
        pyjson5

## manually built dependencies
COPY --from=lua /ext/ /ext/
COPY --from=libav /ext/ /ext/
COPY --from=backtrace /ext/ /ext/
COPY --from=pcre2 /ext/ /ext/
COPY --from=sdl /ext/ /ext/

ENV PKG_CONFIG_PATH=/ext/lib/pkgconfig/
ENV PYTHONPATH=/app/tools/
ENV CCACHE_BASEDIR=/app/
ENV CCACHE_COMPILERCHECK=content
ENV CCACHE_DIR=/app/.cache/ccache/portmaster
ENTRYPOINT ["/app/tools/shared/docker/game-portmaster/entrypoint.sh"]
