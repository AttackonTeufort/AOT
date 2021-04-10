/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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