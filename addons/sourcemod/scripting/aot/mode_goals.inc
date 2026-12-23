// Robots play the map's own objective on modes beyond CP, KOTH, CTF and
// payload (#71). Each mode lives in its own goal_<mode>.inc; this file only
// picks the one for the running map.

#define AOT_GOAL_NONE 0
#define AOT_GOAL_RD 1
#define AOT_GOAL_PD 2
#define AOT_GOAL_SD 3
#define AOT_GOAL_PASS 4
#define AOT_GOAL_ARENA 5
#define AOT_GOAL_VSH 6
#define AOT_GOAL_ZI 7

// Which goal_<mode>.inc runs this map. VSH and ZI are scripts on top of a map
// of another mode, so they come first.
int GetAotModeGoal()
{
    if (g_AotMapVariants & AOT_MAPVARIANT_VSH)
    {
        return AOT_GOAL_VSH;
    }
    if (g_AotMapVariants & AOT_MAPVARIANT_ZI)
    {
        return AOT_GOAL_ZI;
    }
    switch (GetAotMapMode())
    {
        case AOT_MAPMODE_RD: return AOT_GOAL_RD;
        case AOT_MAPMODE_PD: return AOT_GOAL_PD;
        case AOT_MAPMODE_SD: return AOT_GOAL_SD;
        case AOT_MAPMODE_PASSTIME: return AOT_GOAL_PASS;
        case AOT_MAPMODE_ARENA: return AOT_GOAL_ARENA;
    }
    return AOT_GOAL_NONE;
}

// The robots' goal from the running mode's file. False when the map has no
// such mode, or the mode has no goal right now.
bool FindAotModeGoal(float origin[3], char[] kind, int maxlen, int &index)
{
    index = -1;
    switch (GetAotModeGoal())
    {
        case AOT_GOAL_RD: return FindAotRdGoal(origin, kind, maxlen);
        case AOT_GOAL_PD: return FindAotPdGoal(origin, kind, maxlen);
        case AOT_GOAL_SD: return FindAotSdGoal(origin, kind, maxlen);
        case AOT_GOAL_PASS: return FindAotPassGoal(origin, kind, maxlen);
        case AOT_GOAL_ARENA: return FindAotArenaGoal(origin, kind, maxlen);
        case AOT_GOAL_VSH: return FindAotVshGoal(origin, kind, maxlen);
        case AOT_GOAL_ZI: return FindAotZiGoal(origin, kind, maxlen);
    }
    return false;
}

// Every AOT tick: the running mode's own upkeep.
void TickAotModeGoals()
{
    switch (GetAotModeGoal())
    {
        case AOT_GOAL_RD: TickAotRd();
        case AOT_GOAL_PD: TickAotPd();
        case AOT_GOAL_SD: TickAotSd();
        case AOT_GOAL_PASS: TickAotPass();
        case AOT_GOAL_ARENA: TickAotArena();
        case AOT_GOAL_VSH: TickAotVsh();
        case AOT_GOAL_ZI: TickAotZi();
    }
}

// Map end: every mode forgets what it kept.
void ResetAotModeGoals()
{
    ResetAotRd();
    ResetAotPd();
    ResetAotSd();
    ResetAotPass();
    ResetAotArena();
    ResetAotVsh();
    ResetAotZi();
}

public Action Timer_AotModeGoals(Handle timer)
{
    TickAotModeGoals();
    return Plugin_Continue;
}

void InitAotModeGoals()
{
    g_CvarAotPdRdScoring = CreateConVar("aot_pd_rd_scoring", "0", "Player Destruction and Robot Destruction maps: pickups are banked TF2's own way, and BLU can take cores. In testing; read as a map starts (0: as in 1.5.10)", _, true, 0.0, true, 1.0);
    CreateTimer(AOT_TICK, Timer_AotModeGoals, _, TIMER_REPEAT);
}
