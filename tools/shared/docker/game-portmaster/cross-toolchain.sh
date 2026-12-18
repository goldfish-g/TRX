#!/bin/sh
# Builds a cross compiler for 64-bit ARM Linux whose programs run on glibc
# 2.28 and later, so the game runs on ArkOS and other older PortMaster systems
# as well as current ones.
#
# Ubuntu's cross compiler cannot do this: built against new headers, even old
# code asks for the newest glibc symbols (sscanf, strtol, stat and fmod become
# 2.33 and 2.38 ones), and GCC's C++ library, which FFmpeg's time stretching
# links in, was itself built against glibc 2.39. So this builds GCC 14 afresh
# on a sysroot of Debian 10's packages: glibc 2.28, its kernel headers, and
# libglvnd's OpenGL ES to link against (the device brings its own driver).
#
# Installs to /opt/cross: bin/aarch64-linux-gnu-gcc and the rest, with the
# sysroot in /opt/cross/sysroot. Ubuntu's binutils do the assembling and
# linking.
set -eu

GCC=14.4.0
GCC_SHA256=752b6f567beac83159c77a7680b1316bdd784738bff9a9d070112c09da90f6d9
ARCHIVE=http://archive.debian.org/debian/pool/main
# Name, path in the archive, and SHA-256 from Debian 10's Packages index.
PACKAGES="
libc6 g/glibc/libc6_2.28-10+deb10u1_arm64.deb 09f5e92b1527cdc06b757499bb4d97ddf1b064fc3d163f978e5de18b131cd330
libc6-dev g/glibc/libc6-dev_2.28-10+deb10u1_arm64.deb 04097716018288cef8b82339faa1a9847838b89f39574b5b169f4657da8bf269
linux-libc-dev l/linux/linux-libc-dev_4.19.249-2_arm64.deb e9a92d71d62655f673433c345a03fecaa4292f93c6572b28fd3d16dcfd1cc7f6
libgles2 libg/libglvnd/libgles2_1.1.0-1_arm64.deb b97d9afedf79d0cd39b11ab216c0f1a19475df0514e87846da3a07f731819229
libglvnd0 libg/libglvnd/libglvnd0_1.1.0-1_arm64.deb 13d2616b670c03bf0868e35903c53d805af0db236d55b81d7d3f026b85219076
"

TARGET=aarch64-linux-gnu
PREFIX=/opt/cross
SYSROOT=$PREFIX/sysroot
WORK=$(mktemp -d)
mkdir -p "$SYSROOT"

# The sysroot
echo "$PACKAGES" | while read -r name path sum; do
    [ -n "$name" ] || continue
    wget -q -O "$WORK/$name.deb" "$ARCHIVE/$path"
    echo "$sum  $WORK/$name.deb" | sha256sum -c -
    dpkg-deb -x "$WORK/$name.deb" "$SYSROOT"
done

# Debian's links point at absolute paths, which outside a real root lead out
# of the sysroot; relative ones stay inside it.
find "$SYSROOT" -type l | while read -r link; do
    destination=$(readlink "$link")
    case "$destination" in
        /*) ln -sfn "$(realpath -m --relative-to="$(dirname "$link")" "$SYSROOT$destination")" "$link" ;;
    esac
done

# OpenGL ES: the library to link against, the Khronos headers (the same on
# every architecture, from the image's own libgles-dev) and pkg-config's
# description of the two.
LIBDIR=$SYSROOT/usr/lib/$TARGET
ln -sfn libGLESv2.so.2 "$LIBDIR/libGLESv2.so"
cp -a /usr/include/GLES2 /usr/include/GLES3 /usr/include/KHR "$SYSROOT/usr/include/"
mkdir -p "$LIBDIR/pkgconfig"
printf '%s\n' \
    'Name: glesv2' \
    'Description: OpenGL ES 2 and 3, as libglvnd provides it' \
    'Version: 3.2' \
    'Libs: -lGLESv2' \
    'Cflags:' \
    > "$LIBDIR/pkgconfig/glesv2.pc"

# GCC, for C and C++
cd "$WORK"
wget -q "https://ftp.gnu.org/gnu/gcc/gcc-$GCC/gcc-$GCC.tar.xz"
echo "$GCC_SHA256  gcc-$GCC.tar.xz" | sha256sum -c -
tar xf "gcc-$GCC.tar.xz"
mkdir build
cd build
"../gcc-$GCC/configure" \
    --target=$TARGET \
    --prefix=$PREFIX \
    --with-sysroot=$SYSROOT \
    --with-as=/usr/bin/$TARGET-as \
    --with-ld=/usr/bin/$TARGET-ld \
    --enable-languages=c,c++ \
    --enable-multiarch \
    --disable-multilib \
    --enable-shared \
    --enable-threads=posix \
    --enable-checking=release \
    --disable-nls \
    --disable-libsanitizer \
    --disable-libquadmath \
    --disable-libgomp \
    --disable-libitm \
    --disable-libssp \
    --disable-libvtv
make -j"$(nproc)"
make install-strip

rm -rf "$WORK"
