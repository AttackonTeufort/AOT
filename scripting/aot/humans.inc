// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HUMANS_INCLUDED
    #endinput
#endif
#define _AOT_HUMANS_INCLUDED

// AOT: the play mode (who the humans play for) and the helpers every module
// with humans on BLU uses. Mann vs. Machine was made for humans on RED only:
// TF2 keeps humans off BLU, and many of its rules look at the team, not at
// "is a bot" (infinite ammo, no health or ammo packs, robot voices; see
// Valve's source, tf_player.cpp RemoveAmmo and tf_powerup.cpp ValidTouch).
// The modules that make BLU playable all start from these helpers.
// Included from aot.sp.

// What the humans play (aot_mode):
//   defend   Mann vs. Machine as TF2 made it: humans defend on RED.
//   mixed    each human picks RED or BLU; BLU humans attack with the robots.
//   team     all humans play one side together: RED or BLU, picked at
//            random when a map loads; a vote switches it (team_side.inc).
//            With humans on BLU the game is reversed: the map loads with
//            its teams swapped (map_swap.inc), the mission's robots play
//            RED and attack, and the humans defend as BLU (robot_team.inc).
// The values match AOT_Mode in include/aot.inc.
#define AOT_MODE_DEFEND 0
#define AOT_MODE_MIXED 1
#define AOT_MODE_TEAM 2

ConVar g_CvarAotMode;
// The mode in play. A change to aot_mode waits for the end of a wave: a
// running wave keeps the teams it started with.
int g_AotMode = AOT_MODE_TEAM;
// Team mode: the side every human plays this map (team_side.inc).
int g_AotHumanSide = view_as<int>(TFTeam_Red);
int g_AotPendingMode = -1;
// The pending mode was asked for before the map had its gamerules (a host
// plugin's AOT_SetMode or aot_mode as plugins load): the map's start applies
// it rather than reading aot_mode over it.
bool g_AotModeAskedBeforeMap;
// The map's tf_gamerules entity, once found (HasAotGameRules).
int g_AotGameRulesRef = INVALID_ENT_REFERENCE;

// A bot that an automated test drives as a stand-in for a human
// (aot_test_human): AOT treats it as a human and TF2 does too, because its
// FL_FAKECLIENT flag (CBasePlayer::IsBot) is cleared.
bool g_AotTestHuman[MAXPLAYERS + 1];

void InitAotHumans()
{
    g_CvarAotMode = CreateConVar("aot_mode", "team", "Who the humans play: team (all humans on one side, random each map, a vote switches it), defend (RED only, as TF2 made it), mixed (each human picks RED or BLU)");
    g_CvarAotMode.AddChangeHook(OnAotModeCvarChanged);
    RegAdminCmd("aot_test_human", Command_AotTestHuman, ADMFLAG_ROOT, "aot_test_human <#userid> <0|1>: an automated test drives this bot as a human");
}

// ---- The mode -------------------------------------------------------------------

int ParseAotMode(const char[] value)
{
    if (StrEqual(value, "defend", false) || StrEqual(value, "0"))
    {
        return AOT_MODE_DEFEND;
    }
    if (StrEqual(value, "mixed", false) || StrEqual(value, "1"))
    {
        return AOT_MODE_MIXED;
    }
    if (!StrEqual(value, "team", false) && !StrEqual(value, "2"))
    {
        LogError("AOT: aot_mode \"%s\" is not team, defend or mixed; playing team", value);
    }
    return AOT_MODE_TEAM;
}

void GetAotModeName(int mode, char[] name, int maxlen)
{
    switch (mode)
    {
        case AOT_MODE_DEFEND: strcopy(name, maxlen, "defend");
        case AOT_MODE_MIXED: strcopy(name, maxlen, "mixed");
        default: strcopy(name, maxlen, "team");
    }
}

int GetAotMode()
{
    return g_AotMode;
}

// Humans may be on BLU now: mixed mode, or team mode with the humans' side
// BLU.
bool AotModeAllowsBluHumans()
{
    return g_AotMode == AOT_MODE_MIXED || (g_AotMode == AOT_MODE_TEAM && g_AotHumanSide == view_as<int>(TFTeam_Blue));
}

// Team mode with the humans on BLU defending (aot_blu_role defend): the map
// loaded with its teams swapped and the robots play RED (map_swap.inc,
// robot_team.inc). Set only while the map loads, so it always matches the
// map's teams.
bool IsAotReversed()
{
    return g_AotMapSwapped;
}

