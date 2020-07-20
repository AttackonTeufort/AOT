#include <sourcemod>
#include <sdktools>
#include <tf2>
#include <tf2_stocks>
#include <morecolors>
#include <clientprefs>
#include <sdkhooks>
#include <tf2items>
#include <updater>

#define ARRAY_ENTITY 	0
#define ARRAY_TYPE 	1

#define BARREL "models/props_farm/wooden_barrel.mdl"
#define BARREL_GIB1 "models/props_farm/gibs/wooden_barrel_break02.mdl"
#define BARREL_GIB2 "models/props_farm/gibs/wooden_barrel_chunk01.mdl"
#define BARREL_GIB3 "models/props_farm/gibs/wooden_barrel_chunk02.mdl"
#define BARREL_GIB4 "models/props_farm/gibs/wooden_barrel_chunk03.mdl"
#define BARREL_GIB5 "models/props_farm/gibs/wooden_barrel_chunk04.mdl"
#define SMALL_EXPLOSION "spirites/zerogxplode.spr"
#define SENTRY_ROCKET "models/buildables/sentry3_rockets.mdl"
#define BOMB "models/props_td/atom_bomb.mdl"
#define LIGHTNING "sprites/lgtning.vmt"
#define STEAM "sprites/steam1.vmt"
#define EXPLOSION "ambient/explosions/explode_9.wav"


#define MDL_THROW_SAPPER "models/weapons/w_models/w_sapper.mdl"
#define SOUND_BOOT "weapons/weapon_crit_charged_on.wav"
#define SOUND_SAPPER_REMOVED "weapons/sapper_removed.wav"
#define SOUND_SAPPER_THROW "weapons/knife_swing.wav"
#define SOUND_SAPPER_NOISE "weapons/sapper_timer.wav"
#define SOUND_SAPPER_NOISE2 "player/invulnerable_off.wav"
#define SOUND_SAPPER_PLANT "weapons/sapper_plant.wav"
#define EFFECT_TRAIL_RED "stunballtrail_red_crit"
#define EFFECT_TRAIL_BLU "stunballtrail_blue_crit"
#define EFFECT_CORE_FLASH "sapper_coreflash"
#define EFFECT_DEBRIS "sapper_debris"
#define EFFECT_FLASH "sapper_flash"
#define EFFECT_FLASHUP "sapper_flashup"
#define EFFECT_FLYINGEMBERS "sapper_flyingembers"
#define EFFECT_SMOKE "sapper_smoke"
#define EFFECT_SENTRY_FX "sapper_sentry1_fx"
#define EFFECT_SENTRY_SPARKS1 "sapper_sentry1_sparks1"
#define EFFECT_SENTRY_SPARKS2 "sapper_sentry1_sparks2"
#define SPRITE_ELECTRIC_WAVE "sprites/laser.vmt"
#define MAX_TARGET_BUILDING 10

#define HEADBONK1 "vo/scout_StunBallHit02.wav"
#define HEADBONK2 "vo/scout_StunBallHit03.wav"
#define HEADBONK3 "vo/scout_StunBallHit04.wav"

#define BOOM1 "vo/soldier_KaBoomAlts01.wav"
#define BOOM2 "vo/soldier_KaBoomAlts02.wav"
#define BOOM3 "vo/soldier_KaBoomAlts03.wav"

#define HYPER "vo/heavy_SpecialWeapon01.wav"

#define UPDATE_URL "http://arcreflex.frigyd.info/takdl/ppupdate.txt"

new bool:Enabled;
new g_EffectSprite;

new g_CalCharge[MAXPLAYERS + 1];

new weapon2[MAXPLAYERS + 1];
new g_Count[MAXPLAYERS + 1];
new isStunned[MAXPLAYERS + 1];
new g_ExplodeArrowsOn[MAXPLAYERS + 1];
new g_projArrowOn[MAXPLAYERS + 1];
new g_projRocketOn[MAXPLAYERS + 1];
new g_BoomClicked[MAXPLAYERS + 1];
new g_activeSentry[MAXPLAYERS + 1];
new g_mSentry[MAXPLAYERS + 1];
new g_DmgSpy[MAXPLAYERS + 1];
new iFOVDeathCheck[MAXPLAYERS + 1];
new g_FOVT[MAXPLAYERS + 1];
new g_ShieldModel[MAXPLAYERS + 1];
new g_SapperModel[MAXPLAYERS + 1];
new g_TargetBuilding[MAXPLAYERS+1][MAX_TARGET_BUILDING];
new g_SoundCount[MAX_TARGET_BUILDING];
new g_class[MAXPLAYERS + 1];
new g_abilitynum[MAXPLAYERS + 1];

enum
{
	Points,
	Disguise,//1
	Slap,//2
	Hyper,//3
	Blasting,//4
	Stun,//5
	Speed,//6
	Tracer,//7
	ExplodeArrows,//8
	projArrow,//9
	projRocket,//10
	projBall,//11
	Boom,//12
	Karma,//13
	Charge,//14
	Dmg,//15
	Drug,//16
	Light,//17
	Shield,//18
	Sapper,//19
	Napalm, //=20 total = 21
	g_List
}

new g_Abilities[MAXPLAYERS + 1][g_List];
new Handle:g_Cookies[g_List];
new Handle:g_Price[g_List];
new g_Disable[g_List];
new String:g_DisabledName[g_List][PLATFORM_MAX_PATH];

//others
new g_hPrice[MAXPLAYERS + 1];
new g_hPriceCheck[MAXPLAYERS + 1];

//convar handles
new Handle:Version = INVALID_HANDLE;
new Handle:cvarEnabled = INVALID_HANDLE;
new Handle:cvarSentryTime = INVALID_HANDLE;
new Handle:cvarSpeed = INVALID_HANDLE;
new Handle:cvarPyroPushForce = INVALID_HANDLE;
new Handle:cvarBonkDuration = INVALID_HANDLE;
new Handle:cvarTracerDuration = INVALID_HANDLE;
new Handle:cvarExplosiveDamage = INVALID_HANDLE;
new Handle:cvarExplosiveRadius = INVALID_HANDLE;
new Handle:cvarBoomDamage = INVALID_HANDLE;
new Handle:cvarBoomRadius = INVALID_HANDLE;
new Handle:cvarTimerAd = INVALID_HANDLE;
new Handle:cvarLightDmg = INVALID_HANDLE;
new Handle:cvarLightRadius = INVALID_HANDLE;
new Handle:cvarSapRadius = INVALID_HANDLE;


