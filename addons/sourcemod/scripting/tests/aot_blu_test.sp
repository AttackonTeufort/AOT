// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of the humans attacking as BLU (epic #91), bots only (sv_lan 1),
// run by tools/blu-lane-win.sh with aot_team_start blu and aot_blu_role attack.
// Three stand-in bots join BLU and count as humans (aot_test_human); they take
// no damage. Two waves are played:
//   1. Before wave 1: the gates (#78), the doors the map's setup timer opens
//      (aot_blu_test/gates.inc), are looked at every second and must stay
//      shut. Stand-in "Dead" is moved out of BLU's spawn room into RED's: AOT
//      must put it back inside (the exit blocker). Then all ready up.
//   2. Wave 1: the gates must open. Stand-in "Keep" goes to the first spot AOT
//      gave a defending robot, ahead of BLU (#77), and stays there. The robots
//      play alone for -aot_blu_test_watch seconds (default 45), then the
//      stand-ins kill them until the wave is won, BLU's clock paused.
//   3. Between the waves: the gates must be shut again. A second after the
//      wave, before AOT holds BLU's humans in their room, "Keep" goes ahead
//      again and "Room" goes into the
//      robots' spawn room. "Dead" dies just before wave 2.
//   4. Wave 2 (#76): "Keep" must still stand where it stood, "Room" must be out
//      of the robots' spawn room, "Dead" alive again. The gates must open.
//      The robots play for 30 s, then one line and the server quits:
//   [BLUTEST] RESULT map=<map> gates=<n> ... pass=<0|1> failed=<checks>
// All waves: each robot ROBOT_LOOK s after its spawn must be out of RED's
// spawn room, and every line the announcer broadcasts is printed (#75).

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define HOLD_AT 18
#define HOLD_LOOK 4
#define READY_AT 26
#define FORCE_AFTER 90
#define GIVE_UP_AFTER 200
#define WIN_SECONDS 600
#define WAIT2_GATES_FROM 4
#define ROOM_AT 8
#define KEEP2_AT 4
#define READY2_AT 14
#define AFTER_BEGIN 6
#define KEEP_GAP 48.0
#define WAVE2_WATCH 30

#define STEP_WAIT1 0
#define STEP_PLAY1 1
#define STEP_WAIT2 2
#define STEP_PLAY2 3
#define STEP_DONE 4

#define KEEP 0
#define ROOM 1
#define DEAD 2

char g_Names[3][16] ={ "BLU Keep", "BLU Room", "BLU Dead" };

int g_Step;
int g_Ticks;
int g_StepTicks;
bool g_Mission;
int g_Wave;
int g_Waves;
int g_Lost;
int g_Restarts;
int g_StandIn[3];
// Gates: on the map, most open between waves (each wait), open at each start and AFTER_BEGIN s into it.
int g_Gates;
int g_OpenBetween[3];
int g_Looks[3];
int g_OpenAtStart[3];
int g_OpenAfter[3] = { -1, -1, -1 };
// The exit blocker.
int g_Hold = -1;
int g_HeldTraces;
// Wave 2's start.
bool g_HasSpot;
float g_Spot[3];
bool g_KeepMoved;
float g_KeepAt[3];
int g_Kept = -1;
int g_KeptEnd = -1;
int g_KeepDied;
int g_RoomIn = -1;
int g_RoomOut = -1;
int g_DeadAtStart = -1;
int g_DeadBack = -1;
int g_W2Stayed = -1;
int g_W2Dead = -1;
int g_W2Moved = -1;
// Robots and the announcer (aot_blu_test/watch.inc).
int g_Robots;
int g_Looked;
int g_Stuck;
int g_Placed;
int g_Freed;
int g_NoSpot;
float g_GoalNear = -1.0;
float g_GoalFar;
int g_AllDeadSilenced;
int g_LinesSilenced;
int g_MutedHeard;
char g_Lines[600];

#include "aot_blu_test/gates.inc"
#include "aot_blu_test/watch.inc"
#include "aot_blu_test/standins.inc"

