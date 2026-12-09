# Official Ubuntu 24.04 multi-platform image index, verified through Registry v2.
# This is a CI runtime fixture, not an image shipped with exported games.
FROM ubuntu@sha256:168a88cc61bdd95c8f871e3903d4e0a525e340c2b28a70dadd6d1503ecc7c391

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        libstdc++6 libvulkan1 mesa-vulkan-drivers vulkan-validationlayers \
        libx11-6 libxrandr2 libxinerama1 libxcursor1 libxi6 libxkbcommon0 \
        libwayland-client0 libwayland-cursor0 libwayland-egl1 \
        libasound2t64 libpulse0 xvfb xauth xfonts-base \
    && rm -rf /var/lib/apt/lists/*

RUN ! command -v cc && ! command -v c++ && ! command -v gcc \
    && ! command -v clang && ! command -v cmake \
    && ! command -v python && ! command -v python3

COPY RunGame.sh /usr/local/bin/aster-runtime-check
RUN chmod 755 /usr/local/bin/aster-runtime-check
ENTRYPOINT ["/usr/local/bin/aster-runtime-check"]
