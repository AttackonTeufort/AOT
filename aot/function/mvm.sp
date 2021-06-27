/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public void AOT_AvoidCrash()
{
	PrintToServer("%s Cleaning bots..", LOG_TAG);
	for (int i = 1; i <= 2048; i++)
	{
		if (IsValidEntity(i))
		{
			if (IsValidClient(i) && 1 <= i <= MaxClients)
			{
				if (SDKCall(g_hSDKGetMyNextBotPointer, i) != Address_Null)
				{
					KickClient(i);
				}
			}
		}
	}
	
	SetConVarInt(FindConVar("tf_bot_quota"), 0);
}

public void Client_SetUpgrading(int iClient, bool bStart)
{
	if (bStart)
	{
		if (FindConVar("uberupgrades_version") != INVALID_HANDLE)
		{
			FakeClientCommand(iClient, "sm_buy");
		}
		
		else
		{
			GetClientEyeAngles(iClient, g_flUpgradingAngle[iClient]);
			SetEntProp(iClient, Prop_Send, "m_bInUpgradeZone", 1);
		}
	}
	
	else
	{
		g_bUpgrading[iClient] = false;
		SetEntProp(iClient, Prop_Send, "m_bInUpgradeZone", 0);
	}
}

public void Client_RefundUpgrades(int iClient)
{
	KeyValues kvRespec = new KeyValues("MVM_Respec");
	bool inUpgradeZone = view_as<bool>(GetEntProp(iClient, Prop_Send, "m_bInUpgradeZone"));
	
	if (!inUpgradeZone)
		SetEntProp(iClient, Prop_Send, "m_bInUpgradeZone", 1);
		
	FakeClientCommandKeyValues(iClient, kvRespec);
	if (!inUpgradeZone)
		SetEntProp(iClient, Prop_Send, "m_bInUpgradeZone", 0);
		
	delete kvRespec;
}

public void MvM_JumpToWave(int iWave)
{
	g_iOldFlags = GetCommandFlags("tf_mvm_jump_to_wave");
	SetCommandFlags("tf_mvm_jump_to_wave", g_iOldFlags & ~FCVAR_CHEAT);

	ServerCommand("tf_mvm_jump_to_wave %i", iWave);
	CreateTimer(0.25, Timer_ResetCheatFlag, _, _);
}

public void MvM_WipeCredits()
{
	for (int i = 0; i < sizeof(g_sCredits); i++)
	{
		int iCash = -1;
		while ((iCash = FindEntityByClassname(iCash, g_sCredits[i])) != -1)
		{
			AcceptEntityInput(iCash, "Kill");
		}
	}
}

public void Trace_CheckCreditTouch(int iEntity, int iCurrency)
{
	float
		flOrigin[3],
		flMins[3],
		flMaxs[3];
		
	GetEntPropVector(iCurrency, Prop_Data, "m_vecAbsOrigin", flOrigin);
	GetEntPropVector(iCurrency, Prop_Data, "m_vecMins", flMins);
	GetEntPropVector(iCurrency, Prop_Data, "m_vecMaxs", flMaxs);
	
	Handle hTrace = TR_ClipRayHullToEntityEx(flOrigin, flOrigin, flMins, flMaxs, MASK_ALL, iEntity);
	if (TR_DidHit(hTrace))
	{
		char sClassname[64];
		GetEntityClassname(iEntity, sClassname, sizeof(sClassname));
		
		if (StrEqual(sClassname, "func_respawnroom", false))
		{
			PrintToServer("%s Teleported currency pack (%i) to random player.", LOG_TAG, iCurrency);
			TeleportCurrencyToRandomPlayer(iCurrency);
		}
	}
	
	delete hTrace;
}

public Action Timer_ResetCheatFlag(Handle hTimer)
{
	SetCommandFlags("tf_mvm_jump_to_wave", g_iOldFlags);
}