//other handles
new Handle:hHudText = INVALID_HANDLE;
new Handle:hHudCharge = INVALID_HANDLE;
new Handle:hHudCosts = INVALID_HANDLE;
new Handle:g_TimerFOV = INVALID_HANDLE;
new Handle:g_hArrayHoming = INVALID_HANDLE;
new Handle:PointKill = INVALID_HANDLE;
new Handle:HSPointKill = INVALID_HANDLE;
new Handle:PointAssist = INVALID_HANDLE;
new Handle:disabledAbilities = INVALID_HANDLE;
new Handle:g_TimerAd = INVALID_HANDLE;
new Handle:cvarTimerPoints = INVALID_HANDLE;
new Handle:cvarTimerPoints2 = INVALID_HANDLE;
new Handle:g_TimerPoints = INVALID_HANDLE;
new Handle:tTimerLoop = INVALID_HANDLE;
new Handle:tTimerSap = INVALID_HANDLE;

enum g_eProjectiles
{
	PROJECTILE_ROCKET=0,
	PROJECTILE_ARROW,
	PROJECTILE_FLARE,
	PROJECTILE_STUN_BALL
};

stock HUDCosts(Handle:Price, client)
{
	g_hPrice[client] = GetConVarInt(Price);
	g_hPriceCheck[client] = 1;
}

stock SetChargeMeter(client, Float:flChargeMeter = 100.0)
{
	SetEntPropFloat(client, Prop_Send, "m_flChargeMeter", flChargeMeter);
}

//Not yet implemented...
stock SetChargeLevel(client, Float:flChargeLevel = 100.0)
{
	SetEntPropFloat(client, Prop_Send, "m_flChargeLevel", flChargeLevel);
}

stock resetHUD(client)
{
	SetHudTextParams(-0.90, 0.38, 0.1, 255, 0, 0, 255);
	ShowSyncHudText(client, hHudCosts, "");
}

stock LoadDisabledNames()
{
	g_DisabledName[1] = "disguise";
	g_DisabledName[2] = "slapping";
	g_DisabledName[3] = "hyper";
	g_DisabledName[4] = "blasting";
	g_DisabledName[5] = "bonk";
	g_DisabledName[6] = "speed";
	g_DisabledName[7] = "tracer";
	g_DisabledName[8] = "explosivearrows";
	g_DisabledName[9] = "homearrows";
	g_DisabledName[10] = "homerockets";
	g_DisabledName[11] = "homeball";
	g_DisabledName[12] = "boom";
	g_DisabledName[13] = "karma";
	g_DisabledName[14] = "charger";
	g_DisabledName[15] = "fiftycal";
	g_DisabledName[16] = "drug";
	g_DisabledName[17] = "lightning";
	g_DisabledName[18] = "shield";
	g_DisabledName[19] = "sapper";
	g_DisabledName[20] = "napalm";
}

stock LoadDisabledAbilities()
{
	new String:disabled[255];
	GetConVarString(disabledAbilities, disabled, sizeof(disabled));
	for (int i = 1; i < g_List; i++)
	{
		g_Disable[i] = 0;
		if (StrContains(disabled, g_DisabledName[i], false) != -1)
		{
			g_Disable[i] = 1;
		}
	}
}

stock GetClosestTarget(entity, owner)
{
	new Float:TargetDistance = 0.0;
	new ClosestTarget = 0;
	for (int i = 1; i <= MaxClients; i++) 
	{
		if(!IsClientConnected(i) || !IsPlayerAlive(i) || i == owner || (GetClientTeam(owner) == GetClientTeam(i))) continue;
		new Float:EntityLocation[3], Float:TargetLocation[3];
		GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", EntityLocation);
		GetClientAbsOrigin(i, TargetLocation);
		
		new Float:distance = GetVectorDistance(EntityLocation, TargetLocation);
		if (TargetDistance)
		{
			if (distance < TargetDistance) 
			{
				ClosestTarget = i;
				TargetDistance = distance;			
			}
		}
		else
		{
			ClosestTarget = i;
			TargetDistance = distance;
		}
	}
	return ClosestTarget;
}

stock ChargeNow(i)
{
	if(!IsPlayerAlive(i)) return;
	if (TF2_GetPlayerClass(i) == TFClass_Spy && g_Abilities[i][Dmg] == 1
	&& g_Disable[Dmg] == 0)
	{
		if((GetEntityFlags(i) & FL_DUCKING) 
		&& (GetEntityFlags(i) & FL_ONGROUND) 
		&& !(GetEntityFlags(i) & FL_INWATER))
		{
			if (g_CalCharge[i] > 100)
			{
				g_CalCharge[i] = 100;
			}
			else if (g_CalCharge[i] < 100)
			{
				g_CalCharge[i] += 1;
			}
		}
		else
		{
			if (g_CalCharge[i] < 0)
			{
				g_CalCharge[i] = 0;
			}
			else if (g_CalCharge[i] > 0)
			{
				g_CalCharge[i] -= 2;
			}
		}
		SetHudTextParams(-0.85, 0.09, 0.1, 255, 0, 0, 255);
		ShowSyncHudText(i, hHudCharge, "Charge: %d%", g_CalCharge[i]);
	}
	if (TF2_GetPlayerClass(i) == TFClass_Soldier && g_Abilities[i][projRocket] == 1
	&& g_Disable[projRocket] == 0)
	{
		if((GetEntityFlags(i) & FL_DUCKING) 
		&& (GetEntityFlags(i) & FL_ONGROUND) 
		&& !(GetEntityFlags(i) & FL_INWATER))
		{
			if (g_CalCharge[i] > 100)
			{
				g_CalCharge[i] = 100;
			}
			else if (g_CalCharge[i] < 100)
			{
				if (g_Abilities[i][projRocket] == 1) g_CalCharge[i] += 2;
			}
			else if (g_CalCharge[i] == 100)
			{
				if (g_Abilities[i][projRocket] == 1) g_projRocketOn[i] = 1;
			}
		}
		else
		{
			if (g_CalCharge[i] < 0)
			{
				g_CalCharge[i] = 0;
			}
			else if (g_CalCharge[i] > 0)
			{
				g_CalCharge[i] -= 2;
			}
			g_projRocketOn[i] = 0;
		}
		SetHudTextParams(-0.85, 0.09, 0.1, 255, 0, 0, 255);
		ShowSyncHudText(i, hHudCharge, "Charge: %d%", g_CalCharge[i]);
	}
	if (TF2_GetPlayerClass(i) == TFClass_Sniper 
	&& ((g_Abilities[i][projArrow] == 1 && g_Disable[projArrow] == 0)
	|| (g_Abilities[i][ExplodeArrows] == 1 && g_Disable[ExplodeArrows] == 0)))
	{
		if((GetEntityFlags(i) & FL_DUCKING) 
		&& (GetEntityFlags(i) & FL_ONGROUND) 
		&& !(GetEntityFlags(i) & FL_INWATER))
		{
			if (g_CalCharge[i] > 100)
			{
				g_CalCharge[i] = 100;
			}
			else if (g_CalCharge[i] < 100)
			{
				if (g_Abilities[i][projArrow] == 1) g_CalCharge[i] += 1;
				else if (g_Abilities[i][ExplodeArrows] == 1) g_CalCharge[i] += 1;
			}
			else if (g_CalCharge[i] == 100)
			{
				if (g_Abilities[i][projArrow] == 1) g_projArrowOn[i] = 1;
				else if (g_Abilities[i][ExplodeArrows] == 1) g_ExplodeArrowsOn[i] = 1;
			}
		}
		else
		{
			if (g_CalCharge[i] < 0)
			{
				g_CalCharge[i] = 0;
			}
			else if (g_CalCharge[i] > 0)
			{
				g_CalCharge[i] -= 2;
			}
			g_projArrowOn[i] = 0;
		}
		SetHudTextParams(-0.85, 0.09, 0.1, 255, 0, 0, 255);
		ShowSyncHudText(i, hHudCharge, "Charge: %d%", g_CalCharge[i]);
	}
}

