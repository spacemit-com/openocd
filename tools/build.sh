#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# OpenOCD Build Script
# Usage: ./tools/build.sh [OPTIONS]
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OPENOCD_DIR="$(dirname "${SCRIPT_DIR}")"
BUILD_LINUX_DIR="${OPENOCD_DIR}/build_linux"
BUILD_WIN_DIR="${OPENOCD_DIR}/build_win"
INSTALL_LINUX_DIR="${OPENOCD_DIR}/install_linux"
BUILD_JOBS=$(( $(nproc 2>/dev/null || echo 4) / 2 ))
TAG="`git tag --points-at HEAD`" && [ -n "$TAG" ] || TAG="`git rev-parse --short HEAD`"
BUILD_LINUX=no
BUILD_WINDOWS=no
CLEAN_BUILD=no
PACKAGE=no

usage() {
    cat <<EOF
Usage: $0 [OPTIONS]

Build OpenOCD for Linux and/or Windows platforms.

OPTIONS:
    -l, --linux              Build for Linux
    -w, --windows            Build for Windows (cross-compile with mingw)
    -a, --all                Build for all platforms (Linux + Windows)
    -p, --package            Enable packaging and archive release pipeline"
    -t, --tag TAG            Set build version tag (e.g., v1.0.0)
    -j, --jobs N             Number of parallel jobs (default: ${BUILD_JOBS})
    -c, --clean              Clean build directories before building
    -h, --help               Show this help message

EXAMPLES:
    $0 --linux                            # Build for Linux only
    $0 --windows --package --tag v1.0.0   # Build and package for Windows with tag
    $0 --all --clean                      # Clean and build all platforms
    $0 -l -w -p -t v1.0.0 -j 8            # Build and package both with 8 jobs

EOF
}

