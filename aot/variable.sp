/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2020 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		
**/

#define MDL_EMPTY								"models/empty.mdl"
#define MDL_UPGRADESTATION						"models/props_island/island_incubator_large01.mdl"
#define MDL_BOMB								"models/props_td/atom_bomb.mdl"
// #define MDL_BOMB								"models/props_lakeside_event/bomb_temp_hat.mdl"
#define MDL_BOMB_PL								"models/empty.mdl"
#define MDL_ROBOTHOLOGRAM						"models/props_mvm/robot_hologram.mdl"

#define MDL_PARACHUTE							"models/workshop/weapons/c_models/c_paratooper_pack/c_paratrooper_parachute.mdl"
#define MDL_CRATE1								"models/props_junk/wood_crate001a.mdl"
#define MDL_CRATE2								"models/props_urban/urban_crate002.mdl"

#define SND_STUN								"mvm/mvm_robo_stun.wav"
#define SND_BOMB_CAP							"mvm/mvm_bomb_explode.wav"
#define SND_CAPPINGALERT						"mvm/mvm_cpoint_klaxon.wav"
#define SND_WHISTLE								"misc/cp_harbor_red_whistle.wav"
#define SND_VICTORY								"ui/mm_match_end_win_music_casual.wav"

#define SND_SIREN								"mvm/ambient_mp3/mvm_siren.mp3"
#define SND_TELEPORT							"mvm/mvm_tele_deliver.wav"
#define SND_UPGRADESTATION						"items/tf_music_upgrade_machine.wav"

#define SND_COUNTDOWN_BEGIN_1S					"vo/announcer_begins_1sec.mp3"
#define SND_COUNTDOWN_BEGIN_2S					"vo/announcer_begins_2sec.mp3"
#define SND_COUNTDOWN_BEGIN_3S					"vo/announcer_begins_3sec.mp3"
#define SND_COUNTDOWN_BEGIN_4S					"vo/announcer_begins_4sec.mp3"
#define SND_COUNTDOWN_BEGIN_5S					"vo/announcer_begins_5sec.mp3"
#define SND_COUNTDOWN_BEGIN_10S					"vo/announcer_begins_10sec.mp3"
#define SND_COUNTDOWN_BEGIN_20S					"vo/announcer_begins_20sec.mp3"
#define SND_COUNTDOWN_BEGIN_30S					"vo/announcer_begins_30sec.mp3"
#define SND_COUNTDOWN_BEGIN_60S					"vo/announcer_begins_60sec.mp3"

#define SND_COUNTDOWN_END_1S					"vo/announcer_ends_1sec.mp3"
#define SND_COUNTDOWN_END_2S					"vo/announcer_ends_2sec.mp3"
#define SND_COUNTDOWN_END_3S					"vo/announcer_ends_3sec.mp3"
#define SND_COUNTDOWN_END_4S					"vo/announcer_ends_4sec.mp3"
#define SND_COUNTDOWN_END_5S					"vo/announcer_ends_5sec.mp3"
#define SND_COUNTDOWN_END_10S					"vo/announcer_ends_10sec.mp3"
#define SND_COUNTDOWN_END_20S					"vo/announcer_ends_20sec.mp3"
#define SND_COUNTDOWN_END_30S					"vo/announcer_ends_30sec.mp3"
#define SND_COUNTDOWN_END_60S					"vo/announcer_ends_60sec.mp3"

char SND_COUNTDOWN[][] =
{
	"aot/music/countdown.mp3",
	"aot/music/countdown2.mp3",
	"aot/music/countdown3.mp3",
}

char SND_OVERTIME[][] =
{
	"vo/announcer_overtime.mp3",
	"vo/announcer_overtime2.mp3",
	"vo/announcer_overtime3.mp3",
	"vo/announcer_overtime4.mp3",
}

#define SND_BOMB_PICKUP							"items/bomb_warning.wav"
char SND_BOMB_PICKUP_VO[][] =
{
	"vo/mvm_another_bomb01.mp3",
	"vo/mvm_another_bomb03.mp3",
	"vo/mvm_bomb_alerts01.mp3",
	"vo/mvm_bomb_alerts02.mp3",
}

