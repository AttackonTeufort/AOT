// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Optional auto-update through Updater (updater.smx by GoD-Tony, or a fork
// that reads the same update file). Without Updater AOT runs as before: its
// natives are optional (include/updater.inc, included with REQUIRE_PLUGIN off).
//
// Updater reads AOT_UPDATE_URL when AOT or Updater loads and once a day. When
// the version there is not this one, it downloads the files the update file
// lists over the old ones and calls Updater_OnPluginUpdated. The release
// workflow writes that file and the files next to it (tools/updater.ts).
//
// SourceMod loads a plugin again when its file changed at the next map
// change, so the new AOT never starts in the middle of a wave: an empty
// server changes to the same map at once, a server with players keeps playing
// and runs the new AOT from its next map.

#include "command_words.inc"

#if !defined AOT_UPDATE_URL
#define AOT_UPDATE_URL "https://raw.githubusercontent.com/AttackonTeufort/AOT/updater/update.txt"
#endif

// AOT is on Updater's list. SourceMod also calls OnLibraryAdded for a library
// that was already there when AOT loads, so this keeps it to one entry.
bool g_aotOnUpdater = false;

void InitAotAutoUpdate()
{
    if (LibraryExists("updater"))
    {
        AddAotToUpdater();
    }
}

public void OnLibraryAdded(const char[] name)
{
    if (StrEqual(name, "updater"))
    {
        AddAotToUpdater();
    }
}

public void OnLibraryRemoved(const char[] name)
{
    if (StrEqual(name, "updater"))
    {
        g_aotOnUpdater = false;
    }
}

void AddAotToUpdater()
{
    if (g_aotOnUpdater)
    {
        return;
    }
    g_aotOnUpdater = true;
    Updater_AddPlugin(AOT_UPDATE_URL);
    LogMessage("AOT %s: Updater keeps AOT current from %s", AOT_VERSION, AOT_UPDATE_URL);
}

public void Updater_OnPluginUpdated()
{
    if (CountAotPeople() > 0)
    {
        LogMessage("AOT %s: Updater installed a new version; it runs from the next map", AOT_VERSION);
        return;
    }
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    // A Workshop map's name comes from its file: only a plain name (and the
    // "/" of workshop/) goes into the command (command_words.inc).
    if (!IsAotCommandWord(map, "/"))
    {
        LogMessage("AOT %s: Updater installed a new version; it runs from the next map", AOT_VERSION);
        return;
    }
    LogMessage("AOT %s: Updater installed a new version; changing to %s to run it on this empty server", AOT_VERSION, map);
    ServerCommand("changelevel \"%s\"", map);
}

// People connected or connecting; bots do not count.
int CountAotPeople()
{
    int count = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientConnected(client) && !IsFakeClient(client))
        {
            count++;
        }
    }
    return count;
}