build_linux() {
    export PKG_CONFIG_PATH=/lib64/pkgconfig/:$PKG_CONFIG_PATH
    cd $OPENOCD_DIR
    mkdir -p $INSTALL_LINUX_DIR
    mkdir -p $BUILD_LINUX_DIR && cd $BUILD_LINUX_DIR
    ../configure --prefix=$INSTALL_LINUX_DIR --enable-remote-bitbang --enable-jlink --enable-jtag_vpi \
        --enable-ftdi-cjtag --enable-vdebug  --enable-internal-libjaylink --enable-internal-jimtcl \
        --enable-linuxspidev=no
    make -j${BUILD_JOBS}
    if [ "$PACKAGE" = "yes" ]; then
        echo "package..."
        make install
        mkdir -p $INSTALL_LINUX_DIR/bin/scripts
        cp $OPENOCD_DIR/tcl/target/spacemit/* $INSTALL_LINUX_DIR/bin/scripts/ || true
        cp $OPENOCD_DIR/scripts/*.sh $INSTALL_LINUX_DIR/bin/ || true
        cp $OPENOCD_DIR/scripts/README.md $INSTALL_LINUX_DIR/bin/ || true
        XZ_OPT="-9 -T8" tar -cJf $OPENOCD_DIR/spacemit-openocd-linux-$TAG.tar.xz \
            -C $(dirname "$INSTALL_LINUX_DIR") \
            --transform "s|^$(basename "$INSTALL_LINUX_DIR")|spacemit-openocd-linux-$TAG|" \
            $(basename "$INSTALL_LINUX_DIR")
    fi
    rm -rf $INSTALL_LINUX_DIR
}

build_windows() {
    cd $OPENOCD_DIR
    export DL_DIR=${OPENOCD_DIR}/download_win
    mkdir -p $DL_DIR && cd $DL_DIR

    echo "Prepare libusb1..."
    export LIBUSB1_VER=1.0.26
    [ ! -e libusb-${LIBUSB1_VER} ] && \
        wget "https://github.com/libusb/libusb/releases/download/v${LIBUSB1_VER}/libusb-${LIBUSB1_VER}.tar.bz2"
    tar -xjf libusb-${LIBUSB1_VER}.tar.bz2
    export LIBUSB1_SRC=$PWD/libusb-${LIBUSB1_VER}

    echo "Prepare hidapi..."
    export HIDAPI_VER=0.13.1
    [ ! -e hidapi-hidapi-${HIDAPI_VER} ] && \
        wget "https://github.com/libusb/hidapi/archive/hidapi-${HIDAPI_VER}.tar.gz"
    tar -xzf hidapi-${HIDAPI_VER}.tar.gz
    cd hidapi-hidapi-${HIDAPI_VER}
    ./bootstrap
    export HIDAPI_SRC=$PWD
    cd ..

    echo "Prepare libftdi..."
    export LIBFTDI_VER=1.5
    [ ! -e libftdi1-${LIBFTDI_VER} ] && \
        wget "http://www.intra2net.com/en/developer/libftdi/download/libftdi1-${LIBFTDI_VER}.tar.bz2"
    tar -xjf libftdi1-${LIBFTDI_VER}.tar.bz2
    export LIBFTDI_SRC=$PWD/libftdi1-${LIBFTDI_VER}

    echo "Prepare capstone..."
    export CAPSTONE_VER=4.0.2
    [ ! -e capstone-${CAPSTONE_VER} ] && \
        wget "https://github.com/capstone-engine/capstone/archive/${CAPSTONE_VER}.tar.gz"
    tar -xzf ${CAPSTONE_VER}.tar.gz
    export CAPSTONE_SRC=$PWD/capstone-${CAPSTONE_VER}

    echo "Prepare libjaylink..."
    export LIBJAYLINK_VER=0.3.1
    [ ! -e libjaylink-${LIBJAYLINK_VER} ] && \
        wget https://gitlab.zapb.de/libjaylink/libjaylink/-/archive/${LIBJAYLINK_VER}/libjaylink-${LIBJAYLINK_VER}.tar.gz
    tar -xzf libjaylink-${LIBJAYLINK_VER}.tar.gz
    cd libjaylink-${LIBJAYLINK_VER}
    ./autogen.sh
    export LIBJAYLINK_SRC=$PWD

    cd $OPENOCD_DIR

    echo "Package OpenOCD for windows..."
    export MAKE_JOBS=${BUILD_JOBS}
    export HOST=i686-w64-mingw32
    export LIBUSB1_CONFIG="--enable-shared --disable-static"
    export HIDAPI_CONFIG="--enable-shared --disable-static --disable-testgui"
    export LIBFTDI_CONFIG="-DSTATICLIBS=OFF -DEXAMPLES=OFF -DFTDI_EEPROM=OFF"
    export CAPSTONE_CONFIG="CAPSTONE_BUILD_CORE_ONLY=yes CAPSTONE_STATIC=yes CAPSTONE_SHARED=no"
    export LIBJAYLINK_CONFIG="--enable-shared --disable-static"

    echo "set env and call cross-build.sh..."
    export OPENOCD_TAG=$TAG
    export OPENOCD_SRC=$OPENOCD_DIR
    export OPENOCD_CONFIG="--enable-remote-bitbang --enable-jlink --enable-jtag_vpi --enable-ftdi-cjtag --enable-internal-libjaylink --enable-internal-jimtcl"
    mkdir -p $BUILD_WIN_DIR && cd $BUILD_WIN_DIR
    bash $OPENOCD_SRC/contrib/cross-build.sh $HOST
    echo "add missing dlls..."
    cd $HOST-root/usr
    cp `$HOST-gcc --print-file-name=libwinpthread-1.dll` ./bin/
    cp `$HOST-gcc --print-file-name=libgcc_s_sjlj-1.dll` ./bin/

    if [ "$PACKAGE" = "yes" ]; then
        echo "package..."
        mkdir -p ./bin/scripts
        cp $OPENOCD_SRC/tcl/target/spacemit/* ./bin/scripts/ || true
        cp $OPENOCD_SRC/scripts/*.bat ./bin/ || true
        cp $OPENOCD_SRC/scripts/README.md ./bin/ || true
        zip -r $OPENOCD_SRC/spacemit-openocd-windows-$TAG.zip *
    fi
}

build() {
    # Validate at least one platform is selected
    if [ "$BUILD_LINUX" = "no" ] && [ "$BUILD_WINDOWS" = "no" ]; then
        echo "Error: Must specify at least one platform (--linux, --windows, or --all)"
        usage
        exit 1
    fi

    # Print build configuration
    echo "========================================"
    echo "OpenOCD Build Configuration"
    echo "========================================"
    echo "Build Linux:   $BUILD_LINUX"
    echo "Build Windows: $BUILD_WINDOWS"
    echo "Version Tag:   ${TAG:-<none>}"
    echo "Jobs:          $BUILD_JOBS"
    echo "Clean Build:   $CLEAN_BUILD"
    echo "========================================"
    echo ""

    cd $OPENOCD_DIR
    git submodule update --init --recursive
    # Ensure we have a configure script
    if [ ! -f configure ]; then
        echo "Running bootstrap..."
        ./bootstrap
    fi

    if [ "$BUILD_LINUX" = "yes" ]; then
        echo ""
        echo "========================================"
        echo "Building for Linux"
        echo "========================================"

        if [ "$CLEAN_BUILD" = "yes" ]; then
            echo "Cleaning build directories..."
            rm -rf "${BUILD_LINUX_DIR}"
        fi

        build_linux
    fi

    # Build for Windows
    if [ "$BUILD_WINDOWS" = "yes" ]; then
        echo ""
        echo "========================================"
        echo "Building for Windows (cross-compile)"
        echo "========================================"

        if [ "$CLEAN_BUILD" = "yes" ]; then
            echo "Cleaning build directories..."
            rm -rf "${BUILD_WIN_DIR}"
        fi

        build_windows
    fi

    echo ""
    echo "========================================"
    echo "Build completed successfully!"
    echo "========================================"
}

# Parse command line arguments
LONGOPTS="linux,windows,all,package,tag:,jobs:,clean,help"
OPTIONS=$(getopt -o 'lwapt:j:cvh' --long "${LONGOPTS}" -n "$0" -- "$@")
if [ $? != 0 ]; then
    echo "Error: Invalid options" >&2
    usage
    exit 1
fi

eval set -- "${OPTIONS}"

while true; do
    case "$1" in
    -l|--linux)
        BUILD_LINUX=yes
        shift
        ;;
    -w|--windows)
        BUILD_WINDOWS=yes
        shift
        ;;
    -a|--all)
        BUILD_LINUX=yes
        BUILD_WINDOWS=yes
        shift
        ;;
    -p|--package)
        PACKAGE=yes
        shift
        ;;
    -t|--tag)
        TAG="$2"
        shift 2
        ;;
    -j|--jobs)
        BUILD_JOBS="$2"
        shift 2
        ;;
    -c|--clean)
        CLEAN_BUILD=yes
        shift
        ;;
    -v|--verbose)
        VERBOSE=yes
        shift
        ;;
    -h|--help)
        usage
        exit 0
        ;;
    --)
        shift
        break
        ;;
    *)
        echo "Internal error"
        exit 1
        ;;
    esac
done

build

if [ "$PACKAGE" = "yes" ]; then
    echo ""
    echo "Archive and Release directory: ${OPENOCD_DIR}"
    if [ "$BUILD_LINUX" = "yes" ]; then
        echo "  Linux snapshot:   spacemit-openocd-linux-$TAG.tar.xz"
    fi
    if [ "$BUILD_WINDOWS" = "yes" ]; then
        echo "  Windows snapshot: spacemit-openocd-windows-$TAG.zip"
    fi
fi