#define SND_BOMB_NEAR_CAP						"mvm/mvm_bomb_warning.wav"
char SND_BOMB_NEAR_CAP_VO[][] =
{
	"vo/mvm_bomb_alerts03.mp3",
	"vo/mvm_bomb_alerts04.mp3",
	"vo/mvm_bomb_alerts05.mp3",
	"vo/mvm_bomb_alerts08.mp3",
	"vo/mvm_bomb_alerts09.mp3",
	"vo/mvm_bomb_alerts10.mp3",
	"vo/mvm_bomb_alerts11.mp3",
	"vo/mvm_bomb_alerts12.mp3",
	"vo/mvm_bomb_alerts13.mp3",
	"vo/mvm_bomb_alerts14.mp3",
}

char SND_CLOSECALL_VO_ENGINEER[][] =
{
	"vo/engineer_mvm_close_call01.mp3",
}

char SND_CLOSECALL_VO_HEAVY[][] =
{
	"vo/heavy_mvm_close_call01.mp3",
	"vo/heavy_mvm_close_call02.mp3",
}

char SND_CLOSECALL_VO_SOLDIER[][] =
{
	"vo/soldier_mvm_close_call01.mp3",
}

char SND_ROBOTSAPPED_VO_ENGINEER[][] =
{
	"vo/engineer_mvm_robot_sapped01.mp3",
	"vo/engineer_mvm_robot_sapped02.mp3",
}

char SND_ROBOTSAPPED_VO_HEAVY[][] =
{
	"vo/heavy_mvm_robot_sapped01.mp3",
	"vo/heavy_mvm_robot_sapped02.mp3",
}

char SND_ROBOTSAPPED_VO_MEDIC[][] =
{
	"vo/medic_mvm_robot_sapped01.mp3",
	"vo/medic_mvm_robot_sapped02.mp3",
}

char SND_ROBOTSAPPED_VO_SOLDIER[][] =
{
	"vo/soldier_mvm_robot_sapped01.mp3",
	"vo/soldier_mvm_robot_sapped02.mp3"
}

char SND_ENCOURAGEUPGRADE_VO_ENGINEER[][] =
{
	"vo/engineer_mvm_encourage_upgrade01.mp3",
}

char SND_ENCOURAGEUPGRADE_VO_HEAVY[][] =
{
	"vo/heavy_mvm_encourage_upgrade01.mp3",
	"vo/heavy_mvm_encourage_upgrade02.mp3",
	"vo/heavy_mvm_encourage_upgrade03.mp3",
}

char SND_ENCOURAGEUPGRADE_VO_MEDIC[][] =
{
	"vo/medic_item_zombiebird_mvm_go_upgrade01.mp3",
	"vo/medic_mvm_encourage_upgrade01.mp3",
	"vo/medic_mvm_encourage_upgrade02.mp3",
	"vo/medic_mvm_encourage_upgrade03.mp3",
}

char SND_ENCOURAGEUPGRADE_VO_SOLDIER[][] =
{
	"vo/soldier_mvm_encourage_upgrade01.mp3",
}

char SND_COLLECTCREDITS_VO_ENGINEER[][] =
{
	"vo/engineer_mvm_collect_credits01.mp3",
	"vo/engineer_mvm_collect_credits02.mp3",
	"vo/engineer_mvm_collect_credits03.mp3",
}

char SND_COLLECTCREDITS_VO_HEAVY[][] =
{
	"vo/heavy_mvm_collect_credits01.mp3",
	"vo/heavy_mvm_collect_credits02.mp3",
	"vo/heavy_mvm_collect_credits03.mp3",
	"vo/heavy_mvm_collect_credits04.mp3",
}

char SND_COLLECTCREDITS_VO_MEDIC[][] =
{
	"vo/medic_mvm_collect_credits01.mp3",
	"vo/medic_mvm_collect_credits02.mp3",
	"vo/medic_mvm_collect_credits03.mp3",
	"vo/medic_mvm_collect_credits04.mp3",
}

char SND_COLLECTCREDITS_VO_SOLDIER[][] =
{
	"vo/soldier_mvm_collect_credits01.mp3",
	"vo/soldier_mvm_collect_credits02.mp3",
}

