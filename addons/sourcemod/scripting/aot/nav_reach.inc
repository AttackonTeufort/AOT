// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_REACH_INCLUDED
    #endinput
#endif
#define _AOT_NAV_REACH_INCLUDED

// AOT: whether the map's mesh covers the places the teams start from.
// TF2 makes no robot where it finds no nav area, so on a mesh that misses the
// robots' spawns a wave runs with no robots at all. Such meshes exist:
//   - a Halloween or Smissmas map ships one for its boss only (koth_krampus
//     around the point, pd_circus in the underworld, cp_frostwatch on its
//     last stage);
//   - nav_generate starts from the first player spawn in the map's list and
//     goes as far as it can walk. On a map in separate parts that is one part
//     (plr_nightfall_final got its last stage, zi_woods a rooftop), and with
//     the setup gates shut it is one spawn room (pl_snowycoast).
// So AOT looks at the spawn points in the map's entity list before the map
// starts, starts nav_generate at the robots' spawn and opens the gates first
// (nav.inc). That is done once for a map: maps/<map>.aotnav marks it, with the
// side the robots were on. On a map whose bases have no way between them
// (ctf_hellfire) the mesh covers that side's base only, so it is made again
// when the robots start in the other one.
// On a map played in stages the gates between them are shut too, some of them
// locked, and open only as the humans take a stage. So every door of such a
// map stands open while the mesh is made, and a mesh that misses a later
// stage's robot spawns is made again, once. The stages of ctf_haarp have no
// way between them at all, only an elevator that is a closed room: its mesh
// is the first stage, and no robot came in the others. No wave is played on
// a stage like that (attack_stages.inc).
// A mesh AOT made wins over the map's own, as TF2 reads the one in maps/ first.
// Included from nav.inc.

#include <navfile>

// A spawn counts as on the mesh with an area under it, or with the middle of
// one this near (koth_sharkbay's robots start on boxes; they come).
#define AOT_NAV_START_NEAR 600.0
#define AOT_NAV_START_BELOW 160.0

// The mark of a mesh made with the doors between the stages open.
#define AOT_NAV_MARK_STAGES "stages=open"

// The rounds of this map with no mesh where RED starts: the robots, while the
// humans attack as BLU.
ArrayList g_AotNavStagesMissed;

// Where each team starts: 0 the robots, 1 the humans. False when the map's
// entity list has no spawn point to tell from. stages: RED's spawns of every
// round of the map (0) and the round each is for (1).
bool CollectAotStarts(bool robotsRed, ArrayList starts[2], ArrayList stages[2])
{
    ArrayList rounds[2];
    ArrayList roundNames[2];
    for (int side = 0; side < 2; side++)
    {
        starts[side] = new ArrayList(3);
        rounds[side] = new ArrayList(3);
        roundNames[side] = new ArrayList(ByteCountToCells(64));
    }
    ArrayList own = new ArrayList(3);
    StringMap priorities = new StringMap();
    char classname[64];
    char value[64];
    char name[64];
    int length = EntityLump.Length();
    for (int index = 0; index < length; index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        if (StrEqual(classname, "team_control_point_round", false))
        {
            GetAotLumpKey(entry, "targetname", name, sizeof(name));
            GetAotLumpKey(entry, "cpr_priority", value, sizeof(value));
            priorities.SetValue(name, StringToInt(value));
        }
        else if (StrEqual(classname, "info_player_teamspawn", false))
        {
            float at[3];
            GetAotLumpKey(entry, "origin", value, sizeof(value));
            ParseAotOrigin(value, at);
            GetAotLumpKey(entry, "TeamNum", value, sizeof(value));
            int team = StringToInt(value);
            GetAotLumpKey(entry, "targetname", name, sizeof(name));
            if (!robotsRed && StrEqual(name, "spawnbot", false))
            {
                own.PushArray(at, 3);
                delete entry;
                continue;
            }
            GetAotLumpKey(entry, "StartDisabled", value, sizeof(value));
            bool disabled = StringToInt(value) != 0;
            GetAotLumpKey(entry, "controlpoint", value, sizeof(value));
            bool later = disabled || value[0] != '\0';
            bool inRound;
            for (int color = 0; color < 2; color++)
            {
                GetAotLumpKey(entry, color == 0 ? "round_redspawn" : "round_bluespawn", name, sizeof(name));
                if (name[0] != '\0')
                {
                    int side = (color == 0) == robotsRed ? 0 : 1;
                    rounds[side].PushArray(at, 3);
                    roundNames[side].PushString(name);
                    inRound = true;
                }
            }
            if (!inRound && !later && team >= 2)
            {
                starts[(team == 2) == robotsRed ? 0 : 1].PushArray(at, 3);
            }
        }
        delete entry;
    }
    for (int side = 0; side < 2; side++)
    {
        KeepAotFirstRoundStarts(rounds[side], roundNames[side], priorities, starts[side]);
    }
    int red = robotsRed ? 0 : 1;
    stages[0] = rounds[red];
    stages[1] = roundNames[red];
    delete rounds[1 - red];
    delete roundNames[1 - red];
    delete priorities;
    // Robot spawns of the map's own come before BLU's.
    if (own.Length > 0)
    {
        delete starts[0];
        starts[0] = own;
    }
    else
    {
        delete own;
    }
    return starts[0].Length > 0;
}

