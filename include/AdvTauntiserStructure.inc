//======//
// INFO //
//======//
public Plugin:myinfo =
{
	name = "Advanced Tauntiser",
	author = "Humbug",
	description = "Brings new fancy taunt effects to the world of TF2.",
	version = VERSION,
	url = "www.humbugtheman.com"
};

//==========//
// INCLUDES //
//==========//
#include <sourcemod>
#include <sdkhooks>
#include <tf2_stocks>
#include <morecolors>
#include <smlib>

//=========//
// GLOBALS //
//=========//
/* Server options */
new Handle:Enabled;
// new Handle:TauntOnly;
// new Handle:NeedCabinet;

/* Conditions */
new Float:Cond[NUM_CONDS][MAXPLAYERS + 1];

/* Taunt tracker */
new bool:Taunted[MAXPLAYERS + 1];

/* Taunt mode information */
new TauntMode[NUM_TYPES][MAXPLAYERS + 1];
new DefaultMode[NUM_TYPES];
new bool:ModeAllowed[NUM_TYPES][MAX_MODES];

/* Store the names of all the taunts */
new String:TypeName[NUM_TYPES][20];
new String:ModeName[NUM_TYPES][MAX_MODES][20];

//=======//
// SETUP //
//=======//
public OnPluginStart()
{
	/* Make console variables */
	CreateConVar("adv_tauntiser_version", VERSION, "Rocket Showdown version number.", FCVAR_NOTIFY);
	Enabled = CreateConVar("sm_adv_tauntiser", "1", "Enables/Disables entire plugin.");
	
	/* Make commands */
	RegConsoleCmd("sm_showdown", CommandTaunts);
	RegConsoleCmd("sm_taunts", CommandTaunts);
	
	/* Create convars for types and modes */
	StartConVars();
	
	/* Listen to happenings */
	AddCommandListener(OnTauntButton, "taunt");
	AddCommandListener(OnTauntButton, "+taunt");
	HookEvent("post_inventory_application", OnCabinet);
	
	/* Initialise things that need to be initialised */
	InitialiseThings();
	PrecacheThings();
	
	/* Initiate ticking down conditions */
	CreateTimer(0.1, CondTick);
}

public OnClientPutInServer(client)
{
	/* Listen to happenings */
	SDKHook(client, SDKHook_OnTakeDamage, ForHurt);
	SDKHook(client, SDKHook_PreThink, OnClientPreThink);
}

InitialiseThings()
{
	/* Go through every type */
	new i;
	while (i < NUM_TYPES)
	{
		NameTypes(i);
		DefaultMode[i] = 0;
		
		/* Go through every mode */
		new j;
		while (j < MAX_MODES)
		{
			NameModes(i, j);
			MakeRule(i, j, true);
			j++;
		}
		i++;
	}
}

//=========//
// CONVARS //
//=========//
public OnDefaultChange(Handle:cvar, const String:oldval[], const String:newval[])
{
	AssignTypes(cvar, StringToInt(newval));
}

public OnAllowedChange(Handle:cvar, const String:oldval[], const String:newval[])
{
	new bool:ruling;
	if (StringToInt(newval) == 1)
		ruling = true;
	
	AssignModes(cvar, ruling);
}

//======//
// MENU //
//======//
/* Makes a menu item for a taunt mode */
AddModesMenuItem(Handle:menu, type, mode)
{
	new String:modeInfo[3];
	IntToString(mode, modeInfo, sizeof(modeInfo));
	AddMenuItem(menu, modeInfo, ModeName[type][mode]);
}

/* Makes a menu item for a taunt type */
AddTypesMenuItem(Handle:menu, type)
{
	new String:typeInfo[3];
	IntToString(type, typeInfo, sizeof(typeInfo));	
	AddMenuItem(menu, typeInfo, TypeName[type]);
}

