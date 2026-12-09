#!/bin/sh
set -eu

# Xvfb does not send its readiness signal to PID 1. Docker's --init keeps
# xvfb-run below an init process and also reaps orphaned display children.
if [ "$$" -eq 1 ]; then
    echo 'The runtime fixture requires docker run --init for Xvfb readiness' >&2
    exit 1
fi

asterDriver=$(find /usr/share/vulkan/icd.d -maxdepth 1 -name '*lvp*.json' -type f -print -quit)
if [ -z "$asterDriver" ]; then
    echo 'Mesa software Vulkan driver is unavailable' >&2
    exit 1
fi
export VK_DRIVER_FILES="$asterDriver"
export XDG_RUNTIME_DIR=/tmp/aster-runtime
export MESA_SHADER_CACHE_DISABLE=true
export LP_NUM_THREADS=2
mkdir -p "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
cd /tmp
echo "Runtime fixture UID: $(id -u)"
ldd "$1"
"$1" --loader-test
echo 'Starting graphical smoke under Xvfb'
exec xvfb-run -a -e /dev/stderr -s '-screen 0 1280x720x24' stdbuf -oL -eL "$@"