// The map's file can have the robots start elsewhere ([starts]).
bool UseAotMapStarts(const char[] mapName, bool robotsRed, ArrayList starts)
{
    ArrayList origins = new ArrayList(ByteCountToCells(64));
    ArrayList angles = new ArrayList(ByteCountToCells(64));
    int count = ReadAotMapStarts(mapName, robotsRed, origins, angles);
    char value[64];
    float at[3];
    for (int index = 0; index < count; index++)
    {
        origins.GetString(index, value, sizeof(value));
        ParseAotOrigin(value, at);
        if (index == 0)
        {
            starts.Clear();
        }
        starts.PushArray(at, 3);
    }
    delete origins;
    delete angles;
    return count > 0;
}

// On a map with rounds a team starts at its spawns of the first one.
void KeepAotFirstRoundStarts(ArrayList rounds, ArrayList names, StringMap priorities, ArrayList starts)
{
    char name[64];
    int best = -2147483647;
    float at[3];
    for (int index = 0; index < rounds.Length; index++)
    {
        names.GetString(index, name, sizeof(name));
        int priority;
        priorities.GetValue(name, priority);
        if (priority > best)
        {
            best = priority;
            starts.Clear();
        }
        if (priority == best)
        {
            rounds.GetArray(index, at, 3);
            starts.PushArray(at, 3);
        }
    }
}

void ForgetAotNavStagesMissed()
{
    if (g_AotNavStagesMissed == null)
    {
        g_AotNavStagesMissed = new ArrayList(ByteCountToCells(64));
    }
    g_AotNavStagesMissed.Clear();
}

// Robots cannot start in this round of the map while the humans attack.
bool IsAotNavStageMissed(const char[] round)
{
    char name[64];
    for (int index = 0; g_AotNavStagesMissed != null && index < g_AotNavStagesMissed.Length; index++)
    {
        g_AotNavStagesMissed.GetString(index, name, sizeof(name));
        if (StrEqual(name, round, false))
        {
            return true;
        }
    }
    return false;
}

