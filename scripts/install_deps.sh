#!/usr/bin/env bash
set -e

echo "========================================"
echo "Installing project dependencies..."
echo "========================================"

echo "[1/5] Updating package lists..."
    apt-get update

echo "[2/5] Installing system packages..."
    apt-get install -y \
    build-essential \
    cmake \
    clang \
    clang-14 \
    libclang-14-dev \
    clang-tools-14 \
    git \
    python3 \
    python3-pip \
    python3-setuptools \
    python3-dev \
    python3-venv \
    gdb \
    llvm-14 \
    llvm-14-dev \
    zlib1g-dev \
    libncurses5-dev \
    libncurses-dev \
    libxml2-dev \
    libffi-dev \
    libedit-dev \
    libssl-dev \
    libexpat1-dev \
    lsb-release \
    libgmp-dev \
    libmpfr-dev \
    libreadline-dev \
    texinfo \
    flex \
    bison \
    curl \
    wget \
    vim 

echo "[3/5] Creating Python virtual environment..."

if [ ! -d "/opt/venv" ]; then
    python3 -m venv /opt/venv
fi

source /opt/venv/bin/activate

pip install --upgrade pip
pip install lit
pip install black

echo "[4/5] Building GDB 16.2..."

BUILD_DIR="/tmp/gdb-build"
mkdir -p "$BUILD_DIR"

cp gdb-16.2.tar.xz "$BUILD_DIR/" 2>/dev/null || \
    wget -q -O "$BUILD_DIR/gdb-16.2.tar.xz" \
    https://ftp.gnu.org/gnu/gdb/gdb-16.2.tar.xz

cd "$BUILD_DIR"

tar -xf gdb-16.2.tar.xz
cd gdb-16.2

./configure --with-python=/usr/bin/python3
make -j"$(nproc)"
make install

cd /
rm -rf "$BUILD_DIR"

echo "[5/5] Cleaning up..."
    apt-get clean

echo
echo "========================================"
echo "Installation completed successfully!"
echo "========================================"
echo
echo "To use the Python environment:"
echo
echo "    source /opt/venv/bin/activate"
echo
echo "Verify GDB:"
echo
echo "    gdb --version"

