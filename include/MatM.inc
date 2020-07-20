//Murder at the Mannor include file.

enum MatMClass
{
	MatMClass_Unknown = 	0,
	MatMClass_Innocent = 	1,
	MatMClass_Traitor = 	2,
	MatMClass_Detective = 	3
};

#if defined _MATM_included
 #endinput
#endif
#define _MATM_included

/**
 * Gets MatMClass of client
 *
 * @return		    	Clinet index to check. If client is invalid, returns MatMClass_Unknown
 */
native MatMClass:MatM_GetClass( client );

public SharedPlugin:__pl_MatM =
{
	name = "MatM",
	file = "MatM.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public __pl_MatM_SetNTVOptional()
{
	MarkNativeAsOptional("MatM_GetClass");
}
#endif