public Plugin myinfo =
{
    name = "AOT BLU attack test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the humans attacking as BLU",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_WaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", Event_RoundStart, EventHookMode_PostNoCopy);
    HookEvent("player_spawn", Event_Spawn);
    HookEvent("player_death", Event_Death);
    HookEvent("player_team", Event_Team);
    HookEvent("teamplay_broadcast_audio", Event_Audio, EventHookMode_Pre);
}

public void OnMapStart()
{
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    int total;
    CountOpenGates(total);
    g_Gates = total;
    char names[256];
    GateNameList(names, sizeof(names));
    PrintToServer("[BLUTEST] mission loaded map=%s mission=%s human_team=%d gates=%d names=%s", map, popfile, AOT_GetHumanTeam(), g_Gates, names);
    ServerCommand("tf_mvm_min_players_to_start 1");
    if (g_Step == STEP_WAIT1)
    {
        NextStep(STEP_WAIT1);
    }
}

// ---- Events ---------------------------------------------------------------------

public void Event_WaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    g_Wave = resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
    int slot = g_Step == STEP_WAIT2 ? 2 : 1;
    int total;
    g_OpenAtStart[slot] = CountOpenGates(total);
    PrintToServer("[BLUTEST] wave %d begins: gates open %d of %d, most open while waiting %d in %d looks", g_Wave, g_OpenAtStart[slot], total, g_OpenBetween[slot], g_Looks[slot]);
    if (g_Step == STEP_WAIT2)
    {
        int dead = Stand(DEAD);
        g_DeadAtStart = dead > 0 && !IsPlayerAlive(dead) ? 1 : 0;
        NextStep(STEP_PLAY2);
    }
    else if (g_Step == STEP_WAIT1)
    {
        g_Waves++;
        NextStep(STEP_PLAY1);
    }
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step != STEP_PLAY1)
    {
        return;
    }
    PrintToServer("[BLUTEST] wave %d won", g_Wave);
    // A moment later: AOT's wave end runs after this event.
    CreateTimer(1.0, Timer_AfterWaveEnd, g_KeepMoved, TIMER_FLAG_NO_MAPCHANGE);
    // Keep goes ahead again before wave 2 (#76 looks at wave 2's start).
    g_KeepMoved = false;
    g_Restarts = 0;
    NextStep(STEP_WAIT2);
}

public Action Timer_AfterWaveEnd(Handle timer, any keepMoved)
{
    LookAtKeepAfterEnd(view_as<bool>(keepMoved));
    // Out of BLU's room before AOT closes the gates, 3 s after the wave, and
    // holds who stands in the room: as a living human who stayed out there.
    if (g_HasSpot)
    {
        MoveKeepAhead();
    }
    g_RoomIn = MoveIntoRedRoom(ROOM) ? 1 : 0;
    return Plugin_Stop;
}

void LookAtKeepAfterEnd(bool keepMoved)
{
    int keep = Stand(KEEP);
    float at[3];
    if (!keepMoved)
    {
        PrintToServer("[BLUTEST] Keep never went ahead in wave 1");
        g_KeptEnd = 0;
    }
    else if (g_KeepDied > 0)
    {
        // It takes no damage; its death lines say what killed it.
        g_KeptEnd = 2;
        PrintToServer("[BLUTEST] Keep died %d times in wave 1 or at its end; its place after the wave is not looked at", g_KeepDied);
    }
    else if (keep > 0 && IsPlayerAlive(keep))
    {
        GetClientAbsOrigin(keep, at);
        g_KeptEnd = GetVectorDistance(at, g_KeepAt) <= KEEP_GAP ? 1 : 0;
        PrintToServer("[BLUTEST] after the wave's end Keep stands %.0f from its spot", GetVectorDistance(at, g_KeepAt));
    }
    else
    {
        g_KeptEnd = 0;
    }
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step == STEP_PLAY1)
    {
        g_Lost++;
        PrintToServer("[BLUTEST] wave %d lost; played again", g_Wave);
        NextStep(STEP_WAIT1);
    }
}

public void Event_RoundStart(Event event, const char[] name, bool dontBroadcast)
{
    g_Restarts++;
}

