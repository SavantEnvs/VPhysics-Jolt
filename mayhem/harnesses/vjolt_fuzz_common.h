// Shared setup for the VPhysics-Jolt harnesses: obtain the module's interfaces the way the engine
// does (through the factory the module exports, Sys_GetFactoryThis / CreateInterface) and run
// IPhysics::Connect + Init once, which installs the Jolt factory and registers the Jolt shape types.
// That one-time setup is read-only afterwards; nothing an input does is kept across inputs except
// where a harness says so.
#pragma once
#include "cbase.h"
#include "vphysics_interface.h"
#include "vcollide_parse.h"
#include "tier1/interface.h"
#include "tier0/dbg.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

struct VJoltFuzzInterfaces
{
	IPhysics *pPhysics = nullptr;
	IPhysicsCollision *pCollision = nullptr;
	IPhysicsSurfaceProps *pSurfaceProps = nullptr;
};

// build.sh compiles the module with -DRELEASEASSERTS, so the SDK's Assert (VJoltAssert) is live. A
// failed Source Assert only spews and carries on; tier0 calls this notify hook on every failed
// Assert regardless of spew level, so turn it into an abort (a real crash for the fuzzer).
static void VJoltFuzzAssertFailed( const char *pFile, int nLine, const char *pMsg )
{
	fprintf( stderr, "VPhysics-Jolt assertion failed: %s:%d: %s\n", pFile ? pFile : "?", nLine, pMsg ? pMsg : "" );
	abort();
}

static inline VJoltFuzzInterfaces &VJoltFuzzGet()
{
	static VJoltFuzzInterfaces s;
	static bool s_bInit = false;
	if ( !s_bInit )
	{
		s_bInit = true;
		SetAssertFailedNotifyFunc( VJoltFuzzAssertFailed );
		CreateInterfaceFn factory = Sys_GetFactoryThis();
		s.pPhysics = static_cast< IPhysics * >( factory( VPHYSICS_INTERFACE_VERSION, nullptr ) );
		s.pCollision = static_cast< IPhysicsCollision * >( factory( VPHYSICS_COLLISION_INTERFACE_VERSION, nullptr ) );
		s.pSurfaceProps = static_cast< IPhysicsSurfaceProps * >( factory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, nullptr ) );
		if ( !s.pPhysics || !s.pCollision || !s.pSurfaceProps )
			__builtin_trap();
		s.pPhysics->Connect( factory );
		if ( s.pPhysics->Init() != INIT_OK )
			__builtin_trap();
	}
	return s;
}

// One-time setup before the first input (also run by the -standalone driver): installs the aborting
// assert hook and runs IPhysics::Init. The self-test, which includes this header too, gets the same
// setup from its first VJoltFuzzGet() call.
extern "C" int LLVMFuzzerInitialize( int *, char *** )
{
	VJoltFuzzGet();
	return 0;
}

// The game's IVPhysicsKeyHandler for keys VPhysics does not know: reads every key/value it is given.
class VJoltFuzzKeyHandler final : public IVPhysicsKeyHandler
{
public:
	void ParseKeyValue( void *pData, const char *pKey, const char *pValue ) override
	{
		m_nBytes += strlen( pKey ) + strlen( pValue );
	}
	void SetDefaults( void *pData ) override {}
	size_t m_nBytes = 0;
};