stock ChargeNow2(i)
{
	if(!IsPlayerAlive(i)) return;
	if (TF2_GetPlayerClass(i) == TFClass_Scout && g_Abilities[i][Light] == 1
	&& g_Disable[Light] == 0)
	{
		if (g_CalCharge[i] > 100)
		{
			g_CalCharge[i] = 100;
		}
		else if (g_CalCharge[i] < 100)
		{
			g_CalCharge[i] += 1;
		}
		SetHudTextParams(-0.85, 0.09, 0.5, 255, 0, 0, 255);
		ShowSyncHudText(i, hHudCharge, "Charge: %d%", g_CalCharge[i]);
	}
	if (TF2_GetPlayerClass(i) == TFClass_Spy && g_Abilities[i][Sapper] == 1
	&& g_Disable[Sapper] == 0)
	{
		if (g_CalCharge[i] > 100)
		{
			g_CalCharge[i] = 100;
		}
		else if (g_CalCharge[i] < 100)
		{
			g_CalCharge[i] += 2;
		}
		SetHudTextParams(-0.85, 0.09, 0.5, 255, 0, 0, 255);
		ShowSyncHudText(i, hHudCharge, "Charge: %d%", g_CalCharge[i]);
	}
}

stock bool:ChangePlayerWeaponSlot(iClient, iSlot) 
{
    new iWeapon = GetPlayerWeaponSlot(iClient, iSlot);
    if (iWeapon > MaxClients) 
	{
        SetEntPropEnt(iClient, Prop_Send, "m_hActiveWeapon", iWeapon);
        return true;
    }
    return false;
}  

stock Strike(client)
{
	new Float:pos[3];
	GetEntPropVector(client, Prop_Data, "m_vecAbsOrigin", pos);
	for (int target = 1; target <= MaxClients; target++)
	{
		if (IsValidClient(target))
		{
			if (GetClientTeam(client) != GetClientTeam(target))
			{
				new Float:tpos[3];
				GetEntPropVector(target, Prop_Data, "m_vecAbsOrigin", tpos);
				if (GetVectorDistance(pos,tpos) <= GetConVarInt(cvarLightRadius))
				{
					tpos[2] -= 26;
					
					new randomx = GetRandomInt(-500, 500);
					new randomy = GetRandomInt(-500, 500);
					
					new Float:startpos[3];
					startpos[0] = tpos[0] + randomx;
					startpos[1] = tpos[1] + randomy;
					startpos[2] = tpos[2] + 800;
					
					new Float:dir[3] = {0.0, 0.0, 0.0};
					new color[4];
					if (GetClientTeam(client) == 2) 
					{
						color = {255, 0, 0, 255};
					}
					if (GetClientTeam(client) == 3) 
					{
						color = {0, 0, 255, 255};
					}

					TE_SetupBeamPoints(startpos, tpos, PrecacheModel(LIGHTNING), 0, 0, 0, 0.2, 20.0, 10.0, 0, 1.0, color, 3);
					TE_SendToAll();
					
					TE_SetupSparks(tpos, dir, 5000, 1000);
					TE_SendToAll();
					
					TE_SetupEnergySplash(tpos, dir, false);
					TE_SendToAll();
					
					TE_SetupSmoke(tpos, PrecacheModel(STEAM), 5.0, 10);
					TE_SendToAll();
					
					EmitAmbientSound(EXPLOSION, startpos, client, SNDLEVEL_RAIDSIREN);
					
					SetEntProp(target, Prop_Send, "m_iHealth", GetClientHealth(target) - GetConVarInt(cvarLightDmg));
					if (GetClientHealth(target) <= 0)
					{
						ForcePlayerSuicide(target);
					}
					g_CalCharge[client] = 0;
				}
			}
		}
	}
}

