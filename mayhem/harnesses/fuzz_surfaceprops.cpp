// Fuzzes the surfaceproperties.txt parser: IPhysicsSurfaceProps::ParseSurfaceData
// (vjolt_surfaceprops.cpp: SurfacePropsToKeyValues, the kSurfacePropDescs schema, base-material
// lookup) and the getters the game calls afterwards.
// The module keeps one process-wide JoltPhysicsSurfaceProps (behind the exported interface; the
// schema's "base" and sound fields also go through it). Before each input it is destroyed and
// re-constructed in place with its public constructor, so every input starts from the state the
// module has at load time (only the "default" material) and nothing carries over between inputs.
#include <new>
#include "vjolt_fuzz_common.h"
#include "vjolt_surfaceprops.h"

extern "C" int LLVMFuzzerTestOneInput( const uint8_t *data, size_t size )
{
	VJoltFuzzInterfaces &vj = VJoltFuzzGet();
	const std::string text( reinterpret_cast< const char * >( data ), size );

	JoltPhysicsSurfaceProps &impl = JoltPhysicsSurfaceProps::GetInstance();
	impl.~JoltPhysicsSurfaceProps();
	new ( &impl ) JoltPhysicsSurfaceProps();
	IPhysicsSurfaceProps *pProps = vj.pSurfaceProps;
	pProps->ParseSurfaceData( "scripts/surfaceproperties_fuzz.txt", text.c_str() );

	size_t sink = 0;
	const int nCount = pProps->SurfacePropCount();
	for ( int i = 0; i < nCount; i++ )
	{
		const char *pName = pProps->GetPropName( i );
		if ( pName )
			sink += strlen( pName ) + pProps->GetSurfaceIndex( pName );
		surfacedata_t *pData = pProps->GetSurfaceData( i );
		if ( pData )
		{
			const unsigned short *pSounds = reinterpret_cast< const unsigned short * >( &pData->sounds );
			for ( size_t s = 0; s < sizeof( pData->sounds ) / sizeof( unsigned short ); s++ )
			{
				const char *pSound = pProps->GetString( pSounds[ s ] );
				if ( pSound )
					sink += strlen( pSound );
			}
		}
		surfacephysicsparams_t params;
		pProps->GetPhysicsParameters( i, &params );
		float density, thickness, friction, elasticity;
		pProps->GetPhysicsProperties( i, &density, &thickness, &friction, &elasticity );
	}
	(void)sink;
	return 0;
}