/* MENU: STEP ONE */
/* Player has done the taunts command */
/* List of types appears */
public Action:CommandTaunts(client, args)
{
	/* Don't do it if everything is disabled */
	if (!IsSomethingAllowed() || !GetConVarInt(Enabled))
	{
		CPrintToChatEx(client, client, "{teamcolor}Advanced Tauntiser {titanwhite}is currently disabled.");
		return Plugin_Handled;
	}
	
	/* Make that type menu! */
	new Handle:typeMenu = CreateMenu(MenuTypes);
	SetMenuTitle(typeMenu, "Choose which taunt to modify:");
	
	/* Go through all types, adding the allowed ones to the menu */
	new i;
	while (i < NUM_TYPES)
	{
		if (IsTypeAllowed(i))
			AddTypesMenuItem(typeMenu, i);

		i++;
	}
	SetMenuExitButton(typeMenu, true);
	DisplayMenu(typeMenu, client, MENU_TIME_FOREVER);
	return Plugin_Handled;
}

/* MENU: STEP TWO */
/* Player has chosen a type */
/* List of modes appears */
public MenuTypes(Handle:typeMenu, MenuAction:action, client, choice)
{
	if (action == MenuAction_Select)
	{
		/* Find out which type the player has chosen */
		new String:choiceInfo[3];
		GetMenuItem(typeMenu, choice, choiceInfo, sizeof(choiceInfo));
		new type = StringToInt(choiceInfo);
		
		/* Make that mode menu! */
		new Handle:modeMenu = CreateMenu(MenuModes);
		SetMenuTitle(modeMenu, TypeName[type]);
		
		/* Add all allowed modes to menu */
		new i;
		while (i < MAX_MODES)
		{
			if (IsModeAllowed(type, i))
				AddModesMenuItem(modeMenu, type, i);
			
			i++;
		}
		SetMenuExitButton(modeMenu, true);
		DisplayMenu(modeMenu, client, MENU_TIME_FOREVER);
	}
}

/* MENU: STEP THREE */
/* Player has chosen a mode */
public MenuModes(Handle:modeMenu, MenuAction:action, client, choice)
{
	if (action == MenuAction_Select)
	{
		if (GetConVarInt(Enabled))
		{
			/* Find out the type */
			new String:typeName[20];
			GetMenuTitle(modeMenu, typeName, sizeof(typeName));
			new type = GetTypeFromName(typeName)
			
			if (type != -1)
			{
				/* Find out the mode */
				new String:choiceInfo[3];
				GetMenuItem(modeMenu, choice, choiceInfo, sizeof(choiceInfo));
				new mode = StringToInt(choiceInfo);
				
				/* If mode is still allowed, activate it! */
				if (IsModeAllowed(type, mode))
				{
					TauntMode[type][client] = mode;
					CPrintToChatEx(client, client, "{teamcolor}%s %s {titanwhite}mode has been activated.", ModeName[type][mode], TypeName[type]);
				}
				else
					CPrintToChatEx(client, client, "{teamcolor}%s %s {titanwhite}mode is currently disabled.", ModeName[type][mode], TypeName[type]);
			}
		}
		else
			CPrintToChatEx(client, client, "{teamcolor}Advanced Tauntiser {titanwhite}is currently disabled.");
	}
}

/* Finds out a type number from a name */
stock GetTypeFromName(const String:typeName[])
{
	new i;
	while (i < NUM_TYPES)
	{
		if (StrEqual(typeName, TypeName[i]))
			return i;
			
		i++;
	}
	return -1;
}

//============//
// CONDITIONS //
//============//
stock AddCond(client, cond, Float:duration)
{
	if (Cond[cond][client] > 0.0)
		OnAdd(client, cond, true)
	else
		OnAdd(client, cond, false)
		
	Cond[cond][client] = duration;
}

/* Tick down conditions */
public Action:CondTick(Handle:timer)
{
	/* Go through all conditions */
	new i;
	while (i < NUM_CONDS)
	{
		/* Go through all clients */
		new j = 1
		while (j <= MaxClients)
		{
			if (Cond[i][j] > 0.0)
			{
				Cond[i][j] -= 0.1;
				if (Cond[i][j] <= 0.0)
				{
					OnCure(i, j);
					Cond[i][j] = 0.0;
				}
			}
				
			j++;
		}
		i++;
	}
	CreateTimer(0.1, CondTick);
}

public Action:OnCabinet(Handle:event, const String:name[], bool:dontBroadcast)
{
	new client = GetClientOfUserId(GetEventInt(event, "userid"));
	
	/* Reset player conditions */
	new i;
	while (i < NUM_CONDS)
	{
		OnCure(i, client);
		Cond[i][client] = 0.0;
		i++;
	}
}