stock EnableDisguise(client)
{
	SetVariantString(BARREL);
	AcceptEntityInput(client, "SetCustomModel");
	SetVariantInt(1);
	AcceptEntityInput(client, "SetCustomModelRotates");

	SetVariantString("0 0 30");
	AcceptEntityInput(client, "SetCustomModelOffset");
	
	SetVariantInt(1);
	AcceptEntityInput(client, "SetForcedTauntCam");
	
	SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", GetConVarFloat(cvarSpeed));
	
	for (int i = 0; i < 3; i++)
	{
		new weaponIndex = GetPlayerWeaponSlot(client, i);
		if (weaponIndex != -1)
		{
			SetEntityRenderMode(weaponIndex, RENDER_TRANSCOLOR);
			SetEntityRenderColor(weaponIndex, _, _, _, 0);
		}
	}	

	new hideBody = -1;
	while ((hideBody = FindEntityByClassname(hideBody, "tf_ragdoll")) != -1)
	{
		new iOwner = GetEntProp(hideBody, Prop_Send, "m_iPlayerIndex");
		if (iOwner == client)
		{
			AcceptEntityInput(hideBody, "Kill");
		}
	}
	
	new removeHat = -1;
	while ((removeHat = FindEntityByClassname(removeHat, "tf_wearable")) != -1)
	{
		new i = GetEntPropEnt(removeHat, Prop_Send, "m_hOwnerEntity");
		if (i == client)
		{
			SetEntityRenderMode(removeHat, RENDER_TRANSCOLOR);
			SetEntityRenderColor(removeHat, _, _, _, 0);
		}
	}
	
	new removeCan = -1;
	while((removeCan = FindEntityByClassname(removeCan, "tf_powerup_bottle")) != -1)
	{
		new i = GetEntPropEnt(removeCan, Prop_Send, "m_hOwnerEntity");
		if (i == client)
		{
			SetEntityRenderMode(removeCan, RENDER_TRANSCOLOR);
			SetEntityRenderColor(removeCan, _, _, _, 0);
		}
	}
}

stock DisableDisguise(client)
{	
	SetVariantString("");
	AcceptEntityInput(client, "SetCustomModel");
	SetVariantInt(0);
	AcceptEntityInput(client, "SetCustomModelRotates");
	
	SetVariantInt(0);
	AcceptEntityInput(client, "SetForcedTauntCam");
	

	new gibModel = CreateEntityByName("prop_physics_override");
	if (IsValidEdict(gibModel))
	{
		SetEntityModel(gibModel, BARREL);
		DispatchSpawn(gibModel);
		new Float:pos[3];
		GetClientAbsOrigin(client, pos);
		pos[2] += 30.0;
		TeleportEntity(gibModel, pos, NULL_VECTOR, NULL_VECTOR);
		
		AcceptEntityInput(gibModel, "Break");
	}

	for (int i = 0; i < 3; i++)
	{
		new weaponIndex = GetPlayerWeaponSlot(client, i);
		if (weaponIndex != -1)
		{
			SetEntityRenderMode(weaponIndex, RENDER_TRANSCOLOR);
			SetEntityRenderColor(weaponIndex, 255, 255, 255, 255);
		}
	}		
	
	new addHat = -1;
	while ((addHat = FindEntityByClassname(addHat, "tf_wearable")) != -1)
	{
		new i = GetEntPropEnt(addHat, Prop_Send, "m_hOwnerEntity");
		if (i == client)
		{
			SetEntityRenderMode(addHat, RENDER_TRANSCOLOR);
			SetEntityRenderColor(addHat, 255, 255, 255, 255);
		}
	}
	
	new addCan = -1;
	while((addCan = FindEntityByClassname(addCan, "tf_powerup_bottle")) != -1)
	{
		new i = GetEntPropEnt(addCan, Prop_Send, "m_hOwnerEntity");
		if (i == client)
		{
			SetEntityRenderMode(addCan, RENDER_TRANSCOLOR);
			SetEntityRenderColor(addCan, _, _, _, 0);
		}
	}
	
	ResetPlayerSpeed(client);
}