// Team mode with the humans on BLU attacking (aot_blu_role attack): the map
// keeps its teams, the humans play BLU's objective and the robots defend as
// RED (blu_attack.inc). Set only while the map loads.
bool IsAotBluAttack()
{
    return g_AotBluAttack;
}

// The map loaded for humans on BLU, attacking or defending.
bool IsAotLoadedBlu()
{
    return g_AotMapSwapped || g_AotBluAttack;
}

// The robots play RED: reversed, or with the humans attacking as BLU.
bool IsAotRobotsRed()
{
    return IsAotLoadedBlu();
}

// The team the mission's robots play: BLU, or RED with the humans on BLU.
int GetAotRobotTeam()
{
    return IsAotRobotsRed() ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

// The team of the players the robots fight: the other one.
int GetAotTargetTeam()
{
    return IsAotRobotsRed() ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

// The map's attacking side, whose objective counts (the cart it pushes, the
// points it takes, the hill it holds, the intel it brings home): BLU, or RED
// on a reversed map. The robots' team, except with the humans attacking.
int GetAotAttackSide()
{
    return IsAotReversed() ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

// The map's defending side, whose base the attack goes for.
int GetAotDefendTeam()
{
    return IsAotReversed() ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

// A human on BLU who attacks: with the robots (mixed mode) or against them
// (aot_blu_role attack), not one who defends BLU's base (reversed).
bool IsAotAttackingHuman(int client)
{
    return IsAotBluHuman(client) && !IsAotReversed();
}

// Once the server configs have run: aot.cfg and server.cfg may set aot_mode.
void LoadAotModeFromCvar()
{
    bool askedBeforeMap = g_AotModeAskedBeforeMap;
    g_AotModeAskedBeforeMap = false;
    if (askedBeforeMap && g_AotPendingMode != -1)
    {
        RequestAotMode(g_AotPendingMode);
        return;
    }
    char value[16];
    g_CvarAotMode.GetString(value, sizeof(value));
    RequestAotMode(ParseAotMode(value));
}

public void OnAotModeCvarChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    RequestAotMode(ParseAotMode(newValue));
}

// Switches now between waves, or at the end of the running wave.
void RequestAotMode(int mode)
{
    if (mode == g_AotMode)
    {
        g_AotPendingMode = -1;
        return;
    }
    // No map yet: a host plugin set aot_mode or called AOT_SetMode while
    // plugins load. Nothing reads the gamerules now; the map's start switches
    // to the last mode asked for (LoadAotModeFromCvar).
    if (!HasAotGameRules())
    {
        g_AotPendingMode = mode;
        g_AotModeAskedBeforeMap = true;
        return;
    }
    if (IsAotWaveRunning())
    {
        g_AotPendingMode = mode;
        return;
    }
    SetAotMode(mode);
}

// Called when a wave ends (won or lost) and at every map start.
void ApplyAotPendingMode()
{
    if (g_AotPendingMode != -1)
    {
        int mode = g_AotPendingMode;
        g_AotPendingMode = -1;
        SetAotMode(mode);
    }
}

void SetAotMode(int mode)
{
    int old = g_AotMode;
    g_AotMode = mode;
    g_AotPendingMode = -1;
    if (old == mode)
    {
        return;
    }
    char name[16];
    GetAotModeName(mode, name, sizeof(name));
    LogMessage("AOT: mode %s", name);
    AotTrace("mode", "%s", name);
    OnAotModeChanged(old, mode);
}

// ---- Who is who -------------------------------------------------------------------

bool IsAotClient(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client);
}

// A person playing (or a test's stand-in for one), not a bot.
bool IsAotHuman(int client)
{
    return IsAotClient(client) && (!IsFakeClient(client) || g_AotTestHuman[client]) && !IsClientSourceTV(client) && !IsClientReplay(client);
}

bool IsAotBluHuman(int client)
{
    return IsAotHuman(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue);
}

// A bot the mission spawned (a robot). Some missions move robots to RED
// (reprogrammed robots), and reversed team mode plays them all on RED, so
// either team counts.
bool IsAotMissionBot(int client)
{
    return IsAotClient(client) && IsFakeClient(client) && !g_AotTestHuman[client] && !IsClientSourceTV(client) && !IsClientReplay(client)
        && GetClientTeam(client) >= view_as<int>(TFTeam_Red);
}

int CountAotHumans(int team, bool aliveOnly = false)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotHuman(client) && GetClientTeam(client) == team && (!aliveOnly || IsPlayerAlive(client)))
        {
            count++;
        }
    }
    return count;
}

