#if defined _juggernaut_included
	#endinput
#endif
#define _juggernaut_included

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * @return				Userid of the current Juggernaut. -1 on failure.
 **/
native GetJuggernautUserId(iClient);

public SharedPlugin:__pl_juggernaut = 
{
	name = "juggernaut",
	file = "juggernaut.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#if !defined REQUIRE_PLUGIN
public __pl_juggernaut_SetNTVOptional()
{
	MarkNativeAsOptional("GetJuggernautUserId");
}
#endif