/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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