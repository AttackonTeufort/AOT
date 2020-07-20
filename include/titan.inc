#if defined _titan_included
 #endinput
#endif
#define _titan_included

/**
 * Progress a Titan Law module
 *
 * @param iClient		Client Index
 * @param iClient2		Client2 Index
 * @param sModuleCode	Module Code
 * @param iPoints		Points to Award
 * @param iAdditional	Additional Parameters
 * @return				True if the law passed, false if not.
 */
native bool Law_Progress(int iClient, int iClient2, char[] sModuleCode, int iPoints = 1, int iAdditional = -1);

public SharedPlugin:__pl_titan =
{
	name = "titan",
	file = "core.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};