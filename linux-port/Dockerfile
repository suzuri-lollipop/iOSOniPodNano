# Ubuntu-based image that can build the iOS-on-iPod-nano XNU kernel on Linux.
# All Apple host tools land in /opt/apple-tools/bin; an xcrun shim is exposed
# at /usr/bin/xcrun (MakeInc.cmd hardcodes that path on Linux).
FROM ubuntu:26.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        clang lld llvm \
        gcc g++ make perl python3 \
        git ca-certificates rsync file \
        flex bison autoconf automake libtool \
        libssl-dev uuid-dev zlib1g-dev libncurses-dev libedit-dev \
        libblocksruntime-dev libboost-dev \
        unifdef \
        bc cpio xz-utils unzip zip pkg-config \
    && rm -rf /var/lib/apt/lists/*

# Build cctools (strip/lipo/nm/...) + ld64 @ project PIN + mig into /opt/apple-tools
COPY dispatch-shim/ /opt/dispatch-shim/
COPY build-tools.sh /opt/build-tools.sh
RUN bash /opt/build-tools.sh

# xcrun shim: MakeInc.cmd's Linux branch calls /usr/bin/xcrun for everything
COPY apple-bin/ /opt/apple-tools/bin/
RUN chmod +x /opt/apple-tools/bin/* \
    && ln -sf /opt/apple-tools/bin/xcrun /usr/bin/xcrun

# SETUP/config/doconf is a tcsh script (added late so the toolchain layer stays cached).
# /usr/bin/as is shadowed too: the clang driver looks up the external assembler
# on PATH when a file is built with -no-integrated-as (libkern/arm/OSAtomic.s).
RUN apt-get update && apt-get install -y --no-install-recommends tcsh \
    && rm -rf /var/lib/apt/lists/* \
    && ln -sf /opt/apple-tools/bin/as /usr/bin/as

WORKDIR /work
CMD ["bash", "/work/linux-port/build-inside.sh"]
