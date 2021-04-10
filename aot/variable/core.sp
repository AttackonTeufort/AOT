/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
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