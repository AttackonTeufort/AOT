// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of one of TF2's own MvM missions (a stock Valve .pop file) on a
// normal map (#16), bots only, on a test server (sv_lan 1). Run by
// tools/stock-pop-lane-win.sh, which sets aot_popfile to the mission and starts
// the server with -aot_stockpop_test_mission <mission>:
//   1. a stand-in bot joins the humans' side (RED, or BLU on a map AOT loads
//      reversed) and readies up; it takes no damage;
//   2. wave 1: the robots alone for -aot_stockpop_test_robots seconds (default
//      120) from the first robot on: how close they get to the goal AOT gives
//      them (robot_goal; the humans' intel on a flag map), the points and intel
//      they take, how far the cart goes, a lost wave;
//   3. the stand-in kills every robot until TF2 says the wave is complete (a
//      lost wave is first started again), then readies until the next wave
//      begins, and watches its robots come;
//   4. with -aot_stockpop_test_tanks 1 (default): the first wave of the
//      mission's own file with a Tank is started (tf_mvm_jump_to_wave, as an
//      admin would). On a payload map its Tank must start at the cart, move
//      and stay on the track; elsewhere no Tank may come, the wave panel shows
//      none and the Tank squad sends a Giant Heavy instead (mission_tanks.inc);
//   5. one line, then quit:
//   [STOCKTEST] RESULT map=<map> mission=<wanted> loaded=<what AOT loaded>
//               popfile=<what TF2 runs> ... pass=<0|1> failed=<checks>

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define FORCE_AFTER 70
#define GIVE_UP_AFTER 160
#define WIN_SECONDS 480
#define NEXT_SECONDS 150
#define NEXT_WATCH 20
#define JUMP_AFTER 5
#define JUMP_SECONDS 150
#define TANK_WAIT 200
#define TANK_FOLLOW 20
// The robots count as going for the goal once the nearest is this much nearer than at the start.
#define CLOSER_UNITS 400.0
// A Tank on a payload map starts this close to the cart, moves this far, and stays this close to the track.
#define TANK_START_GAP 400.0
#define TANK_MOVED 150.0
#define TANK_TRACK_GAP 200.0

#define STEP_WAIT 0
#define STEP_ROBOTS 1
#define STEP_RETRY 2
#define STEP_WIN 3
#define STEP_NEXT 4
#define STEP_JUMP 5
#define STEP_TANK 6
#define STEP_DONE 7

int g_Step;
int g_Ticks;
int g_StepTicks;
int g_StandIn;
bool g_Mission;
char g_Wanted[64];
char g_Loaded[64];
int g_Wave1;
int g_RunningWave;
int g_WonWave;
int g_NextWave;
int g_Lost;
int g_Spawns;
int g_RobotTicks;
int g_NextSpawns;
int g_Killed;
char g_FirstRobots[192];
// The goal AOT gives the robots (robot_goal), and the nearest robot to it.
bool g_GoalKnown;
float g_Goal[3];
char g_GoalKind[16];
float g_GoalFirst;
float g_GoalBest;
int g_Captures;
int g_RobotPickups;
int g_Objective;
bool g_CartKnown;
float g_CartStart[3];
float g_CartFar;
// The mission's own file: its waves, its first wave with a Tank and that wave's Tanks.
int g_FileWaves;
int g_TankWave;
int g_TankCount;
bool g_Payload;
int g_NoTank;
bool g_TankWaveBegan;
int g_TankRef;
int g_TankSpawnTick;
float g_TankFrom[3];
float g_TankStartGap;
float g_TankMoved;
float g_TankTrackGap;
int g_TankNodes;
int g_TankOff;
int g_TankSkips;
int g_TankBosses;
int g_Panel;
int g_Giants;

public Plugin myinfo =
{
    name = "AOT stock mission test",
    author = "AOT contributors",
    description = "Bots-only in-game test of a stock Valve MvM mission on a normal map",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("player_spawn", Event_Spawn);
    HookEvent("teamplay_point_captured", Event_Captured);
    HookEvent("teamplay_flag_event", Event_Flag);
}

