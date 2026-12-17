// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_LUMP_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_LUMP_INCLUDED

// AOT: what putback_record.inc reads from the map's entity list, before the
// entities exist:
//   - every output that may fire a fixed number of times;
//   - all keys of every entity that the map may remove: a target of Kill or
//     Break, a trigger_once, a relay or a door that removes itself, all that
//     is parented to one of those (a parent takes its children with it), and
//     the parts of a cart that the map blows up at the end of its track.
// A map made of copied pieces gives two entities the same number (Precipice
// has 28 such numbers). AOT tells the map's entities apart by that number, so
// each copy gets its own here.
// Included from putback_record.inc.

// Far above a map's own numbers, and not AOT's spawns' (spawns.inc).
#define AOT_COPY_HAMMER_BASE 2100100000

// An entity that an output parents to another (Hightower's lift clamp takes the
// second push trigger).
enum struct AotCarried
{
    char name[128];
    char carrier[128];
}

// The fields of an output's value ("target,input,parameter,delay,uses"; newer
// maps part them with an escape character). False for any other key.
bool SplitAotOutput(const char[] value, char[] target, int targetSize, char[] input, int inputSize, int &uses)
{
    int part = FindCharInString(value, '\x1b') != -1 ? '\x1b' : ',';
    int seen;
    int first = -1;
    int second = -1;
    int last = -1;
    for (int index = 0; value[index] != '\0'; index++)
    {
        if (value[index] == part)
        {
            first = seen == 0 ? index : first;
            second = seen == 1 ? index : second;
            last = index;
            seen++;
        }
    }
    if (seen < 4)
    {
        return false;
    }
    strcopy(target, first + 1 < targetSize ? first + 1 : targetSize, value);
    int length = second - first;
    strcopy(input, length < inputSize ? length : inputSize, value[first + 1]);
    uses = StringToInt(value[last + 1]);
    return true;
}

// The third field of an output's value.
void GetAotOutputParameter(const char[] value, char[] parameter, int maxlen)
{
    int part = FindCharInString(value, '\x1b') != -1 ? '\x1b' : ',';
    int seen;
    int length;
    for (int index = 0; value[index] != '\0' && seen < 3 && length < maxlen - 1; index++)
    {
        if (value[index] == part)
        {
            seen++;
        }
        else if (seen == 2)
        {
            parameter[length++] = value[index];
        }
    }
    parameter[length] = '\0';
}

bool IsAotKillInput(const char[] input)
{
    return StrEqual(input, "Kill", false) || StrEqual(input, "KillHierarchy", false) || StrEqual(input, "Break", false);
}

// At OnMapInit, after AOT's own changes to the list.
void ReadAotPutBackMap()
{
    ResetAotRecord();
    if (!g_AotPlanned || IsAotMvmMap() || !HasAotLumpClass("team_train_watcher"))
    {
        return;
    }
    for (int map = 0; map < sizeof(g_AotRestartMaps); map++)
    {
        if (StrEqual(g_AotMap, g_AotRestartMaps[map], false))
        {
            return;
        }
    }
    NumberAotCopies();
    g_AotOnceOutputs = new ArrayList(sizeof(AotOnceOutput));
    g_AotKeptKeys = new ArrayList(sizeof(AotKeptKey));
    g_AotTriggerDoors = new StringMap();
    StringMap killed = new StringMap();
    ArrayList carried = new ArrayList(sizeof(AotCarried));
    ReadAotPutBackOutputs(killed, carried);
    while (SpreadAotKilled(killed, carried))
    {
    }
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        KeepAotKillable(entry, killed);
        delete entry;
    }
    delete killed;
    delete carried;
}

bool HasAotLumpClass(const char[] wanted)
{
    char classname[64];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        delete entry;
        if (StrEqual(classname, wanted, false))
        {
            return true;
        }
    }
    return false;
}

// A copy's own number. Not for spawn points: AOT's share theirs on purpose.
void NumberAotCopies()
{
    char classname[64];
    char hammer[16];
    int copies;
    bool seen;
    StringMap numbers = new StringMap();
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        int key = entry.GetNextKey("hammerid", hammer, sizeof(hammer));
        if (key != -1 && !StrEqual(classname, "info_player_teamspawn") && !numbers.SetValue(hammer, true, false) && numbers.GetValue(hammer, seen))
        {
            IntToString(AOT_COPY_HAMMER_BASE + copies, hammer, sizeof(hammer));
            entry.Update(key, NULL_STRING, hammer);
            copies++;
        }
        delete entry;
    }
    delete numbers;
    if (copies > 0)
    {
        AotTrace("aot_putback_copies", "map=%s copies=%d", g_AotMap, copies);
    }
}

void ReadAotPutBackOutputs(StringMap killed, ArrayList carried)
{
    char classname[64];
    char hammer[16];
    char name[128];
    char target[128];
    char input[64];
    AotOnceOutput once;
    AotCarried row;
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        GetAotLumpKey(entry, "hammerid", hammer, sizeof(hammer));
        GetAotLumpKey(entry, "targetname", name, sizeof(name));
        bool trigger = StrContains(classname, "trigger_", false) == 0;
        for (int key = 0; key < entry.Length; key++)
        {
            int uses;
            entry.Get(key, once.output, sizeof(once.output), once.value, sizeof(once.value));
            if (!SplitAotOutput(once.value, target, sizeof(target), input, sizeof(input), uses))
            {
                continue;
            }
            if (IsAotKillInput(input))
            {
                // One without a name is kept by itself (KeepAotKillable).
                AddAotKilled(killed, StrEqual(target, "!self", false) ? name : target);
            }
            if (StrEqual(input, "SetParent", false))
            {
                strcopy(row.name, sizeof(row.name), target);
                GetAotOutputParameter(once.value, row.carrier, sizeof(row.carrier));
                carried.PushArray(row);
            }
            if (trigger && StrEqual(input, "Open", false))
            {
                g_AotTriggerDoors.SetValue(target, true);
            }
            if (uses > 0 && hammer[0] != '\0')
            {
                once.hammer = StringToInt(hammer);
                once.used = false;
                g_AotOnceOutputs.PushArray(once);
            }
        }
        delete entry;
    }
}