stock ThrowSapper(any:client)
{
	new sapper = CreateEntityByName("prop_physics_override");
	if (IsValidEntity(sapper))
	{
		SetEntPropEnt(sapper, Prop_Data, "m_hOwnerEntity", client);
		SetEntityModel(sapper, MDL_THROW_SAPPER);
		SetEntityMoveType(sapper, MOVETYPE_VPHYSICS);
		SetEntProp(sapper, Prop_Data, "m_CollisionGroup", 1);
		SetEntPropFloat(sapper, Prop_Data, "m_flFriction", 10000.0);
		SetEntPropFloat(sapper, Prop_Data, "m_massScale", 100.0);
		DispatchKeyValue(sapper, "targetname", "tf2sapper%d");
		DispatchSpawn(sapper);
		new Float:pos[3];
		new Float:ang[3];
		new Float:vec[3];
		new Float:svec[3];
		new Float:pvec[3];
		
		GetClientEyePosition(client, pos);
		GetClientEyeAngles(client, ang);
		
		ang[1] += 2.0;
		pos[2] -= 20.0;
		GetAngleVectors(ang, vec, svec, NULL_VECTOR);
		ScaleVector(vec, 500.0);
		ScaleVector(svec, 30.0);
		AddVectors(pos, svec, pos);
		GetEntPropVector(client, Prop_Data, "m_vecAbsVelocity", pvec);
		AddVectors(pvec, vec, vec);
		TeleportEntity(sapper, pos, ang, vec);

		g_SapperModel[client] = sapper;	

		if (GetClientTeam(client) == 2) AttachParticle(sapper, EFFECT_TRAIL_RED, 2.0);
		if (GetClientTeam(client) == 3) AttachParticle(sapper, EFFECT_TRAIL_BLU, 2.0);

		EmitSoundToAll(SOUND_BOOT, sapper, _, _, SND_CHANGEPITCH, 0.2, 30);
		EmitSoundToAll(SOUND_SAPPER_THROW, client, _, _, _, 1.0);
		
		g_SapperModel[client] = sapper;
		
		tTimerSap = CreateTimer(0.1, StartSapping, client, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
		CreateTimer(5.1, StopSapping, client);
		tTimerLoop = CreateTimer(0.1, LoopSapping, client, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
	}
}

stock Blast(client)
{
	new Float:vector[3];    
	new Float:lookingloc[3];
	new Float:clientloc[3];
	new Float:angles[3];
	
	GetClientEyePosition(client, lookingloc);
	GetClientEyeAngles(client, angles);
	
	new Handle:trace = TR_TraceRayFilterEx(lookingloc, angles, MASK_PLAYERSOLID_BRUSHONLY, RayType_Infinite, TraceEntityFilterPlayers, client );
	
	if (TR_DidHit(trace))
	{
		TR_GetEndPosition(lookingloc, trace);
	}
	CloseHandle(trace);
	
	GetClientAbsOrigin(client, clientloc);
	MakeVectorFromPoints(clientloc, lookingloc, vector);
	NormalizeVector(vector, vector);
	
	if (TF2_GetPlayerClass(client) == TFClass_Pyro)
	{
		ScaleVector(vector, - GetConVarFloat(cvarPyroPushForce));
	}
	TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, vector);
}

public bool:TraceEntityFilterPlayers(entity, contentsMask) 
{
	return entity > GetMaxClients();
}

stock any:AttachParticle(ent, String:particleType[], Float:time, Float:addPos[3]=NULL_VECTOR, Float:addAngle[3]=NULL_VECTOR)
{
	new particle = CreateEntityByName("info_particle_system");
	if (IsValidEdict(particle))
	{
		new Float:pos[3];
		new Float:ang[3];
		new String:tName[32];
		GetEntPropVector(ent, Prop_Send, "m_vecOrigin", pos);
		AddVectors(pos, addPos, pos);
		GetEntPropVector(ent, Prop_Send, "m_angRotation", ang);
		AddVectors(ang, addAngle, ang);

		TeleportEntity(particle, pos, ang, NULL_VECTOR);
		GetEntPropString(ent, Prop_Data, "m_iName", tName, sizeof(tName));
		DispatchKeyValue(particle, "targetname", "tf2particle");
		DispatchKeyValue(particle, "parentname", tName);
		DispatchKeyValue(particle, "effect_name", particleType);
		DispatchSpawn(particle);
		SetVariantString("!activator");
		AcceptEntityInput(particle, "SetParent", ent, particle, 0);
		ActivateEntity(particle);
		AcceptEntityInput(particle, "start");
		CreateTimer(time, RemoveParticle, particle);
	}
	return particle;
}

public Action:RemoveParticle( Handle:timer, any:particle )
{
	if (IsValidEntity(particle))
	{
		new String:classname[32];
		GetEdictClassname(particle, classname, sizeof(classname));
		if (StrEqual(classname, "info_particle_system", false))
		{
			AcceptEntityInput(particle, "stop");
			AcceptEntityInput(particle, "Kill");
			particle = -1;
		}
	}
}

stock any:ShowParticleEntity(ent, String:particleType[], Float:time, Float:addPos[3]=NULL_VECTOR, Float:addAngle[3]=NULL_VECTOR)
{
	new particle = CreateEntityByName("info_particle_system");
	if ( IsValidEdict(particle) )
	{
		new Float:pos[3];
		new Float:ang[3];
		new String:tName[32];
		GetEntPropVector(ent, Prop_Send, "m_vecOrigin", pos);
		AddVectors(pos, addPos, pos);
		GetEntPropVector(ent, Prop_Send, "m_angRotation", ang);
		AddVectors(ang, addAngle, ang);

		TeleportEntity(particle, pos, ang, NULL_VECTOR);
		GetEntPropString(ent, Prop_Data, "m_iName", tName, sizeof(tName));
		DispatchKeyValue(particle, "targetname", "tf2particle");
		DispatchKeyValue(particle, "parentname", tName);
		DispatchKeyValue(particle, "effect_name", particleType);
		DispatchSpawn(particle);
		SetVariantString(tName);
		ActivateEntity(particle);
		AcceptEntityInput(particle, "start");
		CreateTimer(time, RemoveParticle, particle);
	}
	return particle;
}

stock ShowParticle(String:particlename[], Float:time, Float:pos[3], Float:ang[3]=NULL_VECTOR)
{
	new particle = CreateEntityByName("info_particle_system");
	if (IsValidEdict(particle))
	{
		TeleportEntity(particle, pos, ang, NULL_VECTOR);
		DispatchKeyValue(particle, "effect_name", particlename);
		ActivateEntity(particle);
		AcceptEntityInput(particle, "start");
		CreateTimer(time, RemoveParticle, particle);
	}
}

stock ClearTimer(&Handle:timer)
{
	if (timer != INVALID_HANDLE)
	{
		KillTimer(timer);
		timer = INVALID_HANDLE;
	}
}

stock ResetPlayerSpeed(client)
{
	if (IsValidClient(client))
	{
		new TFClassType:class = TF2_GetPlayerClass(client);
		switch(class)
		{
			case TFClass_DemoMan: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 280.0);
			case TFClass_Engineer: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 300.0);
			case TFClass_Heavy: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 230.0);
			case TFClass_Medic: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 320.0);
			case TFClass_Pyro: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 300.0);
			case TFClass_Scout: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 400.0);
			case TFClass_Sniper: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 300.0);
			case TFClass_Soldier: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 240.0);
			case TFClass_Spy: SetEntPropFloat(client, Prop_Data, "m_flMaxspeed", 300.0);
		}
	}
}

stock bool:IsValidClient(i, bool:replay = true)
{
	if (i <= 0 || i > MaxClients || !IsClientInGame(i) || GetEntProp(i, Prop_Send, "m_bIsCoaching")) return false;
	if (replay && (IsClientSourceTV(i) || IsClientReplay(i))) return false;
	return true;
}

stock LoadCookieDatabase()
{
	new value = 1;
	new String:sValue[64];
	new String:newValue[64];
	for (int i = 0; i < g_List; i++)
	{
		IntToString(value, sValue, sizeof(sValue));
		Format(newValue, sizeof(newValue), "%s%s", "playpoints", sValue);
		g_Cookies[i] = RegClientCookie(newValue, "Play Points Cookies.", CookieAccess_Public);
		value++;
	}
}

stock GetCookie(client)
{
	if (IsValidClient(client))
	{
		new String:cookie[PLATFORM_MAX_PATH];
		for (int i = 0; i < g_List; i++)
		{
			GetClientCookie(client, g_Cookies[i], cookie, sizeof(cookie));
			g_Abilities[client][i] = StringToInt(cookie);
		}
	}
} 

stock saveCookie(client)
{
	if (IsValidClient(client))
	{
		new String:cookies[PLATFORM_MAX_PATH];
		for (int i = 0; i < g_List; i++)
		{
			IntToString(g_Abilities[client][i], cookies, sizeof(cookies));
			SetClientCookie(client, g_Cookies[i], cookies);
		}
	}
}

//------------------------------------------//
//------------------------------------------//
//-------------Menu-Handler-----------------//
//------------------------------------------//
//------------------------------------------//