public void Event_Spawn(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 spawns a robot on BLU; AOT moves it to RED a frame later.
    CreateTimer(0.5, Timer_RobotSpawned, event.GetInt("userid"), TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_RobotSpawned(Handle timer, int userid)
{
    int client = GetClientOfUserId(userid);
    if (client > 0 && IsPlayerAlive(client))
    {
        NoteRobotSpawn(client);
    }
    return Plugin_Stop;
}

// ---- The tick -------------------------------------------------------------------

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
        return g_Ticks >= GIVE_UP_AFTER ? Finish("no mission loaded") : Plugin_Continue;
    }
    if (g_Step != STEP_WAIT1 || g_StepTicks >= JOIN_AFTER)
    {
        for (int index = 0; index < 3; index++)
        {
            JoinStandIn(index);
        }
    }
    LookAtRobots();
    switch (g_Step)
    {
        case STEP_WAIT1:
        {
            LookAtGates(1, 3);
            if (g_StepTicks == HOLD_AT)
            {
                MoveIntoRedRoom(DEAD);
            }
            if (g_StepTicks == HOLD_AT + HOLD_LOOK)
            {
                int dead = Stand(DEAD);
                g_Hold = dead > 0 && IsPlayerAlive(dead) && IsInRoomOf(dead, view_as<int>(TFTeam_Blue)) ? 1 : 0;
                PrintToServer("[BLUTEST] exit blocker: Dead is %s BLU's spawn room %d s after it was moved out", g_Hold ? "back in" : "not in", HOLD_LOOK);
            }
            Wait(READY_AT);
        }
        case STEP_PLAY1:
        {
            if (g_StepTicks == AFTER_BEGIN)
            {
                NoteOpenAfter(1);
            }
            if (!g_KeepMoved && g_HasSpot)
            {
                MoveKeepAhead();
            }
            int watch = GetCommandLineParamInt("-aot_blu_test_watch", 45);
            if (g_StepTicks == watch)
            {
                PauseRoundTimers();
            }
            if (g_StepTicks >= watch)
            {
                KillRobots();
            }
            if (g_StepTicks >= WIN_SECONDS)
            {
                return Finish("wave 1 was not won");
            }
        }
        case STEP_WAIT2:
        {
            LookAtGates(2, WAIT2_GATES_FROM);
            if (!g_KeepMoved && g_HasSpot && g_StepTicks >= KEEP2_AT)
            {
                MoveKeepAhead();
            }
            if (g_StepTicks == ROOM_AT && g_RoomIn != 1)
            {
                g_RoomIn = MoveIntoRedRoom(ROOM) ? 1 : 0;
            }
            KillDeadBeforeStart();
            Wait(READY2_AT);
        }
        case STEP_PLAY2:
        {
            if (g_StepTicks == 3)
            {
                LookAtWave2Start();
            }
            if (g_StepTicks == AFTER_BEGIN)
            {
                NoteOpenAfter(2);
            }
            if (g_StepTicks >= WAVE2_WATCH)
            {
                return Finish("");
            }
        }
    }
    return Plugin_Continue;
}

void NextStep(int step)
{
    g_Step = step;
    g_StepTicks = 0;
}

void LookAtGates(int slot, int from)
{
    if (g_StepTicks < from)
    {
        return;
    }
    int total;
    int open = CountOpenGates(total);
    g_Gates = total > g_Gates ? total : g_Gates;
    g_Looks[slot]++;
    g_OpenBetween[slot] = open > g_OpenBetween[slot] ? open : g_OpenBetween[slot];
}

void NoteOpenAfter(int slot)
{
    int total;
    g_OpenAfter[slot] = CountOpenGates(total);
    PrintToServer("[BLUTEST] wave %d: gates open %d of %d after %d s", g_Wave, g_OpenAfter[slot], total, AFTER_BEGIN);
}

