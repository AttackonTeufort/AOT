// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MISSION_NAMES_INCLUDED
    #endinput
#endif
#define _AOT_MISSION_NAMES_INCLUDED

// AOT: the missions of a map as players see them, each once and under one
// name in the menu, the votes, chat and sm_aot_missions. Included from aot.sp.
//
// The catalogue has some missions more than once under one label: AOT's copy
// without Tanks, TF2's own file, and a copy made for one map. A list shows:
//
//   - on the map a copy is made for, only that copy
//   - on a payload map, the version with Tanks, marked "[Tanks]", and the one
//     without
//   - on every other map, where each Tank comes as a giant (mission_tanks.inc),
//     one version: AOT's, which needs no such change
//
// A version left out still runs by its name: in votes, server settings and
// saved map pools. tools/mission-names.ts has the same rule and fails the
// build when two missions of a map would read the same.

// The longest name shown: a label and its mark.
#define AOT_MISSION_LABEL 80
#define AOT_TANKS_MARK " [Tanks]"

// Two entries are versions of one mission.
bool IsAotSameMission(AotCatalogEntry one, AotCatalogEntry other)
{
    return StrEqual(one.label, other.label, false) && StrEqual(one.tier, other.tier, false);
}

// The mission sends Tanks on this map, so its name says so.
bool IsAotTankMission(AotCatalogEntry entry)
{
    return entry.tanks > 0 && IsAotTankMap();
}

void FormatAotEntryLabel(AotCatalogEntry entry, char[] label, int maxlen)
{
    FormatEx(label, maxlen, "%s%s", entry.label, IsAotTankMission(entry) ? AOT_TANKS_MARK : "");
}

// Whether a list shows "other" and not "entry", two versions of one mission.
// first: other comes before entry in the list.
bool IsAotTwinShown(AotCatalogEntry other, AotCatalogEntry entry, bool first)
{
    bool otherOwn = other.listed || other.map[0] != '\0';
    bool entryOwn = entry.listed || entry.map[0] != '\0';
    if (otherOwn != entryOwn)
    {
        return otherOwn;
    }
    if ((other.tanks > 0) != (entry.tanks > 0))
    {
        // On a payload map both show, one of them marked.
        return !IsAotTankMap() && other.tanks == 0;
    }
    if (!StrEqual(other.source, entry.source))
    {
        return StrEqual(other.source, "aot");
    }
    return first;
}

// Leaves one version of each mission in a map's list, or on a payload map one
// with Tanks and one without.
void HideAotMissionTwins(ArrayList entries)
{
    AotCatalogEntry entry;
    AotCatalogEntry other;
    for (int index = entries.Length - 1; index >= 0; index--)
    {
        entries.GetArray(index, entry);
        for (int at = 0; at < entries.Length; at++)
        {
            if (at == index)
            {
                continue;
            }
            entries.GetArray(at, other);
            if (IsAotSameMission(entry, other) && IsAotTwinShown(other, entry, at < index))
            {
                entries.Erase(index);
                break;
            }
        }
    }
}

// For the random pick: of a mission's version with Tanks and the one without,
// one stays, either as likely, so no mission comes up twice as often.
void MergeAotTankVersions(ArrayList entries)
{
    AotCatalogEntry entry;
    AotCatalogEntry other;
    for (int index = entries.Length - 1; index > 0; index--)
    {
        entries.GetArray(index, entry);
        for (int at = 0; at < index; at++)
        {
            entries.GetArray(at, other);
            if (IsAotSameMission(entry, other))
            {
                if (GetURandomInt() % 2 == 0)
                {
                    entries.SetArray(at, entry);
                }
                entries.Erase(index);
                break;
            }
        }
    }
}

// Where a mission is in a list of AotCatalogEntry, or -1.
int FindAotEntry(ArrayList entries, const char[] mission)
{
    AotCatalogEntry entry;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        if (StrEqual(entry.name, mission, false))
        {
            return index;
        }
    }
    return -1;
}

// The missions this map can run, and the running one wherever it came from
// (aot_popfile or another plugin). A running version the list leaves out
// takes the place of the one that reads the same. The caller deletes the list.
ArrayList GetAotMenuMissions()
{
    ArrayList entries = new ArrayList(sizeof(AotCatalogEntry));
    GetAotAvailableMissions(g_AotMap, entries);
    if (!g_AotPlanned || g_AotPopfile[0] == '\0' || FindAotEntry(entries, g_AotPopfile) != -1)
    {
        return entries;
    }
    AotCatalogEntry running;
    DescribeAotListedMission(g_AotMap, g_AotPopfile, running);
    running.listed = false;
    AotCatalogEntry entry;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        if (IsAotSameMission(entry, running) && IsAotTankMission(entry) == IsAotTankMission(running))
        {
            entries.SetArray(index, running);
            return entries;
        }
    }
    entries.PushArray(running);
    return entries;
}

bool IsAotRunningMission(const char[] mission)
{
    return g_AotPlanned && StrEqual(mission, g_AotPopfile, false);
}

// What players read for a mission on this map, also for one its list leaves
// out: its label, marked when it sends Tanks here, else its name.
void GetAotMissionLabel(const char[] mission, char[] label, int maxlen)
{
    AotCatalogEntry entry;
    DescribeAotListedMission(g_AotMap, mission, entry);
    FormatAotEntryLabel(entry, label, maxlen);
}