stock ShowMainMenu(client)
{
	new Handle:Menu = CreateMenu(ClassMainHandler);
	SetMenuTitle(Menu, "Abilities Menu (%d points)", g_Abilities[client][Points]);
	AddMenuItem(Menu, "1", "Scout");
	AddMenuItem(Menu, "2", "Soldier");
	AddMenuItem(Menu, "3", "Pyro");
	AddMenuItem(Menu, "4", "Demoman");
	AddMenuItem(Menu, "5", "Heavy");
	AddMenuItem(Menu, "6", "Engineer");
	AddMenuItem(Menu, "7", "Medic");
	AddMenuItem(Menu, "8", "Sniper");
	AddMenuItem(Menu, "9", "Spy");
	SetMenuExitButton(Menu, true);
	DisplayMenu(Menu, client, 30);
}

public ClassMainHandler(Handle:menu, MenuAction:action, client, slot)
{
	if (action == MenuAction_Select)
	{
		new String:info[32];
		GetMenuItem(menu, slot, info, sizeof(info));
		new Iinfo = StringToInt(info);
		new Handle:Menu = CreateMenu(AbilitySelection);
		if (Iinfo == 1)
		{
			SetMenuTitle(Menu, "Scout Menu");
			if (g_Disable[Stun] == 0)
			{
				if (g_Abilities[client][Stun] == 1) AddMenuItem(Menu, "5", "[x] Bonk Shoes");
				else if (g_Abilities[client][Stun] == 0) AddMenuItem(Menu, "5", "[  ] Bonk Shoes");
			}
			if (g_Disable[Speed] == 0)
			{
				if (g_Abilities[client][Speed] == 1) AddMenuItem(Menu, "6", "[x] 520 Speed");
				else if (g_Abilities[client][Speed] == 0) AddMenuItem(Menu, "6", "[  ] 520 Speed");
			}
			if (g_Disable[Light] == 0)
			{
				if (g_Abilities[client][Light] == 1) AddMenuItem(Menu, "17", "[x] Lightning Strike");
				else if (g_Abilities[client][Light] == 0) AddMenuItem(Menu, "17", "[  ] Lightning Strike");
			}
			if (g_Disable[projBall] == 0)
			{
				if (g_Abilities[client][projBall] == 1) AddMenuItem(Menu, "11", "[x] Homing Balls");
				else if (g_Abilities[client][projBall] == 0) AddMenuItem(Menu, "11", "[  ] Homing Balls");
			}
		}
		if (Iinfo == 2)
		{
			SetMenuTitle(Menu, "Soldier Menu");
			if (g_Disable[projRocket] == 0)
			{
				if (g_Abilities[client][projRocket] == 1) AddMenuItem(Menu, "10", "[x] Homing Rockets");
				else if (g_Abilities[client][projRocket] == 0) AddMenuItem(Menu, "10", "[  ] Homing Rockets");
			}
			if (g_Disable[Boom] == 0)
			{
				if (g_Abilities[client][Boom] == 1) AddMenuItem(Menu, "12", "[x] High Explosive Rocket");
				else if (g_Abilities[client][Boom] == 0) AddMenuItem(Menu, "12", "[  ] High Explosive Rocket");
			}
			if (g_Disable[Napalm] == 0)
			{
				if (g_Abilities[client][Napalm] == 1) AddMenuItem(Menu, "20", "[x] Napalm Rocket");
				else if (g_Abilities[client][Napalm] == 0) AddMenuItem(Menu, "20", "[  ] Napalm Rocket");
			}
		}
		if (Iinfo == 3)
		{
			SetMenuTitle(Menu, "Pyro Menu");
			if (g_Disable[Disguise] == 0)
			{
				if (g_Abilities[client][Disguise] == 1) AddMenuItem(Menu, "1", "[x] Disguise Jutsu");
				else if (g_Abilities[client][Disguise] == 0) AddMenuItem(Menu, "1", "[  ] Disguise Jutsu");
			}
			if (g_Disable[Blasting] == 0)
			{
				if (g_Abilities[client][Blasting] == 1) AddMenuItem(Menu, "4", "[x] Fly Blasting");
				else if (g_Abilities[client][Blasting] == 0) AddMenuItem(Menu, "4", "[  ] Fly Blasting");
			}
		}
		if (Iinfo == 4)
		{
			SetMenuTitle(Menu, "Demoman Menu");
			if (g_Disable[Charge] == 0)
			{
				if (g_Abilities[client][Charge] == 1) AddMenuItem(Menu, "14", "[x] Super Charger");
				else if (g_Abilities[client][Charge] == 0) AddMenuItem(Menu, "14", "[  ] Super Charger");
			}
		}
		if (Iinfo == 5)
		{
			SetMenuTitle(Menu, "Heavy Menu");
			if (g_Disable[Slap] == 0)
			{
				if (g_Abilities[client][Slap] == 1) AddMenuItem(Menu, "2", "[x] Machine Slapping");
				else if (g_Abilities[client][Slap] == 0) AddMenuItem(Menu, "2", "[  ] Machine Slapping");
			}
			if (g_Disable[Hyper] == 0)
			{
				if (g_Abilities[client][Hyper] == 1) AddMenuItem(Menu, "3", "[x] Hyper Heavy");
				else if (g_Abilities[client][Hyper] == 0) AddMenuItem(Menu, "3", "[  ] Hyper Heavy");
			}
		}
		if (Iinfo == 6)
		{
			SetMenuTitle(Menu, "Engineer Menu");
			if (g_Disable[Karma] == 0)
			{
				if (g_Abilities[client][Karma] == 1) AddMenuItem(Menu, "13", "[x] Karma Sentry");
				else if (g_Abilities[client][Karma] == 0) AddMenuItem(Menu, "13", "[  ] Karma Sentry");
			}
			if (g_Disable[Shield] == 0)
			{
				if (g_Abilities[client][Shield] == 1) AddMenuItem(Menu, "18", "[x] Dispenser Shield");
				else if (g_Abilities[client][Shield] == 0) AddMenuItem(Menu, "18", "[  ] Dispenser Shield");
			}
		}
		if (Iinfo == 7)
		{
			SetMenuTitle(Menu, "Medic Menu");
			if (g_Disable[Drug] == 0)
			{
				if (g_Abilities[client][Drug] == 1) AddMenuItem(Menu, "16", "[x] Drug Syringe");
				else if (g_Abilities[client][Drug] == 0) AddMenuItem(Menu, "16", "[  ] Drug Syringe");
			}
		}
		if (Iinfo == 8)
		{
			SetMenuTitle(Menu, "Sniper Menu");
			if (g_Disable[Tracer] == 0)
			{
				if (g_Abilities[client][Tracer] == 1) AddMenuItem(Menu, "7", "[x] Tracer Bullets");
				else if (g_Abilities[client][Tracer] == 0) AddMenuItem(Menu, "7", "[  ] Tracer Bullets");
			}
			if (g_Disable[ExplodeArrows] == 0)
			{
				if (g_Abilities[client][ExplodeArrows] == 1) AddMenuItem(Menu, "8", "[x] Explosive Arrows");
				else if (g_Abilities[client][ExplodeArrows] == 0) AddMenuItem(Menu, "8", "[  ] Explosive Arrows");
			}
			if (g_Disable[projArrow] == 0)
			{
				if (g_Abilities[client][projArrow] == 1) AddMenuItem(Menu, "9", "[x] Homing Arrows");
				else if (g_Abilities[client][projArrow] == 0) AddMenuItem(Menu, "9", "[  ] Homing Arrows");
			}
		}
		if (Iinfo == 9)
		{
			SetMenuTitle(Menu, "Spy Menu");
			if (g_Disable[Dmg] == 0)
			{
				if (g_Abilities[client][Dmg] == 1) AddMenuItem(Menu, "15", "[x] 50 Cal. Shot");
				else if (g_Abilities[client][Dmg] == 0) AddMenuItem(Menu, "15", "[  ] 50 Cal. Shot");
			}
			if (g_Disable[Sapper] == 0)
			{
				if (g_Abilities[client][Sapper] == 1) AddMenuItem(Menu, "19", "[x] Sapper Throw");
				else if (g_Abilities[client][Sapper] == 0) AddMenuItem(Menu, "19", "[  ] Sapper Throw");
			}
		}
		SetMenuExitButton(Menu, true);
		SetMenuExitBackButton(Menu, true);
		DisplayMenu(Menu, client, 30);
		g_class[client] = Iinfo;
	}
	else if (action == MenuAction_End)
	{
		CloseHandle(menu);
		g_class[client] = 0;
	}
}