public void OnMapStart()
{
    g_Step = STEP_WAIT;
    g_Ticks = 0;
    g_StepTicks = 0;
    g_StandIn = 0;
    g_Mission = false;
    g_Loaded[0] = '\0';
    g_Wave1 = 0;
    g_RunningWave = 0;
    g_WonWave = 0;
    g_NextWave = 0;
    g_Lost = 0;
    g_Spawns = 0;
    g_RobotTicks = 0;
    g_NextSpawns = 0;
    g_Killed = 0;
    g_FirstRobots[0] = '\0';
    g_GoalKnown = false;
    g_GoalFirst = -1.0;
    g_GoalBest = -1.0;
    g_Captures = 0;
    g_RobotPickups = 0;
    g_Objective = 0;
    g_CartKnown = false;
    g_CartFar = 0.0;
    g_NoTank = 0;
    g_TankWaveBegan = false;
    g_TankRef = INVALID_ENT_REFERENCE;
    g_TankSpawnTick = 0;
    g_TankStartGap = -1.0;
    g_TankMoved = 0.0;
    g_TankTrackGap = -1.0;
    g_TankNodes = 0;
    g_TankOff = 0;
    g_TankSkips = 0;
    g_TankBosses = 0;
    g_Panel = 0;
    g_Giants = 0;
    GetCommandLineParam("-aot_stockpop_test_mission", g_Wanted, sizeof(g_Wanted), "");
    g_Payload = FindEntityByClassname(-1, "team_train_watcher") != -1;
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    strcopy(g_Loaded, sizeof(g_Loaded), popfile);
    g_Payload = FindEntityByClassname(-1, "team_train_watcher") != -1;
    ReadMissionFile(popfile);
    PrintToServer("[STOCKTEST] mission loaded map=%s mission=%s wanted=%s human_team=%d payload=%d waves=%d tank_wave=%d tanks=%d",
        map, popfile, g_Wanted, AOT_GetHumanTeam(), g_Payload, g_FileWaves, g_TankWave, g_TankCount);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "robot_goal"))
    {
        ReadGoal(detail);
    }
    else if (StrEqual(kind, "aot_objective") && StrContains(detail, "result=ignored") == -1)
    {
        g_Objective++;
    }
    else if (StrEqual(kind, "aot_no_tank"))
    {
        int at = StrContains(detail, " tanks=");
        g_NoTank = at != -1 ? StringToInt(detail[at + 7]) : 0;
    }
    else if (StrEqual(kind, "aot_tank_node"))
    {
        g_TankNodes++;
    }
    else if (StrEqual(kind, "aot_tank_offtrack"))
    {
        g_TankOff++;
    }
    else if (StrEqual(kind, "aot_tank_skip"))
    {
        g_TankSkips++;
    }
}

// "kind=<kind> index=<n> x=<x> y=<y> z=<z>"
void ReadGoal(const char[] detail)
{
    char parts[5][32];
    // Only wave 1's goal counts: the robots are measured in that wave.
    if (g_Step > STEP_ROBOTS || ExplodeString(detail, " ", parts, sizeof(parts), sizeof(parts[])) < 5)
    {
        return;
    }
    float goal[3];
    goal[0] = StringToFloat(parts[2][2]);
    goal[1] = StringToFloat(parts[3][2]);
    goal[2] = StringToFloat(parts[4][2]);
    // AOT traces the goal again as robots spawn: only a goal elsewhere starts the measure over.
    if (g_GoalKnown && GetVectorDistance(goal, g_Goal) < 1.0)
    {
        return;
    }
    strcopy(g_GoalKind, sizeof(g_GoalKind), parts[0][5]);
    g_Goal = goal;
    g_GoalKnown = true;
    g_GoalFirst = -1.0;
    g_GoalBest = -1.0;
}

