FROM ubuntu:22.04

# Install dependencies
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    clang \
    clang-14 \
    clang-format-14 \
    libclang-14-dev \
    clang-tools-14 \
    git \
    git-lfs \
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
    vim \
    && apt-get clean

# Build GDB 16.2
RUN wget https://ftp.gnu.org/gnu/gdb/gdb-16.2.tar.xz && \
    tar -xf gdb-16.2.tar.xz && \
    cd gdb-16.2 && \
    ./configure --with-python=/usr/bin/python3 && \
    make -j"$(nproc)" && \
    make install && \
    cd .. && \
    rm -rf gdb-16.2 gdb-16.2.tar.xz

RUN python3 -m venv /opt/venv \
    && /opt/venv/bin/pip install --upgrade pip \
    && /opt/venv/bin/pip install lit==18.1.8 \
    && /opt/venv/bin/pip install black 

CMD ["/bin/bash"]