public AbilitySelection(Handle:menu, MenuAction:action, client, slot)
{
	if(!IsValidClient(client)) return;
	if (action == MenuAction_Select)
	{
		new String:info[32];
		GetMenuItem(menu, slot, info, sizeof(info));
		new Iinfo = StringToInt(info);
		for (int i = 1; i < g_List; i++)
		{
			if (Iinfo == i)
			{
				if (g_Abilities[client][Points] >= GetConVarInt(g_Price[i]))
				{
					MenuHandler(client, i);
				}
				else
				{
					CPrintToChat(client, "{dimgrey}[ {titanpink}Abilities {dimgrey}] {titanwhite}You only have %d points. You need %d points to buy!", g_Abilities[client][Points], GetConVarInt(g_Price[i]));
				}
			}
		}
	}
	else if (slot == MenuCancel_ExitBack)
	{
		ShowMainMenu(client);
		g_class[client] = 0;
		CloseHandle(menu);
	}
	else if (action == MenuAction_End)
	{
		CloseHandle(menu);
		g_class[client] = 0;
	}
}

stock MenuHandler(client, Ability)
{
	new Handle:Menu = CreateMenu(AbilitySelect);
	new String:newValue[64];
	IntToString(Ability, newValue, sizeof(newValue));
	if (Ability == 5.0)
		SetMenuTitle(Menu, "Bonk Shoes\nYou will be able to bonk players when you jump on their heads.\nTo use this ability, jump on player's head.\nDo you want this ability?");
	else if (Ability == 6.0)
		SetMenuTitle(Menu, "520 Speed\nYou will be able to run faster than everyone.\nDo you want this ability?");
	else if (Ability == 17.0)
		SetMenuTitle(Menu, "Lightning Strike\nYou will be able strike people around you with lightning.\nTo activate, taunt and peple around you will be struck with lightning.\nDo you want this ability?");
	else if (Ability == 11.0)
		SetMenuTitle(Menu, "Homing Ball\nYour stun ball will be able to track and follow players.\nDo you want this ability?");
	else if (Ability == 10.0)
		SetMenuTitle(Menu, "Homing Rockets\nYour rockets will be able to track players in their line of sight.\nTo use this ability, crouch to charge up to 100% and shoot a rocket.\nDo you want this ability?");
	else if (Ability == 12.0)
		SetMenuTitle(Menu, "High Explosive Rockets\nYou will be able to launch a much more powerful rocket.\nTo use this ability, fill your clip ammo to max and right mouse click.\nAll ammo in your clip will be gone but you will shoot a powerful rocket.\nDo you want this ability?");
	else if (Ability == 20.0)
		SetMenuTitle(Menu, "Napalm Rockets\nYou will be able to launch rockets that will ignite players.\nIn addition, you will have a 75% damage penalty.\nDo you want this ability?");
	else if (Ability == 1.0)
		SetMenuTitle(Menu, "Disguise Jutsu\nYou will be able to disguise yourself as a barrel.\nTo use this ability, hold crouch when on the ground.\nDo you want this ability?");
	else if (Ability == 4.0)
		SetMenuTitle(Menu, "Fly Blasting\nYou will be able to fly with your flamethrower.\nTo use this ability, look down and right mouse click.\nDo you want this ability?");
	else if (Ability == 14.0)
		SetMenuTitle(Menu, "Super Charger\nYou will get the ability to charge for an infinite amount of times.\nEvery Charge will require 10 health.Do you want this ability?");
	else if (Ability == 2.0)
		SetMenuTitle(Menu, "Machine Slapping\nYou will be able slap players with your machine gun.\nAs a result, you will have a 20% damage penalty.\nTo use this ability, shoot players with your machine gun.\nDo you want this ability?");
	else if (Ability == 3.0)
		SetMenuTitle(Menu, "Hyper Heavy\nYou will be able to run super fast, but will be limited to your melee weapon.\nTo use this ability, take our your melee weapon and hold left mouse click.\nDo you want this ability?");
	else if (Ability == 13.0)
		SetMenuTitle(Menu, "Karma Sentry\nGet the last laugh against your enemy.\nWhen you die, you will spawn a sentry gun that will revenge you for 5 seconds.\nDo you want this ability?");
	else if (Ability == 18.0)
		SetMenuTitle(Menu, "Dispenser Shield\nProtect yourself and your team with this ability.\nYour dispenser will act as a shield to protect and absorb all projectiles!\nWill not protect you against bullets/splash/melee damage.\nDo you want this ability?");
	else if (Ability == 16.0)
		SetMenuTitle(Menu, "Drug Syringe\nYour syringe or crossbow will cause the players FOV to change.\nThe player's view will have an odd outward look.\nDo you want this ability?");
	else if (Ability == 7.0)
		SetMenuTitle(Menu, "Tracer Bullets\nYou will be able to cause players to glow.\nTo use this ability, use a sniper rifle and snipe a player but do not kill.\nDo you want this ability?");
	else if (Ability == 8.0)
		SetMenuTitle(Menu, "Explosive Arrows\nYour arrows will be able to explode after impact.\nTo use this ability, shoot your huntsman and the arrow will explode.\nDo you want this ability?");
	else if (Ability == 9.0)
		SetMenuTitle(Menu, "Homing Arrows\nYour arrows be able to track players if their line of sight is seen.\nTo use this ability, crouch to charge up to 100% and shoot an arrow.\nDo you want this ability?");
	else if (Ability == 15.0)
		SetMenuTitle(Menu, "50 Cal Shot\nYour revolver will do a 1 hit K.O.\nTo use this ability, crouch to charge up to 100% and shoot a someone.\nDo you want this ability?");
	else if (Ability == 19.0)
		SetMenuTitle(Menu, "Sapper Throw\nYou will be able to throw your sapper at sentries to disable them temporarily.\nIf you are caught in the radius of the sapper, you will lose your cloak.\nTo use this ability, gain charge every few seconds and equip your sapper.\nMiddle-Mouse click (Mouse3) when you have 100% Charge.\nDo you want this ability?");
	
	if (g_Abilities[client][Ability] == 0)
	{
		AddMenuItem(Menu, "1", "Yes");
		AddMenuItem(Menu, "2", "No");
	}
	
	AddMenuItem(Menu, "3", "Remove");
	AddMenuItem(Menu, "4", "Exit");
	HUDCosts(g_Price[Ability], client);
	SetMenuExitButton(Menu, false);
	SetMenuExitBackButton(Menu, true);
	DisplayMenu(Menu, client, 30);
	g_abilitynum[client] = Ability;
}

