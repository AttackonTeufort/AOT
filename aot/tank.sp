/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Event_TankHurt(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	// int iTank = GetEventInt(hEvent, "entindex");
	int iAttacker = GetClientOfUserId(GetEventInt(hEvent, "attacker_player"));
	int iDamage = GetEventInt(hEvent, "damageamount");
	
	if (!IsValidClient(iAttacker) || IsFakeClient(iAttacker) || GetClientTeam(iAttacker) != TEAM_HUMANS)
	{
		iDamage *= 0;
		return Plugin_Changed;
	}
	
	return Plugin_Continue;
}