// The waves of the mission's own file, and its first wave with a Tank.
void ReadMissionFile(const char[] mission)
{
    g_FileWaves = 0;
    g_TankWave = 0;
    g_TankCount = 0;
    char path[PLATFORM_MAX_PATH];
    AOT_FormatPopfilePath(mission, path, sizeof(path));
    File file = OpenFile(path, "r", true, NULL_STRING);
    if (file == null)
    {
        PrintToServer("[STOCKTEST] cannot read %s", path);
        return;
    }
    char line[1024];
    char token[128];
    char key[64];
    int depth;
    int waveDepth = -1;
    while (!file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        int comment = StrContains(line, "//");
        if (comment != -1)
        {
            line[comment] = '\0';
        }
        TrimString(line);
        if (line[0] == '#')
        {
            continue;
        }
        int at = 0;
        while (at != -1 && line[at] != '\0')
        {
            int next = BreakString(line[at], token, sizeof(token));
            at = next == -1 ? -1 : at + next;
            if (token[0] == '\0')
            {
                continue;
            }
            if (StrEqual(token, "{"))
            {
                depth++;
                if (waveDepth == -1 && depth == 2 && StrEqual(key, "Wave", false))
                {
                    waveDepth = depth;
                    g_FileWaves++;
                }
                key[0] = '\0';
            }
            else if (StrEqual(token, "}"))
            {
                if (depth == waveDepth)
                {
                    waveDepth = -1;
                }
                depth = depth > 0 ? depth - 1 : 0;
                key[0] = '\0';
            }
            else if (key[0] == '\0')
            {
                strcopy(key, sizeof(key), token);
                if (waveDepth != -1 && StrEqual(token, "Tank", false) && (g_TankWave == 0 || g_TankWave == g_FileWaves))
                {
                    g_TankWave = g_FileWaves;
                    g_TankCount++;
                }
            }
            else
            {
                key[0] = '\0';
            }
        }
    }
    delete file;
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    int wave = Wave();
    char popfile[PLATFORM_MAX_PATH];
    RunningPopfile(popfile, sizeof(popfile));
    PrintToServer("[STOCKTEST] wave began wave=%d step=%d popfile=%s t=%d", wave, g_Step, popfile, g_Ticks);
    g_RunningWave = wave;
    switch (g_Step)
    {
        case STEP_WAIT:
        {
            g_Wave1 = wave;
            NextStep(STEP_ROBOTS);
        }
        case STEP_RETRY:
        {
            NextStep(STEP_WIN);
        }
        case STEP_NEXT:
        {
            if (g_NextWave == 0 && wave > g_WonWave)
            {
                g_NextWave = wave;
                g_StepTicks = 0;
            }
        }
        case STEP_JUMP:
        {
            g_TankWaveBegan = true;
            NextStep(STEP_TANK);
        }
    }
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, and on a wave jump.
    if (g_Step != STEP_ROBOTS && g_Step != STEP_WIN)
    {
        return;
    }
    g_Lost++;
    PrintToServer("[STOCKTEST] WAVE-FAILED wave=%d step=%d after %d s captures=%d pickups=%d objective=%d cart=%.0f", g_RunningWave, g_Step, g_StepTicks,
        g_Captures, g_RobotPickups, g_Objective, g_CartFar);
    NextStep(STEP_RETRY);
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    PrintToServer("[STOCKTEST] WAVE-COMPLETE wave=%d step=%d killed=%d t=%d", g_RunningWave, g_Step, g_Killed, g_Ticks);
    if (g_Step == STEP_ROBOTS || g_Step == STEP_WIN)
    {
        g_WonWave = g_RunningWave;
        NextStep(STEP_NEXT);
    }
}

public void Event_Spawn(Event event, const char[] name, bool dontBroadcast)
{
    int userid = event.GetInt("userid");
    if (g_Step >= STEP_ROBOTS && g_Step != STEP_DONE)
    {
        // The populator names the bot as it spawns: read it a frame later.
        RequestFrame(Frame_Spawned, userid);
    }
}

public void Frame_Spawned(int userid)
{
    int client = GetClientOfUserId(userid);
    if (!IsRobot(client) || !IsPlayerAlive(client))
    {
        return;
    }
    char robot[64];
    GetClientName(client, robot, sizeof(robot));
    switch (g_Step)
    {
        case STEP_ROBOTS, STEP_RETRY, STEP_WIN:
        {
            g_Spawns++;
            if (g_Spawns <= 4)
            {
                Format(g_FirstRobots, sizeof(g_FirstRobots), "%s%s%s", g_FirstRobots, g_Spawns > 1 ? "," : "", robot);
            }
        }
        case STEP_NEXT:
        {
            g_NextSpawns += g_NextWave != 0 ? 1 : 0;
        }
        case STEP_TANK:
        {
            if (StrContains(robot, "Giant Heavy", false) != -1)
            {
                g_Giants++;
                PrintToServer("[STOCKTEST] TANK-WAVE giant %d \"%s\" health=%d t=%d", g_Giants, robot, GetClientHealth(client), g_StepTicks);
            }
        }
    }
}

