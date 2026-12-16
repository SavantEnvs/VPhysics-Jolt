# syntax=docker/dockerfile:1.7
#
# Commit image for VPhysics-Jolt (a Source engine `vphysics` module backed by Jolt Physics).
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t vjolt .
# The Jolt Physics submodule (joltphysics/src) comes with the checkout (mayhem.yml: submodules: recursive).
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# Valve Source SDK 2013 (the SDK this module is written against), pinned by commit. Upstream's build
# (build.md) expects the module to sit inside an SDK tree. Only the parts the module uses are fetched:
# public/common headers, tier1 + mathlib sources (built here, uninstrumented, into static libs) and the
# closed-source prebuilt linux64 libtier0.so/libvstdlib.so, which ship only as binaries; build.sh copies
# those two next to the harnesses (rpath $ORIGIN) so nothing is loaded from /opt/toolchains at run time.
USER root
COPY mayhem/sdk_flags.sh mayhem/harnesses/sdk_preinclude.h /tmp/vjolt-sdk/
RUN set -e; . /tmp/vjolt-sdk/sdk_flags.sh; mkdir -p "$SDK_DIR/src" "$SDK_DIR/lib" /tmp/sdk-build; \
    cd "$SDK_DIR/src"; git init -q; git remote add origin https://github.com/ValveSoftware/source-sdk-2013; \
    git sparse-checkout set --no-cone /src/public/ /src/tier1/ /src/mathlib/ /src/common/ \
        /src/lib/public/linux64/libtier0.so /src/lib/public/linux64/libvstdlib.so; \
    git fetch -q --depth 1 --filter=blob:none origin "$SDK_VER"; git checkout -q FETCH_HEAD; \
    test "$(git rev-parse HEAD)" = "$SDK_VER"; rm -rf .git; \
    for d in tier1 mathlib; do mkdir -p /tmp/sdk-build/$d; \
      for f in "$SDK"/$d/*.cpp; do \
        case "$(basename "$f")" in fileio.cpp|lzmaDecoder.cpp) continue;; esac; \
        echo "clang++ $SDK_CXXFLAGS -std=c++17 -Wno-everything -I$SDK/public/mathlib -O2 -g -gdwarf-3 -include /tmp/vjolt-sdk/sdk_preinclude.h $SDK_DEFS $SDK_INC -c $f -o /tmp/sdk-build/$d/$(basename "$f" .cpp).o"; \
      done; done > /tmp/sdk-build/cmds; \
    xargs -P"$(nproc)" -I{} sh -c '{}' < /tmp/sdk-build/cmds; \
    ar rcs "$SDK_DIR/lib/libtier1.a" /tmp/sdk-build/tier1/*.o; \
    ar rcs "$SDK_DIR/lib/libmathlib.a" /tmp/sdk-build/mathlib/*.o; \
    rm -rf /tmp/sdk-build /tmp/vjolt-sdk; chmod -R a+rX,go-w "$SDK_DIR"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
