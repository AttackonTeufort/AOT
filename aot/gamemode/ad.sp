/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock void AOT_ADResetPoints()
{
	if (g_bIsAD())
	{
		if (g_iTotalStages == 1 || (g_iTotalStages > 1 && g_iCurrentStage == 1))
		{
			int iCP = -1;
			while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
			{
				int iDefaultOwner = GetEntProp(iCP, Prop_Data, "m_iDefaultOwner");
				SetVariantInt(iDefaultOwner);
				AcceptEntityInput(iCP, "SetOwner", 0, 0);
				
				PrintToServer("%s AD point %i has been reset.", LOG_TAG, iCP);
				
				// g_iCPCapped = -1;
				// g_iCPCapping = -1;
			}
			
			CreateTimer(1.0, AOT_RestorePointSkins, _, TIMER_FLAG_NO_MAPCHANGE);
		}
	}
}

public Action AOT_ADCapWarning(Handle hTimer)
{
	if (g_bIsAD() && g_bADCapping)
	{
		EmitSoundToAll(SND_CAPPINGALERT);
	}
}