char SND_WAVEEND_VO_ENGINEER[][] =
{
	"vo/engineer_mvm_wave_end01.mp3",
	"vo/engineer_mvm_wave_end02.mp3",
	"vo/engineer_mvm_wave_end03.mp3",
	"vo/engineer_mvm_wave_end04.mp3",
	"vo/engineer_mvm_wave_end05.mp3",
	"vo/engineer_mvm_wave_end06.mp3",
	"vo/engineer_mvm_wave_end07.mp3",
}

char SND_WAVEEND_VO_HEAVY[][] =
{
	"vo/heavy_mvm_wave_end01.mp3",
	"vo/heavy_mvm_wave_end02.mp3",
	"vo/heavy_mvm_wave_end03.mp3",
	"vo/heavy_mvm_wave_end04.mp3",
	"vo/heavy_mvm_wave_end05.mp3",
}

char SND_WAVEEND_VO_MEDIC[][] =
{
	"vo/medic_mvm_wave_end01.mp3",
	"vo/medic_mvm_wave_end02.mp3",
	"vo/medic_mvm_wave_end03.mp3",
	"vo/medic_mvm_wave_end04.mp3",
	"vo/medic_mvm_wave_end05.mp3",
	"vo/medic_mvm_wave_end06.mp3",
	"vo/medic_mvm_wave_end07.mp3",
}

char SND_WAVEEND_VO_SOLDIER[][] =
{
	"vo/soldier_mvm_wave_end01.mp3",
	"vo/soldier_mvm_wave_end02.mp3",
	"vo/soldier_mvm_wave_end03.mp3",
	"vo/soldier_mvm_wave_end04.mp3",
	"vo/soldier_mvm_wave_end05.mp3",
	"vo/soldier_mvm_wave_end06.mp3",
	"vo/soldier_mvm_wave_end07.mp3",
	"vo/soldier_mvm_wave_end08.mp3",
	"vo/soldier_mvm_wave_end09.mp3",
	"vo/soldier_mvm_wave_end10.mp3",
}

char SND_WAVE[][] =
{
	"ui/gamestartup1.mp3",
	"ui/gamestartup2.mp3",
	"ui/gamestartup3.mp3",
	"ui/gamestartup4.mp3",
	"ui/gamestartup5.mp3",
	"ui/gamestartup6.mp3",
	"ui/gamestartup7.mp3",
	"ui/gamestartup8.mp3",
	"ui/gamestartup9.mp3",
	"ui/gamestartup10.mp3",
	"ui/gamestartup11.mp3",
	"ui/gamestartup12.mp3",
	"ui/gamestartup13.mp3",
	"ui/gamestartup14.mp3",
	"ui/gamestartup15.mp3",
	"ui/gamestartup16.mp3",
	"ui/gamestartup17.mp3",
	"ui/gamestartup18.mp3",
	"ui/gamestartup19.mp3",
	"ui/gamestartup20.mp3",
	"ui/gamestartup21.mp3",
	"ui/gamestartup22.mp3",
	"ui/gamestartup23.mp3",
	"ui/gamestartup24.mp3",
	"ui/gamestartup25.mp3",
	"ui/gamestartup26.mp3",
	"ui/gamestartup27.mp3",
	"ui/gamestartup28.mp3",
	"ui/gamestartup29.mp3",
};

int
	TEAM_NONE = 0,
	TEAM_ROBOTS = 3,
	TEAM_HUMANS = 2;
	// TEAM_SPECTATOR = 1;
	
// game types
enum
{
	TF2_GameType_Unknown,
	TF2_GameType_CTF = 1,
	TF2_GameType_CP = 2,
	TF2_GameType_PL = 3,
	TF2_GameType_Arena = 4
}

// gamemodes
enum TF2_GameMode
{
	TF2_GameMode_Unknown,
	TF2_GameMode_CTF,
	TF2_GameMode_5CP,
	TF2_GameMode_PL,
	TF2_GameMode_Arena,
	TF2_GameMode_ADCP,
	TF2_GameMode_TC,
	TF2_GameMode_PLR,
	TF2_GameMode_KOTH,
	TF2_GameMode_SD,
	TF2_GameMode_MvM,
	TF2_GameMode_Training,
	TF2_GameMode_ItemTest
}

