

#if defined _roundreport_included_
  #endinput
#endif
#define _roundreport_included_

enum ReportIcons
{
	RI_Application = 0,
	RI_Clock,
	RI_Star,
	RI_Emoticon_Unhappy,
	RI_Exclamation,
	RI_Tick,
	RI_Error
};

/**
 * Sends in a message to the round report website.
 *
 * @param client				Icon index.
 * @param message				Message to forward to the website.
 *
 */
native bool:RR_ReportMessage(ReportIcons:index, String:message[]);


public SharedPlugin:__pl_roundreport = 
{
	name = "roundreport",
	file = "roundreport.smx",
#if defined REQUIRE_PLUGIN
	required = 1,
#else
	required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public __pl_roundreport_SetNTVOptional()
{
	MarkNativeAsOptional("CusWepsTF_GetClientWeapon");
}
#endif