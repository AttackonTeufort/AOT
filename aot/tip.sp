/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/
	
char g_sTips[][] =
{
	"This gamemode is currently in early development. Please report any bugs you find to the developers.",
	"Join our Steam group to receive updates and events\n{blue}https://steamcommunity.com/groups/attackonteufort",
	"Follow us on Twitter for development updates\n{blue}https://twitter.com/attackonteufort",
	"Download the asset pack released on 21 June 2021.\n{blue}https://bit.ly/aot-0621",
	// "Check out our roadmap which includes the known bugs on our radar and the planned features for this gamemode.\n{blue}https://bit.ly/aot-roadmap",
	"Upgrade your loadout at any resupply locker.",
	"Use the upgrades station remotely by calling for medic near a dispenser between waves.",
	// "Watch out! Robots will be teleported outside their spawn if they don't leave spawn after a period of time.",
	"Control points take longer to cap than in normal games.",
	// "The bomb resets on every wave on capture the flag.",
	// "The control point resets to neutral on every wave in KOTH maps.",
	// "The robot timer increases by 1 second for every robot killed if the point is owned by robots in KOTH.",
	// "The human timer increases by 10 seconds for every death if the point is owned by humans in KOTH.",
	// "The payload rolls back to the previous checkpoint on every wave.",
	// "All control points on 5CP maps reset on every wave.",
	// "Robots will be stunned for a few seconds after successfully capturing a point on attack/defend maps.",
	// "There is a small chance that a supply drop will spawn on a robot death.",
}

public Action AOT_ShowTips(Handle hTimer)
{
	char sText[256];
	Format(sText, sizeof(sText), "%s %s", CHAT_TAG, g_sTips[g_iCurrentTip]);
	CPrintToChatAll(iClient, sText);
	
	g_iCurrentTip++;
	if (g_iCurrentTip >= sizeof(g_sTips))
		g_iCurrentTip = 0;
}