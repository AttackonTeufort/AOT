/**
 * Enable melee-only mode
 * @param active    Boolean, turn on or off
 */
native ForceMeleeMode(bool:active);

#if !defined REQUIRE_PLUGIN
public __pl_meleemode_SetNTVOptional() {
	MarkNativeAsOptional("ForceMeleeMode");
}
#endif

/**
 * Do not edit below this line!
 */
public SharedPlugin:__pl_meleemode = {
	name = "meleemode",
	file = "meleemode.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};
