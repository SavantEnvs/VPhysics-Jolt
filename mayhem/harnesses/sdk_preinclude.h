// Force-included before every SDK/VPhysics-Jolt translation unit.
// The 2025 SDK 2013 headers declare `typedef uint32 strlen_t;` (tier0/platform.h), while
// VPhysics-Jolt's compat/branch_overrides.h (written for the older SDK) declares
// `using strlen_t = int;`. Rename the SDK's typedef; the only SDK functions using it
// (Plat_getwd, Plat_GetExecutablePath) are extern "C", so their ABI is unchanged.
#pragma once
#define strlen_t vjolt_sdk_strlen_t
#include "tier0/platform.h"
#undef strlen_t
