// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_DOORS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_DOORS_INCLUDED

// The AOT host check: which of a map's doors open by themselves, by the map's
// entity list. One of those that opens right after a capture says nothing
// about the capture, and it may be open or shut at any time.
//  DOOR_TOUCH   a trigger_multiple that is on from the start opens it for
//               whoever stands there (pl_rumble_event, red_respa2_door).
//  DOOR_PASSING a path_track opens it and shuts it again seconds later, each
//               time something on it goes by (pl_moonbase_rc3: the robot toy's
//               red_robot_door_main_silta, all wave long).
//  DOOR_CYCLE   opens itself again each time it has shut (rd_asteroid's
//               vault doors).
// Included from payload.inc.

#define DOOR_TOUCH 1
#define DOOR_PASSING 2
#define DOOR_CYCLE 3

StringMap g_SelfDoors;

public void OnMapInit(const char[] mapName)
{
    delete g_SelfDoors;
    g_SelfDoors = new StringMap();
    char classname[64];
    char off[8];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        if (entry.GetNextKey("classname", classname, sizeof(classname)) == -1)
        {
            classname[0] = '\0';
        }
        if (StrEqual(classname, "trigger_multiple", false))
        {
            if (entry.GetNextKey("StartDisabled", off, sizeof(off)) == -1 || StringToInt(off) == 0)
            {
                NoteSelfDoors(entry, DOOR_TOUCH);
            }
        }
        else if (StrEqual(classname, "path_track", false))
        {
            NoteSelfDoors(entry, DOOR_PASSING);
        }
        else if (strncmp(classname, "func_door", 9, false) == 0)
        {
            NoteCycleDoor(entry);
        }
        delete entry;
    }
}

// OnFullyClosed opens the door itself, by !self or by its own name.
void NoteCycleDoor(EntityLumpEntry entry)
{
    char name[128];
    char value[256];
    char fields[5][128];
    if (entry.GetNextKey("targetname", name, sizeof(name)) == -1)
    {
        return;
    }
    int slot = -1;
    while ((slot = entry.GetNextKey("OnFullyClosed", value, sizeof(value), slot)) != -1)
    {
        if (ExplodeString(value, FindCharInString(value, '\x1b') != -1 ? "\x1b" : ",", fields, sizeof(fields), sizeof(fields[]), true) >= 2
            && (StrEqual(fields[0], "!self", false) || StrEqual(fields[0], name, false)) && (StrEqual(fields[1], "Open", false) || StrEqual(fields[1], "Toggle", false)))
        {
            g_SelfDoors.SetValue(name, DOOR_CYCLE);
        }
    }
}

void NoteSelfDoors(EntityLumpEntry entry, int kind)
{
    char door[128];
    char other[128];
    for (int slot = 0; slot < entry.Length; slot++)
    {
        if (!ReadDoorOutput(entry, slot, "Open", door, sizeof(door)))
        {
            continue;
        }
        bool shuts = kind == DOOR_TOUCH;
        for (int next = 0; !shuts && next < entry.Length; next++)
        {
            shuts = ReadDoorOutput(entry, next, "Close", other, sizeof(other)) && StrEqual(door, other, false);
        }
        if (shuts)
        {
            g_SelfDoors.SetValue(door, kind);
        }
    }
}

// An output of touching or passing that sends this input, each time (-1).
bool ReadDoorOutput(EntityLumpEntry entry, int slot, const char[] input, char[] door, int maxlen)
{
    char key[64];
    char value[256];
    char fields[5][128];
    entry.Get(slot, key, sizeof(key), value, sizeof(value));
    if (strncmp(key, "OnStartTouch", 12, false) != 0 && strncmp(key, "OnTrigger", 9, false) != 0 && strncmp(key, "OnPass", 6, false) != 0)
    {
        return false;
    }
    if (ExplodeString(value, FindCharInString(value, '\x1b') != -1 ? "\x1b" : ",", fields, sizeof(fields), sizeof(fields[]), true) != 5
        || !StrEqual(fields[1], input, false) || StringToInt(fields[4]) != -1)
    {
        return false;
    }
    strcopy(door, maxlen, fields[0]);
    return true;
}

// 0, DOOR_TOUCH, DOOR_PASSING or DOOR_CYCLE.
int GetSelfDoor(int door)
{
    char name[128];
    int kind;
    GetEntPropString(door, Prop_Data, "m_iName", name, sizeof(name));
    if (name[0] != '\0' && g_SelfDoors != null)
    {
        g_SelfDoors.GetValue(name, kind);
    }
    return kind;
}

// Open for a moment only: something goes by, or somebody stands at it.
bool IsDoorPassing(int door)
{
    int kind = GetSelfDoor(door);
    return kind == DOOR_PASSING || kind == DOOR_CYCLE || (kind == DOOR_TOUCH && IsDoorInUse(door, 250.0));
}

// Somebody alive within range units of the door's middle.
bool IsDoorInUse(int door, float range)
{
    float middle[3];
    float mins[3];
    float maxs[3];
    float at[3];
    GetEntPropVector(door, Prop_Data, "m_vecAbsOrigin", middle);
    GetEntPropVector(door, Prop_Data, "m_vecMins", mins);
    GetEntPropVector(door, Prop_Data, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        middle[axis] += (mins[axis] + maxs[axis]) * 0.5;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client))
        {
            GetClientAbsOrigin(client, at);
            if (GetVectorDistance(at, middle) < range)
            {
                return true;
            }
        }
    }
    return false;
}

void PrintGate(int entity)
{
    char name[128];
    char classname[32];
    GetEntityClassname(entity, classname, sizeof(classname));
    if (StrEqual(classname, "func_door"))
    {
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        PrintToServer("[HOSTCHECK] DOOR id=%d name=%s self=%d in_use=%d state=%d after_capture=%.1f", GetEntProp(entity, Prop_Data, "m_iHammerID"), name, GetSelfDoor(entity), IsDoorInUse(entity, 250.0),
            GetEntProp(entity, Prop_Data, "m_toggle_state"), GetGameTime() - g_LastCapture);
    }
}
