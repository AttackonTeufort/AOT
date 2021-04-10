/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Command_SupplyDrop(int iClient, int iArgs)
{
	AOT_CreateSupplyDrop(iClient);
	return Plugin_Handled;
}

public Action AOT_CreateSupplyDrop(int iClient)
{
	if (IsValidClient(iClient) && IsPlayerAlive(iClient))
	{
		float flPos[3];
		if (!SetTeleportEndPoint(iClient, flPos))
		{
			return Plugin_Handled;
		}
		
		float flHit[3];
		TR_TraceRay(flPos, view_as<float>({-90.0, 0.0, 0.0}), MASK_PLAYERSOLID, RayType_Infinite);
		TR_GetEndPosition(flHit);
		
		float flDistance = GetVectorDistance(flPos, flHit);
		if (flDistance >= 200.0)
		{
			float flAng[3];
			flAng[1] = GetRandomFloat(0.0, 360.0);
			flHit[2] -= 100.0;
			
			CreateSupplyDrop(flHit, flAng);
			ShowParticle(flPos, "smoke_marker", 5.0);
		}
	}
	
	return Plugin_Handled;
}

stock void CreateSupplyDrop(float flPos[3], float flAng[3])
{
	flPos[2] += 20.0;
	int iParent = CreateEntityByName("prop_physics_multiplayer");
	char strName[64];
	Format(strName, sizeof(strName), "SupplyDrop%i", iParent);
	DispatchKeyValue(iParent, "targetname", strName);
	DispatchKeyValueVector(iParent, "origin", flPos);
	DispatchKeyValueVector(iParent, "angles", flAng);
	DispatchKeyValue(iParent, "model", MDL_CRATE1);
	DispatchKeyValue(iParent, "massScale", "0.01");
	DispatchKeyValue(iParent, "gravity", "0.0");
	DispatchSpawn(iParent);
	SetEntityRenderMode(iParent, RENDER_TRANSCOLOR);
	SetEntityRenderColor(iParent, 0, 0, 0, 0);
	flPos[2] -= 20.0;
	
	SDKHook(iParent, SDKHook_OnTakeDamage, Hook_OnCrateDamaged);
	
	int iCrate = CreateEntityByName("prop_dynamic_override");
	DispatchKeyValueVector(iCrate, "origin", flPos);
	DispatchKeyValueVector(iCrate, "angles", flAng);
	DispatchKeyValue(iCrate, "model", MDL_CRATE2);
	DispatchSpawn(iCrate);
	
	flPos[2] -= 55.0;
	flPos[0] += 30.0;
	
	int iChute = CreateEntityByName("prop_dynamic_override");
	DispatchKeyValueVector(iChute, "origin", flPos);
	DispatchKeyValue(iChute, "modelscale", "2.0");
	DispatchKeyValue(iChute, "model", MDL_PARACHUTE);
	DispatchSpawn(iChute);
	
	int iUpright = CreateEntityByName("phys_keepupright");
	DispatchKeyValueVector(iUpright, "origin", flPos);
	DispatchKeyValue(iUpright, "attach1", strName);
	DispatchKeyValue(iUpright, "angularlimit", "45");
	DispatchSpawn(iUpright);
	
	SetEntPropEnt(iParent, Prop_Send, "m_hEffectEntity", iChute);
	SetEntPropEnt(iChute, Prop_Send, "m_hEffectEntity", iCrate);
	
	SetVariantString("!activator");
	AcceptEntityInput(iUpright, "SetParent", iParent);
	
	ActivateEntity(iUpright);
	
	SetVariantString("!activator");
	AcceptEntityInput(iChute, "SetParent", iParent);
	
	SetVariantString("!activator");
	AcceptEntityInput(iCrate, "SetParent", iParent);
	
	SetVariantString("deploy");
	AcceptEntityInput(iChute, "SetAnimation");
	
	SetVariantString("OnUser1 !self:SetAnimation:deploy_idle:0.5:1");
	AcceptEntityInput(iChute, "AddOutput");
	AcceptEntityInput(iChute, "FireUser1");
}

