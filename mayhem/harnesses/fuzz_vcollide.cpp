// Fuzzes the .phy collision-model loader: IPhysicsCollision::VCollideLoad (vjolt_collide.cpp, the
// IVP compact-surface / ledge-tree deserializer that builds Jolt convex hull and static compound
// shapes), then queries each solid and unloads it with VCollideUnload.
// Input: a whole .phy file. Like the engine's model cache, the 16-byte phyheader_t is read first and
// the solids + KeyValues tail after it are handed to VCollideLoad.
#include "vjolt_fuzz_common.h"
#include "vcollide.h"

#include <vector>

struct fuzz_phyheader_t   // studio.h phyheader_t
{
	int size;
	int id;
	int solidCount;
	int checkSum;
};

extern "C" int LLVMFuzzerTestOneInput( const uint8_t *data, size_t size )
{
	VJoltFuzzInterfaces &vj = VJoltFuzzGet();
	fuzz_phyheader_t hdr;
	if ( size < sizeof( hdr ) )
		return -1;
	memcpy( &hdr, data, sizeof( hdr ) );
	// Engine preconditions (mdlcache.cpp, before VCollideLoad): the header size must be
	// sizeof(phyheader_t) and the model must have solids. solidCount is otherwise passed through
	// unchecked, as the engine does.
	if ( hdr.size != int( sizeof( hdr ) ) || hdr.solidCount <= 0 )
		return -1;

	// Exact-size heap copy so ASan sees reads past the file's end.
	const size_t bodySize = size - sizeof( hdr );
	std::vector< char > body( data + sizeof( hdr ), data + size );

	vcollide_t vc;
	memset( &vc, 0, sizeof( vc ) );
	vj.pCollision->VCollideLoad( &vc, hdr.solidCount, body.data(), int( bodySize ) );

	bool bAllSolids = true;
	for ( int i = 0; i < vc.solidCount; i++ )
	{
		CPhysCollide *pSolid = vc.solids[ i ];
		if ( !pSolid )
		{
			bAllSolids = false;
			continue;
		}
		Vector mins, maxs;
		vj.pCollision->CollideGetAABB( &mins, &maxs, pSolid, vec3_origin, vec3_angle );
		trace_t tr;
		vj.pCollision->TraceBox( Vector( -512, -512, -512 ), Vector( 512, 512, 512 ), Vector( -1, -1, -1 ),
			Vector( 1, 1, 1 ), pSolid, vec3_origin, vec3_angle, &tr );
		(void)vj.pCollision->CollideVolume( pSolid );
		(void)vj.pCollision->CollideSurfaceArea( pSolid );
	}

	// The KeyValues tail is parsed by the engine right after loading (see fuzz_keyparser).
	if ( vc.pKeyValues )
	{
		IVPhysicsKeyParser *pParser = vj.pCollision->VPhysicsKeyParserCreate( vc.pKeyValues );
		while ( !pParser->Finished() )
			pParser->SkipBlock();
		vj.pCollision->VPhysicsKeyParserDestroy( pParser );
	}

	// VCollideUnload frees every solid without a null check; unsupported solid types leave a null
	// entry, which the engine never unloads differently, so only free the solids by hand then.
	if ( bAllSolids )
	{
		vj.pCollision->VCollideUnload( &vc );
	}
	else
	{
		for ( int i = 0; i < vc.solidCount; i++ )
			if ( vc.solids[ i ] )
				vj.pCollision->DestroyCollide( vc.solids[ i ] );
		delete[] vc.solids;
		delete[] vc.pKeyValues;
	}
	return 0;
}