public void Event_Captured(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step >= STEP_ROBOTS && event.GetInt("team") == RobotSide())
    {
        g_Captures++;
        PrintToServer("[STOCKTEST] point %d captured by the robots t=%d", event.GetInt("cp"), g_StepTicks);
    }
}

public void Event_Flag(Event event, const char[] name, bool dontBroadcast)
{
    int client = event.GetInt("player");
    int type = event.GetInt("eventtype");
    if (g_Step < STEP_ROBOTS || !IsRobot(client) || (type != 1 && type != 2))
    {
        return;
    }
    if (type == 1)
    {
        g_RobotPickups++;
    }
    else
    {
        g_Captures++;
    }
    PrintToServer("[STOCKTEST] flag event type=%d by robot %d t=%d", type, client, g_StepTicks);
}

void NextStep(int step)
{
    g_Step = step;
    g_StepTicks = 0;
}

bool IsRobot(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == RobotSide();
}

int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

int RobotSide()
{
    return HumanSide() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

int Wave()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
}

bool IsBetweenWaves()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 && GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") != 0;
}

void RunningPopfile(char[] popfile, int maxlen)
{
    popfile[0] = '\0';
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource != -1)
    {
        GetEntPropString(resource, Prop_Send, "m_iszMvMPopfileName", popfile, maxlen);
    }
}

int StandIn()
{
    int client = GetClientOfUserId(g_StandIn);
    if (client > 0 && IsClientInGame(client))
    {
        if (GetClientTeam(client) != HumanSide())
        {
            JoinSide(client);
        }
        return client;
    }
    // TF2 would kick an idle stand-in.
    ServerCommand("mp_idledealmethod 0");
    client = CreateFakeClient("Stock Test");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    if (HumanSide() == view_as<int>(TFTeam_Blue))
    {
        // On a reversed map AOT counts BLU's humans for the ready-up.
        ServerCommand("aot_test_human #%d 1", g_StandIn);
        ServerExecute();
    }
    JoinSide(client);
    SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    return client;
}