// Keeps the rounds where RED starts with no area of the mesh, and names them.
// False when the mesh has one in every round.
bool FindAotNavStagesMissed(ArrayList areas, ArrayList stages[2], char[] missed, int maxlen)
{
    missed[0] = '\0';
    StringMap seen = new StringMap();
    ArrayList starts = new ArrayList(3);
    char name[64];
    char other[64];
    float at[3];
    for (int first = 0; first < stages[1].Length; first++)
    {
        stages[1].GetString(first, name, sizeof(name));
        if (!seen.SetValue(name, 1, false))
        {
            continue;
        }
        starts.Clear();
        for (int index = first; index < stages[1].Length; index++)
        {
            stages[1].GetString(index, other, sizeof(other));
            if (StrEqual(name, other))
            {
                stages[0].GetArray(index, at, 3);
                starts.PushArray(at, 3);
            }
        }
        if (!IsAotNavAtStarts(areas, starts))
        {
            g_AotNavStagesMissed.PushString(name);
            Format(missed, maxlen, "%s%s%s", missed, missed[0] != '\0' ? ", " : "", name);
        }
    }
    delete starts;
    delete seen;
    return g_AotNavStagesMissed.Length > 0;
}

// Whether the mesh has an area at one of these places, or there are none.
// Each area's corners are read once and tested against a batch of starts:
// with the starts outside, a big mesh was read again for every start, at map
// start (github.com/AttackonTeufort/AOT/issues/92).
#define AOT_NAV_START_BATCH 32
bool IsAotNavAtStarts(ArrayList areas, ArrayList starts)
{
    float batch[AOT_NAV_START_BATCH][3];
    for (int first = 0; first < starts.Length; first += AOT_NAV_START_BATCH)
    {
        int count = starts.Length - first < AOT_NAV_START_BATCH ? starts.Length - first : AOT_NAV_START_BATCH;
        for (int index = 0; index < count; index++)
        {
            starts.GetArray(first + index, batch[index], 3);
        }
        if (IsAotNavAtBatch(areas, batch, count))
        {
            return true;
        }
    }
    return starts.Length == 0;
}

bool IsAotNavAtBatch(ArrayList areas, float batch[AOT_NAV_START_BATCH][3], int count)
{
    float nearSq = AOT_NAV_START_NEAR * AOT_NAV_START_NEAR;
    int length = areas.Length;
    for (int area = 0; area < length; area++)
    {
        float nwx = GetNavFileFloat(areas, area, NavArea_NwX);
        float nwy = GetNavFileFloat(areas, area, NavArea_NwY);
        float sex = GetNavFileFloat(areas, area, NavArea_SeX);
        float sey = GetNavFileFloat(areas, area, NavArea_SeY);
        float nwz = GetNavFileFloat(areas, area, NavArea_NwZ);
        float nez = GetNavFileFloat(areas, area, NavArea_NeZ);
        float swz = GetNavFileFloat(areas, area, NavArea_SwZ);
        float sez = GetNavFileFloat(areas, area, NavArea_SeZ);
        float centerX = (nwx + sex) * 0.5;
        float centerY = (nwy + sey) * 0.5;
        float centerZ = AotNavCornersZ(nwx, nwy, sex, sey, nwz, nez, swz, sez, centerX, centerY);
        for (int index = 0; index < count; index++)
        {
            float dx = centerX - batch[index][0];
            float dy = centerY - batch[index][1];
            float dz = centerZ - batch[index][2];
            if (dx * dx + dy * dy + dz * dz < nearSq)
            {
                return true;
            }
            if (batch[index][0] >= nwx && batch[index][0] <= sex && batch[index][1] >= nwy && batch[index][1] <= sey
                && FloatAbs(AotNavCornersZ(nwx, nwy, sex, sey, nwz, nez, swz, sez, batch[index][0], batch[index][1]) - batch[index][2]) < AOT_NAV_START_BELOW)
            {
                return true;
            }
        }
    }
    return false;
}

// GetNavFileZ (include/navfile.inc) from corners already read.
float AotNavCornersZ(float nwx, float nwy, float sex, float sey, float nwz, float nez, float swz, float sez, float x, float y)
{
    float u = sex > nwx ? (x - nwx) / (sex - nwx) : 0.0;
    float v = sey > nwy ? (y - nwy) / (sey - nwy) : 0.0;
    u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
    v = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    float northZ = nwz + u * (nez - nwz);
    float southZ = swz + u * (sez - swz);
    return northZ + v * (southZ - northZ);
}