public Action Hook_OnCrateDamaged(int iVictim, int &iAttacker, int &iInflictor, float &flDamage, int &iDamageType, int &iWeapon, float flDamageForce[3], float flDamagePosition[3])
{
	float flPos[3];
	GetEntPropVector(iVictim, Prop_Send, "m_vecOrigin", flPos);
	AcceptEntityInput(iVictim, "KillHierarchy");
	
	switch (GetRandomInt(1, 3))
	{
		case 1:
		{
			char sAmmoType[32];
			switch (GetRandomInt(1, 3))
			{
				case 1: Format(sAmmoType, sizeof(sAmmoType), "item_ammopack_small");
				case 2: Format(sAmmoType, sizeof(sAmmoType), "item_ammopack_medium");
				case 3: Format(sAmmoType, sizeof(sAmmoType), "item_ammopack_full");
			}
			PrintToServer("%s Spawning ammo pack (%s)", LOG_TAG, sAmmoType);
			
			int iAmmoPack = CreateEntityByName(sAmmoType);
			DispatchKeyValue(iAmmoPack, "OnPlayerTouch", "!self,Kill,,0,-1");
			
			SetVariantString("OnUser1 !self:Kill::30.0:1");
			AcceptEntityInput(iAmmoPack, "AddOutput");
			AcceptEntityInput(iAmmoPack, "FireUser1");
			
			if (DispatchSpawn(iAmmoPack))
			{
				SetEntProp(iAmmoPack, Prop_Send, "m_iTeamNum", 0, 4);
				TeleportEntity(iAmmoPack, flPos, NULL_VECTOR, NULL_VECTOR);
				// FindNearestGround(iAmmoPack);
			}
		}
		
		case 2:
		{
			char sHealthType[32];
			switch (GetRandomInt(1, 3))
			{
				case 1: Format(sHealthType, sizeof(sHealthType), "item_healthkit_small");
				case 2: Format(sHealthType, sizeof(sHealthType), "item_healthkit_medium");
				case 3: Format(sHealthType, sizeof(sHealthType), "item_healthkit_full");
			}
			PrintToServer("%s Spawning health pack (%s)", LOG_TAG, sHealthType);
			
			int iHealthPack = CreateEntityByName(sHealthType);
			DispatchKeyValue(iHealthPack, "OnPlayerTouch", "!self,Kill,,0,-1");
			
			SetVariantString("OnUser1 !self:Kill::30.0:1");
			AcceptEntityInput(iHealthPack, "AddOutput");
			AcceptEntityInput(iHealthPack, "FireUser1");
			
			if (DispatchSpawn(iHealthPack))
			{
				SetEntProp(iHealthPack, Prop_Send, "m_iTeamNum", 0, 4);
				TeleportEntity(iHealthPack, flPos, NULL_VECTOR, NULL_VECTOR);
				// FindNearestGround(iHealthPack);
				EmitSoundToAll("items/spawn_item.wav", iHealthPack, _, _, _, 0.75);
			}
		}
		
		case 3:
		{
			int iCash = CreateEntityByName("item_currencypack_small");
			
			SetVariantString("OnUser1 !self:Kill::30.0:1");
			AcceptEntityInput(iCash, "AddOutput");
			AcceptEntityInput(iCash, "FireUser1");
			
			if (DispatchSpawn(iCash))
			{
				TeleportEntity(iCash, flPos, NULL_VECTOR, NULL_VECTOR);
				// FindNearestGround(iCash);
			}
		}
	}
}

public void ShowParticle(float pos[3], char[] particlename, float time)
{
	int particle = CreateEntityByName("info_particle_system");
	DispatchKeyValueVector(particle, "origin", pos);
	DispatchKeyValue(particle, "effect_name", particlename);
	AcceptEntityInput(particle, "start");
	ActivateEntity(particle);
	
	char strUser1[PLATFORM_MAX_PATH];
	Format(strUser1, PLATFORM_MAX_PATH, "OnUser1 !self:Kill::%f:1", time);
	SetVariantString(strUser1);
	AcceptEntityInput(particle, "AddOutput");
	AcceptEntityInput(particle, "FireUser1");
}

public bool TraceFilterClients(int entity, int contentsMask, any data)
{
	return entity == 0;
}

stock bool SetTeleportEndPoint(int iClient, float flPosition[3])
{
	float vAngles[3];
	float vOrigin[3];
	float vBuffer[3];
	float vStart[3];
	float flDistance;
	
	GetClientEyePosition(iClient, vOrigin);
	GetClientEyeAngles(iClient, vAngles);
	
    // get endpoint for teleport
	Handle hTrace = TR_TraceRayFilterEx(vOrigin, vAngles, MASK_SHOT, RayType_Infinite, TraceEntityFilterPlayer);
	if (TR_DidHit(hTrace))
	{
   	 	TR_GetEndPosition(vStart, hTrace);
		
		GetVectorDistance(vOrigin, vStart, false);
		flDistance = -35.0;
   	 	GetAngleVectors(vAngles, vBuffer, NULL_VECTOR, NULL_VECTOR);
		
		flPosition[0] = vStart[0] + (vBuffer[0] * flDistance);
		flPosition[1] = vStart[1] + (vBuffer[1] * flDistance);
		flPosition[2] = vStart[2] + (vBuffer[2] * flDistance);
	}
	
	else
	{
		CloseHandle(hTrace);
		return false;
	}
	
	CloseHandle(hTrace);
	return true;
}

public bool TraceEntityFilterPlayer(int iEntity, int iContentsMask)
{
	return iEntity > GetMaxClients() || !iEntity;
}