void JoinSide(int client)
{
    ChangeClientTeam(client, HumanSide());
    TF2_SetPlayerClass(client, TFClass_Soldier, false, true);
    TF2_RespawnPlayer(client);
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

void Ready(int standIn)
{
    if (standIn <= 0 || g_StepTicks % 5 != 0)
    {
        return;
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    FakeClientCommand(standIn, "tournament_player_readystate 1");
}

// The stand-in kills every robot, and the Tanks too when tanks is true.
void KillRobots(int standIn, bool tanks)
{
    if (standIn <= 0)
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client == standIn || !IsRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, standIn, standIn, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            // An uber or a spawn shield takes no damage.
            ForcePlayerSuicide(client);
        }
        g_Killed++;
    }
    int tank = -1;
    while (tanks && (tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        SDKHooks_TakeDamage(tank, standIn, standIn, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
    }
}

public Action Timer_Tick(Handle timer)
{
    if (g_Step == STEP_DONE)
    {
        return Plugin_Stop;
    }
    g_Ticks++;
    g_StepTicks++;
    if (!g_Mission)
    {
        if (g_Ticks >= GIVE_UP_AFTER)
        {
            return Finish("no mission loaded");
        }
        return Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    switch (g_Step)
    {
        case STEP_WAIT:
        {
            Ready(standIn);
            if (g_StepTicks == FORCE_AFTER)
            {
                // TF2 sometimes takes the ready and starts no countdown.
                PrintToServer("[STOCKTEST] no wave yet; starting the round");
                GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
            }
            if (g_StepTicks >= GIVE_UP_AFTER)
            {
                return Finish("no wave began");
            }
        }
        case STEP_ROBOTS:
        {
            MeasureGoal();
            MeasureCart();
            if (g_StepTicks % 15 == 0)
            {
                PrintState();
            }
            // The watch runs from the first robot on (a mission's first squad may come late), within a limit.
            int watch = GetCommandLineParamInt("-aot_stockpop_test_robots", 120);
            g_RobotTicks += g_Spawns > 0 ? 1 : 0;
            if (g_RobotTicks >= watch || g_StepTicks >= watch + 120)
            {
                PrintState();
                PrintToServer("[STOCKTEST] the robots' watch is over; the stand-in wins the wave");
                NextStep(STEP_WIN);
            }
        }
        case STEP_RETRY:
        {
            Ready(standIn);
            if (g_StepTicks >= NEXT_SECONDS)
            {
                return Finish("the lost wave did not begin again");
            }
        }
        case STEP_WIN:
        {
            if (IsBetweenWaves())
            {
                Ready(standIn);
            }
            else
            {
                KillRobots(standIn, true);
            }
            if (g_StepTicks % 30 == 0)
            {
                PrintState();
            }
            if (g_StepTicks >= WIN_SECONDS)
            {
                return Finish("the wave was not won in time");
            }
        }
        case STEP_NEXT:
        {
            if (g_NextWave == 0)
            {
                Ready(standIn);
                if (g_StepTicks >= NEXT_SECONDS)
                {
                    return Finish("the next wave did not begin");
                }
            }
            else if (g_StepTicks >= NEXT_WATCH)
            {
                PrintToServer("[STOCKTEST] wave %d: %d robots came in %d s", g_NextWave, g_NextSpawns, NEXT_WATCH);
                if (g_TankWave == 0 || GetCommandLineParamInt("-aot_stockpop_test_tanks", 1) == 0)
                {
                    return Finish("");
                }
                NextStep(STEP_JUMP);
            }
        }
        case STEP_JUMP:
        {
            if (g_StepTicks == 1)
            {
                KillRobots(standIn, true);
            }
            else if (g_StepTicks == JUMP_AFTER)
            {
                PrintToServer("[STOCKTEST] jumping to wave %d, the mission's first with a Tank (%d Tanks)", g_TankWave, g_TankCount);
                int flags = GetCommandFlags("tf_mvm_jump_to_wave");
                SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
                ServerCommand("tf_mvm_jump_to_wave %d", g_TankWave);
                ServerExecute();
                SetCommandFlags("tf_mvm_jump_to_wave", flags);
            }
            else if (g_StepTicks > JUMP_AFTER)
            {
                Ready(standIn);
            }
            if (g_StepTicks >= JUMP_SECONDS)
            {
                return Finish("");
            }
        }
        case STEP_TANK:
        {
            return TankTick(standIn);
        }
    }
    return Plugin_Continue;
}

Action TankTick(int standIn)
{
    int panel = CountPanelTanks();
    g_Panel = panel > g_Panel ? panel : g_Panel;
    KillRobots(standIn, false);
    int tank = FindEntityByClassname(-1, "tank_boss");
    if (tank != -1 && g_TankRef == INVALID_ENT_REFERENCE)
    {
        g_TankRef = EntIndexToEntRef(tank);
        g_TankSpawnTick = g_StepTicks;
        g_TankBosses++;
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", g_TankFrom);
        int cart = FindEntityByClassname(-1, "func_tracktrain");
        if (cart != -1)
        {
            float at[3];
            GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
            g_TankStartGap = GetVectorDistance(at, g_TankFrom);
        }
        PrintToServer("[STOCKTEST] TANK-WAVE tank came t=%d at %.0f,%.0f,%.0f health=%d cart_gap=%.0f payload=%d", g_StepTicks,
            g_TankFrom[0], g_TankFrom[1], g_TankFrom[2], GetEntProp(tank, Prop_Data, "m_iHealth"), g_TankStartGap, g_Payload);
    }
    if (g_StepTicks % 15 == 0)
    {
        PrintToServer("[STOCKTEST] TANK-WAVE t=%d panel=%d giants=%d tanks_seen=%d nodes=%d offtrack=%d skips=%d", g_StepTicks, g_Panel, g_Giants,
            g_TankBosses, g_TankNodes, g_TankOff, g_TankSkips);
    }
    if (g_Payload && g_TankRef != INVALID_ENT_REFERENCE && g_StepTicks - g_TankSpawnTick >= TANK_FOLLOW)
    {
        int followed = EntRefToEntIndex(g_TankRef);
        if (followed > MaxClients && IsValidEntity(followed))
        {
            float now[3];
            GetEntPropVector(followed, Prop_Data, "m_vecAbsOrigin", now);
            g_TankMoved = GetVectorDistance(now, g_TankFrom);
            g_TankTrackGap = TrackGap(now);
        }
        return Finish("");
    }
    if (!g_Payload && g_Giants > 0 && g_StepTicks >= 15)
    {
        return Finish("");
    }
    if (g_StepTicks >= TANK_WAIT)
    {
        return Finish("");
    }
    return Plugin_Continue;
}

// How close a point is to the map's track (every path_track and the next it leads to).
float TrackGap(const float point[3])
{
    float best = -1.0;
    float from[3];
    float to[3];
    int node = -1;
    while ((node = FindEntityByClassname(node, "path_track")) != -1)
    {
        int next = GetEntPropEnt(node, Prop_Data, "m_pnext");
        if (next == -1)
        {
            continue;
        }
        GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", from);
        GetEntPropVector(next, Prop_Data, "m_vecAbsOrigin", to);
        float gap = SegmentGap(point, from, to);
        if (best < 0.0 || gap < best)
        {
            best = gap;
        }
    }
    return best;
}

float SegmentGap(const float point[3], const float from[3], const float to[3])
{
    float along[3];
    float off[3];
    SubtractVectors(to, from, along);
    SubtractVectors(point, from, off);
    float length = GetVectorDotProduct(along, along);
    float share = length > 0.0 ? GetVectorDotProduct(off, along) / length : 0.0;
    share = share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share);
    float nearest[3];
    for (int axis = 0; axis < 3; axis++)
    {
        nearest[axis] = from[axis] + along[axis] * share;
    }
    return GetVectorDistance(point, nearest);
}

// Tank icons in the wave panel.
int CountPanelTanks()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return 0;
    }
    char icon[64];
    int count;
    for (int slot = 0; slot < 24; slot++)
    {
        GetEntPropString(resource, Prop_Send, slot < 12 ? "m_iszMannVsMachineWaveClassNames" : "m_iszMannVsMachineWaveClassNames2", icon, sizeof(icon), slot % 12);
        count += StrContains(icon, "tank", false) != -1 ? 1 : 0;
    }
    return count;
}

