/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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