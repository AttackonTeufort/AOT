/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

#define CAP_BONUS_CASH							200
#define BOSSHEALTH_PERPLAYER					2500

#define CP_TIME_TO_CAP							"15"

#define MAX_SPAWNS								10
#define MAX_POINTS								15

#define MAX_SPAWN_IDLE_TIME						15

enum struct Boss
{
	char sType[128];
	int iSpawnCP;
	float flSpawnIntervalMin;
	float flSpawnIntervalMax;
}

Boss
	g_bBoss;
	
Handle
	g_hSDKEquipWearable,
	g_hSDKInitialize,
	g_hSDKResetMap,
	g_hSDKWaveEnd,
	g_hSDKRoundEventWaveEnd,
	g_hSDKSetCheckpoint,
	g_hSDKRestoreCheckpoint,
	g_hSDKSetPopulationFilename,
	g_hSDKGetMyNextBotPointer;
	
char
	g_sCurrentSkin[PLATFORM_MAX_PATH] =			"",
	g_sWaveMusic[PLATFORM_MAX_PATH];
	
bool
	// g_bBetweenWaves,
	g_bAD,
	g_bMapStart,
	g_bMapStarted 								= false,
	g_bMissionComplete;
	
int
	g_iCurrentTip								= 0,
	g_iBotsTanksSpawned							= 0,
	
	g_iZone,
	g_iFlag,
	g_iPointsCaptured							= 0,
	
	g_iCurrentStage								= 1,
	g_iTotalStages								= 0,
	
	g_iPointSkin[2049]							= -1,
	g_iOldFlags;
	
float
	g_flSpawnTime[MAXPLAYERS+1],
	g_flSpawns[MAX_SPAWNS+1][3],
	g_flPoints[MAX_POINTS+1][3],
	g_flStuck[3];