// Fuzzes the VPhysics KeyValues text parser: the text tail of a model's .phy file (solid, fluid,
// ragdollconstraint, materialtable, editparams/collisionrules blocks) and vehicle scripts, as the
// engine feeds them through IPhysicsCollision::VPhysicsKeyParserCreate and IVPhysicsKeyParser::Parse*.
// Reaches vjolt_parse.cpp (HeaderlessKVBufferToKeyValues, the fallback KV of upstream d75827b05e)
// and vjolt_keyvalues_schema.cpp. The parser is not null-checked, matching the engine's callers.
#include "vjolt_fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput( const uint8_t *data, size_t size )
{
	VJoltFuzzInterfaces &vj = VJoltFuzzGet();
	// The engine hands the parser a NUL-terminated C string.
	const std::string text( reinterpret_cast< const char * >( data ), size );

	VJoltFuzzKeyHandler handler;
	IVPhysicsKeyParser *pParser = vj.pCollision->VPhysicsKeyParserCreate( text.c_str() );
	while ( !pParser->Finished() )
	{
		const char *pBlock = pParser->GetCurrentBlockName();
		if ( !V_stricmp( pBlock, "solid" ) )
		{
			solid_t solid;
			memset( &solid, 0, sizeof( solid ) );
			pParser->ParseSolid( &solid, &handler );
		}
		else if ( !V_stricmp( pBlock, "fluid" ) )
		{
			fluid_t fluid;
			memset( &fluid, 0, sizeof( fluid ) );
			pParser->ParseFluid( &fluid, &handler );
		}
		else if ( !V_stricmp( pBlock, "ragdollconstraint" ) )
		{
			constraint_ragdollparams_t constraint;
			memset( &constraint, 0, sizeof( constraint ) );
			pParser->ParseRagdollConstraint( &constraint, &handler );
		}
		else if ( !V_stricmp( pBlock, "vehicle" ) )
		{
			vehicleparams_t vehicle;
			memset( &vehicle, 0, sizeof( vehicle ) );
			pParser->ParseVehicle( &vehicle, nullptr );
		}
		else if ( !V_stricmp( pBlock, "materialtable" ) )
		{
			// The engine passes a 128-entry table (studio model material remap).
			int table[ 128 ];
			memset( table, 0, sizeof( table ) );
			pParser->ParseSurfaceTable( table, &handler );
		}
		else if ( !V_stricmp( pBlock, "editparams" ) || !V_stricmp( pBlock, "collisionrules" ) ||
			!V_stricmp( pBlock, "animatedfriction" ) || !V_stricmp( pBlock, "break" ) )
		{
			char custom[ 256 ];
			pParser->ParseCustom( custom, &handler );
		}
		else
		{
			pParser->SkipBlock();
		}
	}
	vj.pCollision->VPhysicsKeyParserDestroy( pParser );
	return 0;
}