// The map's file places robot spawns by hand: those count, not the map's.
bool HasAotMapFileSpawns(const char[] mapName)
{
    ArrayList file = ReadAotMapFile(mapName);
    bool found;
    AotIniLine line;
    for (int index = 0; file != null && index < file.Length && !found; index++)
    {
        file.GetArray(index, line);
        found = IsAotMapLine(line, AOT_MAP_SECTION_SPAWNS, "spawnbot");
    }
    delete file;
    return found;
}

// The mark of a mesh AOT made from the robots' spawn.
bool WasAotNavMade(const char[] raw)
{
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "maps/%s.aotnav", raw);
    return FileExists(path);
}

// Made from where these robots start: once more would give the same mesh. A
// mark from before 1.5.8 names no side.
bool WasAotNavMadeFor(const char[] raw, bool robotsRed)
{
    return HasAotNavMark(raw, robotsRed ? "robots=red" : "robots=blu");
}

bool HasAotNavMark(const char[] raw, const char[] mark)
{
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "maps/%s.aotnav", raw);
    File file = OpenFile(path, "r");
    if (file == null)
    {
        return false;
    }
    char line[192];
    bool found;
    while (!found && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        found = StrEqual(line, mark);
    }
    delete file;
    return found;
}

void MarkAotNavMade(const char[] raw, bool robotsRed)
{
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "maps/%s.aotnav", raw);
    File file = OpenFile(path, "w");
    if (file == null)
    {
        LogError("AOT could not write %s", path);
        return;
    }
    file.WriteLine("AOT made this map's navigation mesh from the robots' spawn. Delete this file to have it made again.");
    file.WriteLine(robotsRed ? "robots=red" : "robots=blu");
    if (IsAotNavMapStaged())
    {
        file.WriteLine(AOT_NAV_MARK_STAGES);
    }
    delete file;
}

// nav_generate starts at the first player spawn: that one stands where the
// robots start until the mesh is made and the map loads again.
void MoveAotNavSeed(const float seed[3])
{
    int first = FindEntityByClassname(-1, "info_player_teamspawn");
    if (first != -1)
    {
        TeleportEntity(first, seed, NULL_VECTOR, NULL_VECTOR);
    }
}

// The map is played in stages, one after the other.
bool IsAotNavMapStaged()
{
    int first = FindEntityByClassname(-1, "team_control_point_round");
    return first != -1 && FindEntityByClassname(first, "team_control_point_round") != -1;
}

// The doors stay open: the map loads again once the mesh is made.
int OpenAotNavDoors(const char[] classname)
{
    int opened;
    int door = -1;
    while ((door = FindEntityByClassname(door, classname)) != -1)
    {
        if (HasEntProp(door, Prop_Data, "m_flWait"))
        {
            SetEntPropFloat(door, Prop_Data, "m_flWait", -1.0);
        }
        AcceptEntityInput(door, "Unlock");
        AcceptEntityInput(door, "Open");
        opened++;
    }
    return opened;
}

// The setup gates open as after a normal setup, or the mesh ends at them, and
// so do the doors between the stages of a map that has them.
void OpenAotNavGates()
{
    if (IsAotNavMapStaged())
    {
        int opened = OpenAotNavDoors("func_door") + OpenAotNavDoors("func_door_rotating");
        AotTrace("nav_doors", "map=%s opened=%d", g_AotMap, opened);
    }
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (GetEntProp(timer, Prop_Data, "m_iHammerID") != 0 && GetEntProp(timer, Prop_Send, "m_nSetupTimeLength") > 0)
        {
            // Asteroid's gates open a second earlier (setup_gates.inc).
            if (FindEntityByClassname(-1, "tf_logic_robot_destruction") != -1)
            {
                FireEntityOutput(timer, "On1SecRemain", timer);
            }
            FireEntityOutput(timer, "OnSetupFinished", timer);
        }
    }
}
