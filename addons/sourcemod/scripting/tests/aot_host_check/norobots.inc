// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_NOROBOTS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_NOROBOTS_INCLUDED

// The AOT host check: why a running wave has no robot. NOROBOTS_AFTER seconds
// into wave 1 with no robot spawned, it prints the wave and each "spawnbot"
// point, with the test TF2 makes before it spawns a robot there: a player's
// box, 5 units larger all round, must be free at the point or up to a stair
// step above it.
//   [HOSTCHECK] NOROBOTS map=<map> state=<round state> between=<0|1>
//               edicts=<edicts in use> bots=<no team>/<spectator>/<red>/<blu>
//               enemies=<left in the wave>
//               points=<spawnbot points> on=<enabled> room=<with room>
//   [HOSTCHECK] NOROBOTS-NAV points=<n> no_area=<off the mesh>
//               no_spawning=<on a nav area marked "no spawning">
//   [HOSTCHECK] NOROBOTS-POINT at=<x>,<y>,<z> off=<0|1> team=<n>
//               lift=<units up to the first free height; -1 none> hit=<class>
// Included from robots.inc.

#define NOROBOTS_AFTER 25
#define NOROBOTS_STEP 18.0

void WatchNoRobots(int spawned, int ticks)
{
    if (ticks != NOROBOTS_AFTER || spawned > 0)
    {
        return;
    }
    int teams[4];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsFakeClient(client))
        {
            teams[GetClientTeam(client)]++;
        }
    }
    int points;
    int enabled;
    int room;
    char name[64];
    int point = -1;
    while ((point = FindEntityByClassname(point, "info_player_teamspawn")) != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        if (!StrEqual(name, "spawnbot", false))
        {
            continue;
        }
        points++;
        bool off = GetEntProp(point, Prop_Data, "m_bDisabled") != 0;
        enabled += off ? 0 : 1;
        float at[3];
        GetEntPropVector(point, Prop_Data, "m_vecAbsOrigin", at);
        char hit[64];
        float lift = RobotRoomLift(at, hit, sizeof(hit));
        room += lift >= 0.0 ? 1 : 0;
        PrintToServer("[HOSTCHECK] NOROBOTS-POINT at=%.0f,%.0f,%.0f off=%d team=%d lift=%.0f hit=%s",
            at[0], at[1], at[2], off, GetEntProp(point, Prop_Send, "m_iTeamNum"), lift, hit);
    }
    // TF2 spawns no robot on a nav area marked against it (Mann vs. Machine's
    // own maps mark none). Only a script can read the mark of the live mesh.
    int script = CreateEntityByName("logic_script");
    if (script != -1)
    {
        DispatchSpawn(script);
        SetVariantString("local n=0,none=0,bad=0,s=null;while(s=Entities.FindByName(s,\"spawnbot\")){n++;local a=NavMesh.GetNavArea(s.GetOrigin()+Vector(0,0,18),120);if(!a)none++;else if(a.HasAttributeTF(Constants.FTFNavAttributeType.TF_NAV_NO_SPAWNING))bad++;}printl(\"[HOSTCHECK] NOROBOTS-NAV points=\"+n+\" no_area=\"+none+\" no_spawning=\"+bad)");
        AcceptEntityInput(script, "RunScriptCode");
        RemoveEntity(script);
    }
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] NOROBOTS map=%s state=%d between=%d edicts=%d bots=%d/%d/%d/%d enemies=%d points=%d on=%d room=%d",
        map, view_as<int>(GameRules_GetRoundState()), resource != -1 ? GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") : -1,
        GetEntityCount(), teams[0], teams[1], teams[2], teams[3], resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveEnemyCount") : -1, points, enabled, room);
}

// Units above at where TF2's test box is free, or -1; hit is what is in the
// way at the point itself.
float RobotRoomLift(const float at[3], char[] hit, int maxlen)
{
    static const float mins[3] = {-29.0, -29.0, 0.0};
    static const float maxs[3] = {29.0, 29.0, 87.0};
    strcopy(hit, maxlen, "-");
    for (float lift = 0.0; lift <= NOROBOTS_STEP; lift += 3.0)
    {
        float from[3];
        from = at;
        from[2] += lift;
        TR_TraceHullFilter(from, from, mins, maxs, MASK_PLAYERSOLID, RobotRoomFilter);
        if (!TR_DidHit())
        {
            return lift;
        }
        int entity = TR_GetEntityIndex();
        if (lift == 0.0 && entity >= 0 && IsValidEntity(entity))
        {
            GetEntityClassname(entity, hit, maxlen);
        }
    }
    return -1.0;
}

public bool RobotRoomFilter(int entity, int mask)
{
    return entity < 1 || entity > MaxClients;
}
