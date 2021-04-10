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

public Action Timer_CheckTanks(Handle hTimer)
{
	int
		iTank = -1,
		iTankCount = 0;
		
	while ((iTank = FindEntityByClassname(iTank, "tank_boss")) != -1)
	{
		iTankCount++;
	}
	
	PrintToServer("%s Current tank count: %i", LOG_TAG, iTankCount);
	if (iTankCount == 0)
	{
		int iCart = -1;
		while ((iCart = FindEntityByClassname(iCart, "func_tracktrain")) != -1)
		{
			SetEntProp(iCart, Prop_Send, "m_nSolidType", 1);
			
			SetVariantFloat(0.0);
			AcceptEntityInput(iCart, "SetSpeedDir");
			
			PrintToServer("%s Reset payload cart (%i) speed to 0.0", LOG_TAG, iCart);
		}
	}
}