// True when the name is new in the list.
bool AddAotKilled(StringMap killed, const char[] name)
{
    return name[0] != '\0' && name[0] != '!' && killed.SetValue(name, true, false);
}

// What goes with the killed: what is parented to them (from the start, or by
// an output in the wave), and the other two of a cart's train, its model and the weld between them. True when a name was added.
bool SpreadAotKilled(StringMap killed, ArrayList carried)
{
    char classname[64];
    char name[128];
    char first[128];
    char second[128];
    bool added;
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        GetAotLumpKey(entry, "targetname", name, sizeof(name));
        if (StrEqual(classname, "phys_constraint"))
        {
            GetAotLumpKey(entry, "attach1", first, sizeof(first));
            GetAotLumpKey(entry, "attach2", second, sizeof(second));
            if (IsAotNameListed(killed, name) || IsAotNameListed(killed, first) || IsAotNameListed(killed, second))
            {
                added = AddAotKilled(killed, name) || added;
                added = AddAotKilled(killed, first) || added;
                added = AddAotKilled(killed, second) || added;
            }
        }
        else if (name[0] != '\0' && GetAotLumpParent(entry, first, sizeof(first)) && IsAotNameListed(killed, first))
        {
            added = AddAotKilled(killed, name) || added;
        }
        delete entry;
    }
    AotCarried row;
    for (int index = 0; index < carried.Length; index++)
    {
        carried.GetArray(index, row);
        if (IsAotNameListed(killed, row.carrier))
        {
            added = AddAotKilled(killed, row.name) || added;
        }
    }
    return added;
}

// The name before an attachment ("cart,light"). False without a parent.
bool GetAotLumpParent(EntityLumpEntry entry, char[] parent, int maxlen)
{
    GetAotLumpKey(entry, "parentname", parent, maxlen);
    int comma = FindCharInString(parent, ',');
    if (comma != -1)
    {
        parent[comma] = '\0';
    }
    return parent[0] != '\0';
}

// The counters' start values are kept too: TF2 has no way to ask for them.
void KeepAotKillable(EntityLumpEntry entry, StringMap killed)
{
    char classname[64];
    char name[128];
    char value[16];
    GetAotLumpKey(entry, "classname", classname, sizeof(classname));
    GetAotLumpKey(entry, "hammerid", value, sizeof(value));
    int hammer = StringToInt(value);
    bool recorded = IsAotRecordedClass(classname);
    if (hammer == 0 || (!recorded && !IsAotCartPart(classname)))
    {
        return;
    }
    GetAotLumpKey(entry, "targetname", name, sizeof(name));
    bool kept = IsAotNameListed(killed, name) || DoesAotEntryKillItself(entry);
    if (!kept && GetAotLumpParent(entry, name, sizeof(name)))
    {
        kept = IsAotNameListed(killed, name);
    }
    if (!kept && StrEqual(classname, "phys_constraint"))
    {
        GetAotLumpKey(entry, "attach1", name, sizeof(name));
        kept = IsAotNameListed(killed, name);
    }
    if (!kept && !(recorded && IsAotGoneByItself(entry, classname)))
    {
        return;
    }
    AotKeptKey row;
    row.hammer = hammer;
    for (int key = 0; key < entry.Length; key++)
    {
        entry.Get(key, row.key, sizeof(row.key), row.value, sizeof(row.value));
        g_AotKeptKeys.PushArray(row);
    }
}

bool DoesAotEntryKillItself(EntityLumpEntry entry)
{
    char name[64];
    char value[AOT_PUTBACK_VALUE];
    char target[128];
    char input[64];
    int uses;
    for (int key = 0; key < entry.Length; key++)
    {
        entry.Get(key, name, sizeof(name), value, sizeof(value));
        if (SplitAotOutput(value, target, sizeof(target), input, sizeof(input), uses) && StrEqual(target, "!self", false) && IsAotKillInput(input))
        {
            return true;
        }
    }
    return false;
}

bool IsAotGoneByItself(EntityLumpEntry entry, const char[] classname)
{
    char value[16];
    if (StrEqual(classname, "trigger_once") || StrEqual(classname, "func_breakable") || StrEqual(classname, "math_counter"))
    {
        return true;
    }
    if (StrEqual(classname, "logic_relay"))
    {
        // SF_REMOVE_ON_FIRE.
        GetAotLumpKey(entry, "spawnflags", value, sizeof(value));
        return (StringToInt(value) & 1) != 0;
    }
    if (StrEqual(classname, "trigger_multiple"))
    {
        // It removes itself after one touch.
        GetAotLumpKey(entry, "wait", value, sizeof(value));
        return StringToInt(value) < 0;
    }
    return false;
}

// A map may name a group ("gate_*").
bool IsAotNameListed(StringMap names, const char[] name)
{
    bool listed;
    if (name[0] == '\0')
    {
        return false;
    }
    if (names.GetValue(name, listed))
    {
        return true;
    }
    StringMapSnapshot all = names.Snapshot();
    char entry[128];
    for (int index = 0; index < all.Length && !listed; index++)
    {
        all.GetKey(index, entry, sizeof(entry));
        int star = FindCharInString(entry, '*');
        listed = star > 0 ? strncmp(entry, name, star, false) == 0 : StrEqual(entry, name, false);
    }
    delete all;
    return listed;
}
