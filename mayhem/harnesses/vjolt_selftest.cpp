// Functional self-test for VPhysics-Jolt (mayhem/test.sh runs it): known inputs through the public
// interfaces, asserting the values the module computes. Prints one "PASS <name>" / "FAIL <name>"
// line per check. argv[1] = the committed tetrahedron .phy seed (mayhem/fuzz_vcollide/testsuite).
#include "vjolt_fuzz_common.h"
#include "vjolt_surfaceprops.h"
#include "vcollide.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

static int g_failed = 0;
static void Check( const char *pName, bool bOk, const char *pDetail = "" )
{
	printf( "%s %s %s\n", bOk ? "PASS" : "FAIL", pName, pDetail );
	if ( !bOk )
		g_failed++;
}
static bool Near( float a, float b, float tol = 0.05f ) { return std::fabs( a - b ) <= tol; }

int main( int argc, char **argv )
{
	if ( argc < 2 )
	{
		fprintf( stderr, "usage: %s tetra.phy\n", argv[0] );
		return 2;
	}
	VJoltFuzzInterfaces &vj = VJoltFuzzGet();
	char detail[ 512 ];

	// 1) .phy load: one tetrahedron solid with corners (0,0,0),(1,0,0),(0,1,0),(0,0,1) in IVP units.
	std::ifstream in( argv[1], std::ios::binary );
	std::vector< char > file( ( std::istreambuf_iterator< char >( in ) ), std::istreambuf_iterator< char >() );
	vcollide_t vc;
	memset( &vc, 0, sizeof( vc ) );
	if ( file.size() > 16 )
		vj.pCollision->VCollideLoad( &vc, 1, file.data() + 16, int( file.size() - 16 ) );
	Check( "vcollide_load", vc.solidCount == 1 && vc.solids && vc.solids[0] != nullptr );
	if ( vc.solidCount == 1 && vc.solids && vc.solids[0] )
	{
		Vector mins, maxs;
		vj.pCollision->CollideGetAABB( &mins, &maxs, vc.solids[0], vec3_origin, vec3_angle );
		snprintf( detail, sizeof( detail ), "mins=(%.3f %.3f %.3f) maxs=(%.3f %.3f %.3f)", mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z );
		// IVP metres -> Source inches (1 m = 39.37 in), plus the convex radius margin.
		Check( "vcollide_aabb", Near( maxs.x - mins.x, 39.37f, 1.0f ) && Near( maxs.y - mins.y, 39.37f, 1.0f ) &&
			Near( maxs.z - mins.z, 39.37f, 1.0f ), detail );
		const float vol = vj.pCollision->CollideVolume( vc.solids[0] );
		snprintf( detail, sizeof( detail ), "volume=%.3f", vol );
		// 1/6 m^3 in cubic inches = 10171.3
		Check( "vcollide_volume", Near( vol, 10171.3f, 300.0f ), detail );
	}

	// 2) The .phy KeyValues tail: the "solid" block.
	bool bSolid = false;
	if ( vc.pKeyValues )
	{
		IVPhysicsKeyParser *pParser = vj.pCollision->VPhysicsKeyParserCreate( vc.pKeyValues );
		while ( pParser && !pParser->Finished() )
		{
			if ( !V_stricmp( pParser->GetCurrentBlockName(), "solid" ) )
			{
				solid_t s;
				memset( &s, 0, sizeof( s ) );
				pParser->ParseSolid( &s, nullptr );
				snprintf( detail, sizeof( detail ), "index=%d name=%s mass=%.2f surfaceprop=%s", s.index, s.name, s.params.mass, s.surfaceprop );
				bSolid = s.index == 0 && !V_strcmp( s.name, "tetra" ) && Near( s.params.mass, 25.0f, 0.001f ) && !V_strcmp( s.surfaceprop, "metal" );
			}
			else
				pParser->SkipBlock();
		}
		if ( pParser )
			vj.pCollision->VPhysicsKeyParserDestroy( pParser );
	}
	Check( "keyparser_solid", bSolid, detail );
	if ( vc.solidCount == 1 && vc.solids && vc.solids[0] )
		vj.pCollision->VCollideUnload( &vc );

	// 3) surfaceproperties: base-material inheritance and values.
	IPhysicsSurfaceProps *pProps = vj.pSurfaceProps;
	pProps->ParseSurfaceData( "test.txt",
		"\"metal\" { \"friction\" \"0.4\" \"elasticity\" \"0.1\" \"density\" \"2700\" }\n"
		"\"metal_box\" { \"base\" \"metal\" \"thickness\" \"0.5\" }\n" );
	const int nMetal = pProps->GetSurfaceIndex( "metal_box" );
	float density = 0, thickness = 0, friction = 0, elasticity = 0;
	if ( nMetal >= 0 )
		pProps->GetPhysicsProperties( nMetal, &density, &thickness, &friction, &elasticity );
	snprintf( detail, sizeof( detail ), "count=%d idx=%d density=%.1f thickness=%.2f friction=%.2f elasticity=%.2f",
		pProps->SurfacePropCount(), nMetal, density, thickness, friction, elasticity );
	Check( "surfaceprops_values", pProps->SurfacePropCount() == 3 && nMetal == 2 && Near( density, 2700.0f, 0.5f ) &&
		Near( thickness, 0.5f, 0.001f ) && Near( friction, 0.4f, 0.001f ) && Near( elasticity, 0.1f, 0.001f ), detail );

	printf( "SELFTEST %s failed=%d\n", g_failed ? "FAILED" : "OK", g_failed );
	return g_failed ? 1 : 0;
}