// ---- The game ----------------------------------------------------------------------

// The game runs Mann vs. Machine: an AOT map or an mvm_ map. Humans on BLU
// work on both.
bool IsAotMvmGame()
{
    return HasAotGameRules() && GameRules_GetProp("m_bPlayingMannVsMachine") != 0;
}

// The game rules exist: a map runs. Before the first map there are none and
// GameRules_GetProp throws "Gamerules lookup failed". TF2 makes the rules and
// their tf_gamerules entity together, so the entity stands for them.
bool HasAotGameRules()
{
    if (EntRefToEntIndex(g_AotGameRulesRef) != INVALID_ENT_REFERENCE)
    {
        return true;
    }
    int rules = FindEntityByClassname(-1, "tf_gamerules");
    if (rules == -1)
    {
        return false;
    }
    g_AotGameRulesRef = EntIndexToEntRef(rules);
    return true;
}

int GetAotObjectiveResource()
{
    return FindEntityByClassname(-1, "tf_objective_resource");
}

// A wave is being played (not the setup time between waves).
bool IsAotWaveRunning()
{
    if (!IsAotMvmGame() || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return false;
    }
    int objective = GetAotObjectiveResource();
    return objective != -1 && GetEntProp(objective, Prop_Send, "m_bMannVsMachineBetweenWaves") == 0;
}

// Moves a client to a team. In Mann vs. Machine TF2 sends a human who asks
// for BLU to RED; with the MvM flag off for this one call the change goes
// through as asked (PopExtensions' ChangePlayerTeamMvM does the same). The
// flag is back before anything else runs in the frame.
void SetAotClientTeam(int client, int team)
{
    bool mvm = IsAotMvmGame();
    if (mvm)
    {
        GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    }
    ChangeClientTeam(client, team);
    if (mvm)
    {
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// ---- VScript --------------------------------------------------------------------

// Runs VScript on an entity (as self). TF2's VScript reaches what SourceMod
// alone cannot without gamedata: AddCustomAttribute, AddCurrency, models with
// class animations. It works on 32 and 64 bit servers alike.
void RunAotScript(int entity, const char[] format, any ...)
{
    char code[512];
    VFormat(code, sizeof(code), format, 3);
    SetVariantString(code);
    AcceptEntityInput(entity, "RunScriptCode");
}

// An attribute on a player; duration -1 keeps it until it is removed or the
// player respawns.
void AddAotPlayerAttribute(int client, const char[] name, float value, float duration = -1.0)
{
    RunAotScript(client, "self.AddCustomAttribute(\"%s\", %f, %f)", name, value, duration);
}

void RemoveAotPlayerAttribute(int client, const char[] name)
{
    RunAotScript(client, "self.RemoveCustomAttribute(\"%s\")", name);
}

// ---- Test stand-ins -------------------------------------------------------------

public Action Command_AotTestHuman(int client, int args)
{
    if (args < 2)
    {
        ReplyToCommand(client, "Usage: aot_test_human <#userid> <0|1>");
        return Plugin_Handled;
    }
    char arg[32];
    GetCmdArg(1, arg, sizeof(arg));
    if (arg[0] == '#')
    {
        strcopy(arg, sizeof(arg), arg[1]);
    }
    int target = GetClientOfUserId(StringToInt(arg));
    if (!IsAotClient(target) || !IsFakeClient(target))
    {
        ReplyToCommand(client, "AOT: no bot with userid %s", arg);
        return Plugin_Handled;
    }
    bool on = GetCmdArgInt(2) != 0;
    g_AotTestHuman[target] = on;
    int flags = GetEntityFlags(target);
    SetEntityFlags(target, on ? (flags & ~FL_FAKECLIENT) : (flags | FL_FAKECLIENT));
    AotTrace("test_human", "%N %d", target, on);
    ReplyToCommand(client, "AOT: %N plays as a human: %d", target, on);
    return Plugin_Handled;
}

// TF2 may set FL_FAKECLIENT again when the stand-in spawns.
void RefreshAotTestHuman(int client)
{
    if (IsAotClient(client) && g_AotTestHuman[client])
    {
        SetEntityFlags(client, GetEntityFlags(client) & ~FL_FAKECLIENT);
    }
}

void ForgetAotTestHuman(int client)
{
    g_AotTestHuman[client] = false;
}