public OnClientConnected(client)
{
	/* Go through each taunt type, setting the player's modes to the default mode (if the mode is allowed) */
	new i;
	while (i < NUM_TYPES)
	{
		if (IsModeAllowed(i, DefaultMode[i]))
			TauntMode[i][client] = DefaultMode[i];
		else
			TauntMode[i][client] = 0;
		
		i++;
	}
}

//=================//
// TAUNT DETECTION //
//=================//
/* Keep track of when the TAUNT BUTTON is pressed to be able to distinguish between normal taunts and action slot/holiday punch taunts */
public Action:OnTauntButton(client, const String:command[], args)
{
	if (GetConVarInt(Enabled))
		Taunted[client] = true;
	
	return Plugin_Continue;
}

/* Check to see if player is actually TAUNTING when they press the taunt button */
/* We can't do this check in OnTauntButton because the player only starts taunting after that function has ended */
public OnGameFrame()
{
	new i = 1;
	while (i <= MaxClients)
	{
		if (Taunted[i])
		{
			if (IsClientPlaying(i))
			{
				if (!TF2_IsPlayerInCondition(i, TFCond_Taunting))
					Taunted[i] = false;
			}
			else
				Taunted[i] = false;
		}
		i++;
	}
}

/* Check that the taunt button is pressed at the START of the taunt */
public TF2_OnConditionAdded(client, TFCond:condition)
{
	if (GetConVarInt(Enabled))
	{
		if (condition == TFCond_Taunting && Taunted[client])
		{
			Taunted[client] = false;
			OnTaunt(client);
		}
	}
}

//=======//
// RULES //
//=======//
MakeRule(type, mode, bool:ruling)
{
	if (ruling == false)
	{
		if (ModeAllowed[type][mode] != false)
		{
			ModeAllowed[type][mode] = false;
			CheckRule(type, mode);
		}
	}
	/* If mode is not actually a used mode slot, set it to not allowed */
	else if (StrEqual(ModeName[type][mode], ""))
	{
		ModeAllowed[type][mode] = false;
	}
	else
	{
		ModeAllowed[type][mode] = ruling;
	}	
}

/* Checks if anyone is in a mode when it becomes disabled, and puts them in normal mode */
CheckRule(type, mode)
{
	/* Look through each client */
	new i = 1;
	while (i <= MaxClients)
	{
		if (TauntMode[type][i] == mode)
		{
			TauntMode[type][i] = NORMAL;
			CPrintToChatEx(i, i, "{teamcolor}%s %s{titanwhite} mode has been disabled so you have been put into {teamcolor}Normal %s{titanwhite} mode.", ModeName[type][mode], TypeName[type], TypeName[type]);
		}
		i++;
	}
}

/* Checks if at least one mode is allowed */
bool:IsSomethingAllowed()
{
	new i;
	while (i < NUM_TYPES)
	{
		if (IsTypeAllowed(i))
			return true;
			
		i++;
	}
	return false;
}

/* Checks whether anything in a certain type is allowed */
bool:IsTypeAllowed(type)
{
	new i = 1;
	while (i < MAX_MODES)
	{
		if (IsModeAllowed(type, i))
			return true;
			
		i++;
	}
	return false;
}

/* Checks to see if a mode is allowed */
bool:IsModeAllowed(type, mode)
{
	if (mode == 0)
		return true;
		
	return ModeAllowed[type][mode];
}

//===============//
// USEFUL CHECKS //
//===============//
/* Checks if we can do schtuff with a client or not */
stock bool:IsClientPlaying(client)
{
	if (!IsClientConnected(client))
		return false;
	
	if (!IsClientInGame(client))
		return false;
				
	if (!IsPlayerAlive(client))
		return false;
		
	return true;
}

stock bool:IsValidTaunter(client)
{
	if (!IsClientPlaying(client))
		return false;
		
	if (!TF2_IsPlayerInCondition(client, TFCond_Taunting))
		return false;
	
	return true;
}

stock bool:IsValidClient(client)
{
	if (client == 0 || client > MaxClients)
		return false;
		
	return true;
}