char g_sCredits[][] =
{
	"item_currencypack_small",
	"item_currencypack_medium",
	"item_currencypack_large",
	"item_currencypack_custom"
}

/**
 *	==============================================================================================================================================================
 *		
 *		Player
 *		
 *	==============================================================================================================================================================
**/

#define BODY_SCALE_RATE							0.01

bool
	g_bJustConnected[MAXPLAYERS+1],
	g_bResized[MAXPLAYERS+1],
	g_bInSpawn[MAXPLAYERS+1],
	g_bUpgrading[MAXPLAYERS+1],
	g_bSkinApplied[MAXPLAYERS+1];
	
float
	g_flModelScale[MAXPLAYERS+1],
	g_flUpgradingAngle[MAXPLAYERS+1][3];

/**
 *	==============================================================================================================================================================
 *		
 *		Gamemode
 *		
 *	==============================================================================================================================================================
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
	g_iBotsSpawned								= 0,
	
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
	
/**
 *	==============================================================================================================================================================
 *		
 *		PL
 *		
 *	==============================================================================================================================================================
**/

char
	g_sPayloadTargets[64][MAX_POINTS+1];
	
float
	g_flPayload_Checkpoint,
	g_flPayload_Save;
	
/**
 *	==============================================================================================================================================================
 *		
 *		CTF
 *		
 *	==============================================================================================================================================================
**/

#define CTF_BOMB_WARNING_INTERVAL				7

#define CTF_INT_RESETTIME						30
#define CTF_ADV_RESETTIME						60
#define CTF_EXP_RESETTIME						90
#define CTF_666_RESETTIME						90

int
	g_iCTFCarrier;
	
bool
	g_bCTFDroppedBomb							= false;
	
float
	g_flCTFLastBombWarning,
	g_flCTFLastDroppedTime,
	
	g_vCTFBlueFlagPos[3],
	g_vCTFRedFlagPos[3];
	
/**
 *	==============================================================================================================================================================
 *		
 *		KOTH
 *		
 *	==============================================================================================================================================================
**/

#define KOTH_CP_UNLOCK_TIME						30

#define KOTH_666_TIME							15

#define KOTH_INT_TIME							6
#define KOTH_ADV_TIME							5
#define KOTH_EXP_TIME							4

#define KOTH_INT_TIME2							5
#define KOTH_ADV_TIME2							4
#define KOTH_EXP_TIME2							3

float
	g_flKOTHRoundStartTime;
	
bool
	g_bTruce									= false,
	g_bKOTHHumansCapping						= false;
	
	g_bKOTHOvertimeBLUAnnounce					= false;
	g_bKOTHOvertimeREDAnnounce					= false;
	
int
	g_iKOTHBluTimeleft 							= 0,
	g_iKOTHRedTimeleft 							= 0,
	// g_iKOTHBluRestoreTimeleft 					= 0,
	// g_iKOTHRedRestoreTimeleft 					= 0,
	g_iKOTHPointOwner 							= -1;
	
Handle
	g_hKOTHBlueHud = INVALID_HANDLE,
	g_hKOTHRedHud = INVALID_HANDLE;
	
/**
 *	==============================================================================================================================================================
 *		
 *		5CP
 *		
 *	==============================================================================================================================================================
**/

#define FIVECP_CP_UNLOCK_TIME						60

bool
	g_bKOTHCapping;
	
int
	g_iCPCapped,
	g_iCPCapping;
	
float
	g_fl5CPRoundStartTime;
	
/**
 *	==============================================================================================================================================================
 *		
 *		AD
 *		
 *	==============================================================================================================================================================
**/

#define AD_STUN_TIME								20.0

bool
	g_bADCapping;
	
/**
 *	==============================================================================================================================================================
 *		
 *		Arena
 *		
 *	==============================================================================================================================================================
**/

#define ARENA_MAX_LIVES							15

int
	g_iArenaRespawnsLeft;
	
bool
	g_bSuicide[MAXPLAYERS+1];