public AbilitySelect(Handle:menu, MenuAction:action, client, slot)
{
	if(!IsValidClient(client)) return;
	if (action == MenuAction_Select)
	{
		new String:info[32];
		GetMenuItem(menu, slot, info, sizeof(info));	
		new Iinfo = StringToInt(info);
		if (Iinfo == 1)
		{
			if (g_Abilities[client][g_abilitynum[client]] == 1)
			{
				CPrintToChat(client, "{dimgrey}[ {titanpink}Abilities {dimgrey}] {titanwhite}This ability is already active!");
				ShowMainMenu(client);
			}
			else
			{
				ResetClassAbility(client);
				g_Abilities[client][g_abilitynum[client]] = 1;
				g_Abilities[client][Points] -= GetConVarInt(g_Price[g_abilitynum[client]]);
				CPrintToChat(client, "{dimgrey}[ {titanpink}Abilities {dimgrey}] {titanwhite}You have used %d points. You have %d points left.", GetConVarInt(g_Price[g_abilitynum[client]]), g_Abilities[client][Points]);
				ResetPlayerSpeed(client);
				if (g_Abilities[client][Hyper] == 1 
				&& TF2_GetPlayerClass(client) == TFClass_Heavy)
				{
					ChangePlayerWeaponSlot(client, 2);
					TF2_RemoveWeaponSlot(client, 0);
					TF2_RemoveWeaponSlot(client, 1);
					EmitSoundToAll(HYPER, client, _, _, _, 1.0);
				}
				else if (g_Abilities[client][Shield] == 1
				&& TF2_GetPlayerClass(client) == TFClass_Engineer)
				{
					RemoveShield2(client);
				}
				else if (g_Abilities[client][Karma] == 1
				&& TF2_GetPlayerClass(client) == TFClass_Engineer)
				{
					FindDispenser(client);
				}
			}
		}
		else if (Iinfo == 2)
		{
			ShowMainMenu(client);
			g_class[client] = 0;
		}
		else if (Iinfo == 3)
		{
			removeAbility(client, g_abilitynum[client]);
			g_class[client] = 0;
		}
		else if (Iinfo == 4)
		{
			CloseHandle(menu);
			g_class[client] = 0;
		}
		resetHUD(client);
		saveCookie(client);
	}
	else if (slot == MenuCancel_ExitBack)
	{
		ShowMainMenu(client);
		g_class[client] = 0;
		CloseHandle(menu);
	}
}

stock ResetClassAbility(client)
{
	if (g_class[client] == 1)
	{
		g_Abilities[client][Light] = 0;
		g_Abilities[client][projBall] = 0;
		g_Abilities[client][Speed] = 0;
		g_Abilities[client][Stun] = 0;
	}
	else if (g_class[client] == 2)
	{
		g_Abilities[client][Boom] = 0;
		g_Abilities[client][projRocket] = 0;
		g_Abilities[client][Napalm] = 0;
	}
	else if (g_class[client] == 3)
	{
		g_Abilities[client][Disguise] = 0;
		g_Abilities[client][Blasting] = 0;
	}
	else if (g_class[client] == 4)
	{
		g_Abilities[client][Charge] = 0;
	}
	else if (g_class[client] == 5)
	{
		g_Abilities[client][Hyper] = 0;
		g_Abilities[client][Slap] = 0;
	}
	else if (g_class[client] == 6)
	{
		g_Abilities[client][Karma] = 0;
		g_Abilities[client][Shield] = 0;
	}
	else if (g_class[client] == 7)
	{
		g_Abilities[client][Drug] = 0;
	}
	else if (g_class[client] == 8)
	{
		g_Abilities[client][projArrow] = 0;
		g_Abilities[client][ExplodeArrows] = 0;
		g_Abilities[client][Tracer] = 0;
	}
	else if (g_class[client] == 9)
	{
		g_Abilities[client][Dmg] = 0;
		g_Abilities[client][Sapper] = 0;
	}
}

stock removeAbility(client, Ability)
{
	g_Abilities[client][Ability] = 0;
	CPrintToChat(client, "{dimgrey}[ {titanpink}Abilities {dimgrey}] {titanwhite}Your ability for this class has been removed.");
}