// Fuzzes the collision builders the engine feeds with map (BSP) geometry, and tracing against the
// result: IPhysicsCollision::ConvexFromVerts + ConvertConvexToCollide (brush convexes, also
// compound) or PolysoupCreate/PolysoupAddTriangle + ConvertPolysoupToCollide (displacement and
// static-prop meshes), then CollideGetAABB / CollideVolume / CollideSurfaceArea and TraceBox.
// Input: byte 0 = mode (bit 0: polysoup vs. convexes; bits 1-3: number of convexes - 1), byte 1 =
// material, then little-endian float triples (vertices).
#include "vjolt_fuzz_common.h"

#include "worldsize.h"

#include <cmath>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput( const uint8_t *data, size_t size )
{
	VJoltFuzzInterfaces &vj = VJoltFuzzGet();
	if ( size < 2 )
		return -1;
	const uint8_t mode = data[0];
	const int material = data[1] & 0x7f;
	const size_t nVerts = ( size - 2 ) / sizeof( Vector );
	if ( nVerts < 3 || nVerts > 4096 )
		return -1;
	std::vector< Vector > verts( nVerts );
	memcpy( verts.data(), data + 2, nVerts * sizeof( Vector ) );
	// The engine only builds collision geometry inside the world: map compilers (vbsp/studiomdl) emit
	// finite coordinates within [MIN_COORD_FLOAT, MAX_COORD_FLOAT] (public/worldsize.h, +-16384), and
	// traces stay within MAX_TRACE_LENGTH. Without this bound a ~1e20 coordinate overflows the trace
	// delta's length to Inf in our own TraceBox below, which the engine can never do. The negated
	// comparison also rejects NaN.
	for ( const Vector &v : verts )
		if ( !( std::fabs( v.x ) <= MAX_COORD_FLOAT ) || !( std::fabs( v.y ) <= MAX_COORD_FLOAT ) ||
			 !( std::fabs( v.z ) <= MAX_COORD_FLOAT ) )
			return -1;

	CPhysCollide *pCollide = nullptr;
	if ( mode & 1 )
	{
		CPhysPolysoup *pSoup = vj.pCollision->PolysoupCreate();
		for ( size_t i = 0; i + 2 < nVerts; i += 3 )
			vj.pCollision->PolysoupAddTriangle( pSoup, verts[i], verts[i + 1], verts[i + 2], material );
		pCollide = vj.pCollision->ConvertPolysoupToCollide( pSoup, false );
		vj.pCollision->PolysoupDestroy( pSoup );
	}
	else
	{
		// Split the vertices into 1..8 convexes, like the brushes of one brush entity.
		const size_t nConvexWanted = 1 + ( ( mode >> 1 ) & 7 );
		const size_t nPer = nVerts / nConvexWanted;
		std::vector< CPhysConvex * > convexes;
		for ( size_t c = 0; c < nConvexWanted && nPer >= 3; c++ )
		{
			std::vector< Vector * > ptrs;
			const size_t end = ( c + 1 == nConvexWanted ) ? nVerts : ( c + 1 ) * nPer;
			for ( size_t i = c * nPer; i < end; i++ )
				ptrs.push_back( &verts[i] );
			CPhysConvex *pConvex = vj.pCollision->ConvexFromVerts( ptrs.data(), int( ptrs.size() ) );
			if ( pConvex )
				convexes.push_back( pConvex );
		}
		if ( !convexes.empty() )
			pCollide = vj.pCollision->ConvertConvexToCollide( convexes.data(), int( convexes.size() ) );
	}
	if ( !pCollide )
		return 0;

	Vector mins, maxs;
	vj.pCollision->CollideGetAABB( &mins, &maxs, pCollide, vec3_origin, vec3_angle );
	(void)vj.pCollision->CollideVolume( pCollide );
	(void)vj.pCollision->CollideSurfaceArea( pCollide );
	trace_t tr;
	vj.pCollision->TraceBox( mins - Vector( 16, 16, 16 ), maxs + Vector( 16, 16, 16 ), Vector( -4, -4, -4 ),
		Vector( 4, 4, 4 ), pCollide, vec3_origin, vec3_angle, &tr );
	vj.pCollision->TraceBox( Vector( 0, 0, 1024 ), Vector( 0, 0, -1024 ), vec3_origin, vec3_origin,
		pCollide, Vector( 1, 2, 3 ), QAngle( 10, 20, 30 ), &tr );
	vj.pCollision->DestroyCollide( pCollide );
	return 0;
}