// The nearest robot to the goal, from the robots' first seconds on.
void MeasureGoal()
{
    if (!g_GoalKnown && !FlagGoal())
    {
        return;
    }
    float origin[3];
    float nearest = -1.0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        float gap = GetVectorDistance(origin, g_Goal);
        if (nearest < 0.0 || gap < nearest)
        {
            nearest = gap;
        }
    }
    if (nearest < 0.0)
    {
        return;
    }
    if (g_GoalFirst < 0.0)
    {
        g_GoalFirst = nearest;
    }
    if (g_GoalBest < 0.0 || nearest < g_GoalBest)
    {
        g_GoalBest = nearest;
    }
}

// AOT traces no robot_goal on a flag map: there the goal is the humans' intel, which the robots take.
bool FlagGoal()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (GetEntProp(flag, Prop_Send, "m_iTeamNum") == HumanSide())
        {
            GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", g_Goal);
            strcopy(g_GoalKind, sizeof(g_GoalKind), "intel");
            g_GoalKnown = true;
            g_GoalFirst = -1.0;
            g_GoalBest = -1.0;
            return true;
        }
    }
    return false;
}

void MeasureCart()
{
    int cart = FindEntityByClassname(-1, "func_tracktrain");
    if (!g_Payload || cart == -1)
    {
        return;
    }
    float at[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    if (!g_CartKnown)
    {
        g_CartKnown = true;
        g_CartStart = at;
    }
    float far = GetVectorDistance(at, g_CartStart);
    g_CartFar = far > g_CartFar ? far : g_CartFar;
}

int CountRobots()
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        count += IsRobot(client) && IsPlayerAlive(client) ? 1 : 0;
    }
    return count;
}

void GoalName(char[] name, int maxlen)
{
    if (g_GoalKnown)
    {
        strcopy(name, maxlen, g_GoalKind);
    }
    else
    {
        strcopy(name, maxlen, "none");
    }
}

void PrintState()
{
    char goal[16];
    GoalName(goal, sizeof(goal));
    PrintToServer("[STOCKTEST] STATE step=%d t=%d wave=%d robots=%d spawns=%d goal=%s nearest_first=%.0f nearest_best=%.0f captures=%d pickups=%d objective=%d cart=%.0f lost=%d killed=%d",
        g_Step, g_StepTicks, Wave(), CountRobots(), g_Spawns, goal, g_GoalFirst, g_GoalBest, g_Captures, g_RobotPickups, g_Objective, g_CartFar, g_Lost, g_Killed);
}

