/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2020 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		
**/
	
char g_sTips[][] =
{
	"%TAG% This gamemode is currently in beta testing. We would like to obtain your feedback on what we could add to this gamemode.",
	"%TAG% Join our Steam group to receive updates and events\n{blue}https://steamcommunity.com/groups/attackonteufort",
	"%TAG% Follow us on Twitter for development updates\n{blue}https://twitter.com/attackonteufort",
	"%TAG% Download the Attack on Teufort asset pack released on 21 June.\n{blue}https://bit.ly/aot-0621",
	"%TAG% Check out our roadmap which includes the known bugs on our radar and the planned features for this gamemode.\n{blue}https://bit.ly/aot-roadmap",
	"%TAG% Share with us what you think of this gamemode and what you want to see added.\n{blue}https://bit.ly/aot-feedback",
	"%TAG% You can install the Attack on Teufort asset pack automatically by connecting to the content distributor server.\n{blue}download.titan.tf:11111",
	"%TAG% Complete Attack on Teufort {blue}/challenges{white} while playing to earn more rewards.",
	"%TAG% Upgrade your weapons and armor at the resupply locker.",
	"%TAG% You can remotely use the upgrades station by calling for medic near a dispenser between waves.",
	"%TAG% Watch out! Robots will be teleported outside their spawn if they don't leave spawn after a period of time.",
	"%TAG% Control points take longer to cap than normal games.",
	"%TAG% The bomb resets on every wave in CTF.",
	"%TAG% The point resets to neutral on every wave in KOTH.",
	// "%TAG% The robot timer increases by 1 second for every robot killed if the point is owned by robots in KOTH.",
	// "%TAG% The human timer increases by 10 seconds for every death if the point is owned by humans in KOTH.",
	// "%TAG% The payload rolls back to the previous checkpoint on every wave.",
	"%TAG% All points on 5CP reset on every wave.",
	"%TAG% Robots will be stunned for a few seconds after successfully capturing a point on attack/defend maps.",
	"%TAG% There is a small chance that a supply drop will spawn on a robot death.",
}

public Action AOT_ShowTips(Handle hTimer)
{
	for (int iClient = 1; iClient <= MaxClients; iClient++)
	{
		if (IsValidClient(iClient) && !IsFakeClient(iClient))
		{
			char sText[256];
			Format(sText, sizeof(sText), "%s", g_sTips[g_iCurrentTip]);
			
			ReplaceString(sText, sizeof(sText), "%TAG%", CHAT_TAG);
			CPrintToChat(iClient, sText);
		}
	}
			
	g_iCurrentTip++;
	if (g_iCurrentTip >= sizeof(g_sTips))
		g_iCurrentTip = 0;
}