# Shared compiler settings for the Valve Source SDK 2013 (linux64) headers, sourced by the
# Dockerfile's dependency build and by mayhem/build.sh so tier1/mathlib and VPhysics-Jolt agree on
# every struct layout. VPhysics-Jolt is a Source engine vphysics module and only builds inside an SDK.
SDK_VER=f7095e388c7206b2597e82cd33d2f73faa05d90d
SDK_DIR=/opt/toolchains/deps/source-sdk-2013-f7095e38
SDK=$SDK_DIR/src/src
SDK_DEFS="-DGNUC -DPOSIX -D_POSIX -DLINUX -D_LINUX -DPLATFORM_64BITS -DCOMPILER_GCC -DNO_MALLOC_OVERRIDE -DGAME_SDK2013 -DRAD_TELEMETRY_DISABLED -DNDEBUG -DVPROF_LEVEL=1 -D_DLL_EXT=.so"
SDK_INC="-I$SDK/public -I$SDK/public/tier0 -I$SDK/public/tier1 -I$SDK/common"
# -fdelayed-template-parsing: the SDK headers carry templates (utlblockmemory.h Swap) that only GCC's
# permissive mode accepts; clang parses them on instantiation instead.
SDK_CXXFLAGS="-std=c++20 -m64 -msse4.1 -msse4.2 -fPIC -fno-strict-aliasing -fdelayed-template-parsing -w"
# Jolt Physics settings, from upstream's joltphysics/joltphysics_settings.vpc (SSE4.2 build).
JOLT_DEFS="-DJPH_DISABLE_CUSTOM_ALLOCATOR -DJPH_DEBUG_RENDERER -DJPH_USE_SSE4_1 -DJPH_USE_SSE4_2"