// Ready up from readyAt on; a stuck countdown is started, a wave that never comes gives up.
void Wait(int readyAt)
{
    if (g_StepTicks >= readyAt && g_StepTicks % 5 == 0)
    {
        for (int index = 0; index < 3; index++)
        {
            int client = Stand(index);
            if (client > 0)
            {
                FakeClientCommand(client, "tournament_player_readystate 1");
            }
        }
    }
    if (g_StepTicks == FORCE_AFTER)
    {
        PrintToServer("[BLUTEST] no wave yet; starting the round");
        GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
    }
    if (g_StepTicks >= GIVE_UP_AFTER)
    {
        Finish("no wave began");
    }
}

// ---- The result ---------------------------------------------------------------------

Action Finish(const char[] stopped)
{
    g_Step = STEP_DONE;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    char objective[16];
    bool payload = AOT_GetObjective(objective, sizeof(objective)) == AOT_Objective_Payload;
    char failed[256];
    if (g_Waves == 0 || g_Wave < 2)
    {
        StrCat(failed, sizeof(failed), "waves,");
    }
    // Shut up to the wave's start; at mvm_begin_wave AOT may already have opened them.
    if (g_Gates > 0 && (g_OpenBetween[1] > 0 || g_OpenBetween[2] > 0))
    {
        StrCat(failed, sizeof(failed), "gates_shut,");
    }
    if (g_Gates > 0 && (g_OpenAfter[1] <= 0 || g_OpenAfter[2] <= 0))
    {
        StrCat(failed, sizeof(failed), "gates_open,");
    }
    if (g_Hold != 1)
    {
        StrCat(failed, sizeof(failed), "hold,");
    }
    // keep_end 2: Keep died in wave 1 or at its end (it takes no damage; its death lines say why), so wave 2's start decides.
    if (g_Kept != 1 || g_KeptEnd == 0 || g_KeptEnd == -1)
    {
        StrCat(failed, sizeof(failed), "keep,");
    }
    if (g_RoomIn == 1 && g_RoomOut != 1)
    {
        StrCat(failed, sizeof(failed), "room,");
    }
    if (g_DeadBack != 1)
    {
        StrCat(failed, sizeof(failed), "dead,");
    }
    if (g_Robots == 0 || g_Stuck > 0 || (payload && g_Placed == 0))
    {
        StrCat(failed, sizeof(failed), "robots,");
    }
    if (g_MutedHeard > g_LinesSilenced)
    {
        StrCat(failed, sizeof(failed), "announcer,");
    }
    if (stopped[0] != '\0')
    {
        PrintToServer("[BLUTEST] stopped: %s", stopped);
        StrCat(failed, sizeof(failed), "stopped,");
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
    PrintToServer("[BLUTEST] RESULT map=%s payload=%d waves=%d wave=%d lost=%d restarts_between=%d gates=%d open_between=%d,%d looks=%d,%d open_at_start=%d,%d open_after=%d,%d hold=%d held_traces=%d keep_end=%d keep_wave2=%d room_in=%d room_out=%d dead_at_start=%d dead_back=%d wave2_stayed=%d wave2_dead=%d wave2_moved=%d robots=%d looked=%d stuck=%d placed=%d freed=%d no_spot=%d goal_dist=%.0f-%.0f all_dead_silenced=%d silenced=%d muted_heard=%d pass=%d failed=%s",
        map, payload, g_Waves, g_Wave, g_Lost, g_Restarts, g_Gates, g_OpenBetween[1], g_OpenBetween[2], g_Looks[1], g_Looks[2], g_OpenAtStart[1], g_OpenAtStart[2],
        g_OpenAfter[1], g_OpenAfter[2], g_Hold, g_HeldTraces, g_KeptEnd, g_Kept, g_RoomIn, g_RoomOut, g_DeadAtStart, g_DeadBack, g_W2Stayed, g_W2Dead, g_W2Moved,
        g_Robots, g_Looked, g_Stuck, g_Placed, g_Freed, g_NoSpot, g_GoalNear, g_GoalFar, g_AllDeadSilenced, g_LinesSilenced, g_MutedHeard, pass, failed);
    PrintToServer("[BLUTEST] lines heard: %s", g_Lines[0] != '\0' ? g_Lines : "-");
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
