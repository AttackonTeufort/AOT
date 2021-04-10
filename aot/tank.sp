/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public void Hook_TankSpawned(int iTank)
{
	g_iBotsTanksSpawned++;
}

public Action Hook_TankDamaged(int iVictim, int &iAttacker, int &iInflictor, float &flDamage, int &iDamageType, int &iWeapon, float flDamageForce[3], float flDamagePosition[3], int iDamageCustom)
{
	if (!IsValidClient(iAttacker) || IsFakeClient(iAttacker) || GetClientTeam(iAttacker) != TEAM_HUMANS)
	{
		flDamage *= 0.0;
		return Plugin_Changed;
	}
	
	return Plugin_Continue;
}