Action Finish(const char[] stopped)
{
    g_Step = STEP_DONE;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    char popfile[PLATFORM_MAX_PATH];
    RunningPopfile(popfile, sizeof(popfile));
    char failed[256];
    if (!StrEqual(g_Loaded, g_Wanted, false))
    {
        StrCat(failed, sizeof(failed), "mission,");
    }
    if (g_Wanted[0] == '\0' || StrContains(popfile, g_Wanted, false) == -1)
    {
        StrCat(failed, sizeof(failed), "popfile,");
    }
    if (g_Wave1 == 0)
    {
        StrCat(failed, sizeof(failed), "wave,");
    }
    if (g_Spawns == 0)
    {
        StrCat(failed, sizeof(failed), "robots,");
    }
    bool closer = g_GoalFirst >= 0.0 && g_GoalFirst - g_GoalBest >= CLOSER_UNITS;
    int went = closer || g_Captures > 0 || g_RobotPickups > 0 || g_Objective > 0 || g_CartFar >= 100.0 || g_Lost > 0 ? 1 : 0;
    if (!went)
    {
        StrCat(failed, sizeof(failed), "goal,");
    }
    if (g_WonWave == 0)
    {
        StrCat(failed, sizeof(failed), "won,");
    }
    if (g_NextWave == 0)
    {
        StrCat(failed, sizeof(failed), "next,");
    }
    // -1: no Tank in the mission (or not checked), 0 failed, 1 passed.
    int tank = -1;
    if (g_TankWave != 0 && GetCommandLineParamInt("-aot_stockpop_test_tanks", 1) != 0 && g_NextWave != 0)
    {
        if (g_Payload)
        {
            tank = g_TankRef != INVALID_ENT_REFERENCE && g_TankStartGap >= 0.0 && g_TankStartGap <= TANK_START_GAP && g_TankMoved >= TANK_MOVED
                && g_TankTrackGap >= 0.0 && g_TankTrackGap <= TANK_TRACK_GAP && g_TankSkips == 0 ? 1 : 0;
        }
        else
        {
            tank = g_TankWaveBegan && g_TankBosses == 0 && g_Panel == 0 && g_Giants > 0 && g_NoTank > 0 ? 1 : 0;
        }
        if (tank == 0)
        {
            StrCat(failed, sizeof(failed), "tank,");
        }
    }
    if (stopped[0] != '\0')
    {
        PrintToServer("[STOCKTEST] stopped: %s", stopped);
    }
    int length = strlen(failed);
    bool pass = length == 0;
    if (pass)
    {
        strcopy(failed, sizeof(failed), "none");
    }
    else
    {
        failed[length - 1] = '\0';
    }
    char goal[16];
    GoalName(goal, sizeof(goal));
    char side[4];
    strcopy(side, sizeof(side), HumanSide() == view_as<int>(TFTeam_Blue) ? "blu" : "red");
    PrintToServer("[STOCKTEST] RESULT map=%s mission=%s loaded=%s popfile=%s side=%s payload=%d wave1=%d robots=%d first=%s goal=%s nearest=%.0f->%.0f captures=%d pickups=%d objective=%d cart=%.0f lost=%d won=%d next=%d next_robots=%d killed=%d file_waves=%d tank_wave=%d tanks=%d no_tank=%d tank_began=%d tank_seen=%d panel=%d giants=%d tank_gap=%.0f tank_moved=%.0f track_gap=%.0f nodes=%d offtrack=%d skips=%d tank=%d pass=%d failed=%s",
        map, g_Wanted, g_Loaded, popfile, side, g_Payload, g_Wave1, g_Spawns, g_FirstRobots,
        goal, g_GoalFirst, g_GoalBest, g_Captures, g_RobotPickups, g_Objective, g_CartFar, g_Lost, g_WonWave, g_NextWave, g_NextSpawns, g_Killed,
        g_FileWaves, g_TankWave, g_TankCount, g_NoTank, g_TankWaveBegan, g_TankBosses, g_Panel, g_Giants, g_TankStartGap, g_TankMoved, g_TankTrackGap, g_TankNodes, g_TankOff,
        g_TankSkips, tank, pass, failed);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
