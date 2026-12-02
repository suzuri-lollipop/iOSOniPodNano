#!/bin/bash
# Outer wrapper: docker build (first run) + kernel build inside container.
set -euo pipefail
cd "$(dirname "$0")/.."

IMAGE=xnu-n31-linux:latest
export DOCKER_BUILDKIT=0   # buildx state dir is read-only here; legacy builder works

if ! docker image inspect "$IMAGE" >/dev/null 2>&1 || [ "${REBUILD_IMAGE:-0}" = 1 ]; then
    docker build --network=host -t "$IMAGE" -f linux-port/Dockerfile linux-port
fi

# --ipc=host + big shm; repo mounted read-write (build/ is gitignored)
exec docker run --rm -w /work \
    -v "$PWD:/work" \
    -e N31_LD_BIN="${N31_LD_BIN:-/opt/ld64/bin/arm-apple-darwin11-ld}" \
    "$IMAGE" bash /work/linux-port/build-inside.sh
