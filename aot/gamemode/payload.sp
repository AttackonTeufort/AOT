/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock int AOT_PLGetTrainWatcher()
{
	if (g_bIsPL())
	{
		int iTrain = -1;
		while ((iTrain = FindEntityByClassname(iTrain, "team_train_watcher")) != -1)
		{
			return iTrain;
		}
	}
	
	return -1;
}

stock float AOT_PLGetCurrentProgress()
{
	int iTrain = AOT_PLGetTrainWatcher();
	if (IsValidEntity(iTrain))
		return GetEntPropFloat(iTrain, Prop_Send, "m_flTotalProgress");
		
	return -1.0;
}

public void AOT_PLSetPayloadProgress(float flProgress)
{
	int iTrain = AOT_PLGetTrainWatcher();
	if (IsValidEntity(iTrain))
		SetEntPropFloat(iTrain, Prop_Send, "m_flTotalProgress", flProgress);
}

stock void AOT_PLRollBack()
{
	if (g_bIsPL())
	{
		int iCart = -1;
		while ((iCart = FindEntityByClassname(iCart, "func_tracktrain")) != -1)
		{
			AcceptEntityInput(iCart, "Reverse");
			// AcceptEntityInput(iCart, "StartBackward");
			SetVariantFloat(-50000.0);
			AcceptEntityInput(iCart, "SetSpeedDir");
			SetVariantFloat(-50000.0);
			AcceptEntityInput(iCart, "SetSpeedDirAccel");
		
			// AOT_PLSetPayloadProgress(g_flPayload_Checkpoint);
		
			PrintToServer("%s Payload speed has been set to -50000.00.", LOG_TAG);
			CreateTimer(40.0, Timer_PLResetSpeed, GetEntPropFloat(iCart, Prop_Data, "m_flSpeed"), TIMER_FLAG_NO_MAPCHANGE);
			
			// int iPreviousCP = AOT_GetPreviousCP();
			// if (IsValidEntity(iPreviousCP))
			// {
			// 	float flPos[3];
			// 	GetEntPropVector(iPreviousCP, Prop_Send, "m_vecOrigin", flPos);
				
			// 	TeleportEntity(iCart, flPos, NULL_VECTOR, NULL_VECTOR);
			// 	ShowGameMessage("The payload is rolling back to the previous checkpoint", "ico_notify_flag_home_alt", 5.0);
				
			// 	LogMessage("%s The cart (%i) is teleported back to the previous checkpoint (%i).", LOG_TAG, iCart, iPreviousCP);
			// }
			
			// else
			// {
			// 	LogMessage("%s Failed to locate the previous checkpoint.", LOG_TAG);
			// }
		}
	}
}

public Action Timer_PLResetSpeed(Handle hTimer, float flSpeed)
{
	if (g_bIsPL())
	{
		int iCart = -1;
		while ((iCart = FindEntityByClassname(iCart, "func_tracktrain")) != -1)
		{
			AcceptEntityInput(iCart, "Reverse");
			SetVariantFloat(0.0);
			AcceptEntityInput(iCart, "SetSpeedDir");
			SetVariantFloat(0.0);
			AcceptEntityInput(iCart, "SetSpeedDirAccel");
			
			PrintToServer("%s Payload speed has been reverted to %.2f.", LOG_TAG, flSpeed);
		}
	}
}