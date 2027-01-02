// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_SPARE_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_SPARE_INCLUDED

// AOT: spare robot spawn points for a mission switched to after the load.
// Included from aot.sp.
//
// A mission can name a spawn point no mission file had when the map loaded:
// its file was added after the load, or the server has more spawn names than
// a map gets (spawn_catalog.inc). A point a plugin makes then is deleted on
// the next round restart, and the mission stops sending robots
// (spawn_names.inc). So every AOT map comes with a few unused points. A
// mission that needs an unknown name takes a slot of them: its points get
// that name now, and again whenever TF2 makes the map's entities anew on a
// round restart, which is before it reads the mission again.

#define AOT_SPARE_NAME "aot_spare"

// The spawn name each slot stands in for; "" while it is free.
char g_AotSpareNames[AOT_SPARE_SLOTS][64];

void ResetAotSpareSpawns()
{
    for (int slot = 0; slot < AOT_SPARE_SLOTS; slot++)
    {
        g_AotSpareNames[slot][0] = '\0';
    }
}

// While the map loads: every slot's points, at the first robot spawns.
void AppendAotSpareSpawns(ArrayList origins, ArrayList angles, bool robotsRed)
{
    for (int slot = 0; slot < AOT_SPARE_SLOTS; slot++)
    {
        AppendAotSpawnCopies(AOT_SPARE_NAME, origins, angles, AOT_COMMON_SPAWN_COPIES, robotsRed, slot);
    }
}

// The slot a spawn point belongs to, or -1 for any other spawn point.
int GetAotSpareSlot(int entity)
{
    int slot = GetEntProp(entity, Prop_Data, "m_iHammerID") - AOT_SPARE_HAMMER_BASE;
    return slot >= 0 && slot < AOT_SPARE_SLOTS * 2 ? slot % AOT_SPARE_SLOTS : -1;
}

// The team of the robots one of AOT's own points is for, by its Hammer ID; 0
// for any other spawn point.
int GetAotSpawnIdSide(int hammer)
{
    int spare = hammer - AOT_SPARE_HAMMER_BASE;
    if (spare >= 0 && spare < AOT_SPARE_SLOTS * 2)
    {
        return spare < AOT_SPARE_SLOTS ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
    }
    int side = hammer - AOT_SIDE_HAMMER_BASE;
    return side == 0 ? view_as<int>(TFTeam_Blue) : (side == 1 ? view_as<int>(TFTeam_Red) : 0);
}

// Gives the slot's points its name. The number of points named.
int NameAotSpareSlot(int slot)
{
    int named;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (GetAotSpareSlot(entity) == slot)
        {
            DispatchKeyValue(entity, "targetname", g_AotSpareNames[slot]);
            named++;
        }
    }
    return named;
}

// A slot for a spawn name the map has not got: a free one, else one whose
// name the mission being loaded (needed: its spawn names) does not use. The
// number of points that now have the name; 0 when no slot is left or the map
// came without spare points.
int TakeAotSpareSlot(const char[] name, StringMap needed)
{
    int slot = -1;
    int dummy;
    for (int index = 0; index < AOT_SPARE_SLOTS; index++)
    {
        if (g_AotSpareNames[index][0] == '\0')
        {
            slot = index;
            break;
        }
        if (slot == -1 && !needed.GetValue(g_AotSpareNames[index], dummy))
        {
            slot = index;
        }
    }
    if (slot == -1)
    {
        return 0;
    }
    strcopy(g_AotSpareNames[slot], sizeof(g_AotSpareNames[]), name);
    int named = NameAotSpareSlot(slot);
    if (named == 0)
    {
        g_AotSpareNames[slot][0] = '\0';
    }
    return named;
}

// Every entity as it is made (aot.sp's OnEntityCreated): a spawn point of an
// AOT map is looked at once it has its keys.
void HandleAotSpareEntity(int entity, const char[] classname)
{
    if (g_AotPlanned && StrEqual(classname, "info_player_teamspawn"))
    {
        SDKHook(entity, SDKHook_SpawnPost, OnAotSpareSpawnPost);
    }
}

// A point of the side not played goes (side_live.inc). A taken slot's point
// was made again with the map: it gets its name back. One the mission sends no
// robots to starts switched off (IsAotSpareSpawnPoint, spawn_names.inc).
public void OnAotSpareSpawnPost(int entity)
{
    if (DropAotOtherSideSpawn(entity))
    {
        return;
    }
    int slot = GetAotSpareSlot(entity);
    if (slot != -1 && g_AotSpareNames[slot][0] != '\0')
    {
        DispatchKeyValue(entity, "targetname", g_AotSpareNames[slot]);
    }
    if (IsAotSpareSpawnPoint(entity))
    {
        SetEntProp(entity, Prop_Data, "m_bDisabled", 1);
    }
}
