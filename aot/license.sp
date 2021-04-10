/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Plugin myinfo =
{
	name			= 	"Attack on Teufort",
	author	  		= 	"myst (with mapping help from Brad)",
	description		= 	"Robots are now invading PvP gamemodes.",
	version	 		= 	g_sVersion,
	url				= 	"https://titan.tf"
};

public void AOT_License()
{
	PrintToServer("=====================================================================");
	PrintToServer("	");
	PrintToServer("	Attack on Teufort (%s) by myst", g_sVersion);
	PrintToServer("	Copyright (C) 2021 Titan.TF [https://titan.tf]");
	PrintToServer("	");
	PrintToServer("	This is a private plugin and you are not allowed");
	PrintToServer("	to distribute it.");
	PrintToServer("	");
	PrintToServer("=====================================================================");
}