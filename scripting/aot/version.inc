// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Which AOT a server runs, so anyone can check an update landed: sm_version
// (!version in chat) answers the asking player in two lines,
//   [AOT] Attack on Teufort 1.1.2, build abc1234 (2026-12-13)
//   [AOT] GPL-3.0-or-later, source: github.com/AttackOnTeufort/AOT
// The build is stamped when the plugin is compiled: tools/sourcemod.ts passes
// the commit and the day (UTC) as AOT_BUILD_COMMIT and AOT_BUILD_DATE. A
// compile without them is a local build. aot_build and aot_build_date hold the
// same for other plugins and the server's own checks.
//
// On a Renown server Renown's !version answers for Renown and for the AOT it
// runs, so AOT stays quiet while Renown runs: its library "renown", or its
// plugin renown.smx running.

// The license and where to get the source: the legal notice GPL-3.0
// (section 5d) asks an interactive program to show its users.
#define AOT_LICENSE_LINE "GPL-3.0-or-later, source: github.com/AttackOnTeufort/AOT"

#if !defined AOT_BUILD_COMMIT
#define AOT_BUILD_COMMIT ""
#endif
#if !defined AOT_BUILD_DATE
#define AOT_BUILD_DATE ""
#endif

void InitAotVersion()
{
    // Set again after creating: a convar left from an older load keeps its old value.
    ConVar build = CreateConVar("aot_build", AOT_BUILD_COMMIT, "Commit this Attack on Teufort plugin was built from; empty for a local build", FCVAR_DONTRECORD);
    build.SetString(AOT_BUILD_COMMIT);
    ConVar day = CreateConVar("aot_build_date", AOT_BUILD_DATE, "Day this Attack on Teufort plugin was built, UTC", FCVAR_DONTRECORD);
    day.SetString(AOT_BUILD_DATE);
    RegConsoleCmd("sm_version", Command_AotVersion, "sm_version: the Attack on Teufort version and build this server runs");
}

bool IsRenownRunning()
{
    if (LibraryExists("renown"))
    {
        return true;
    }
    Handle renown = FindPluginByFile("renown.smx");
    return renown != null && GetPluginStatus(renown) == Plugin_Running;
}

// "Attack on Teufort 1.1.2, build abc1234 (2026-12-13)"; a local build says so.
void FormatAotVersion(char[] line, int size)
{
    char build[16] = "local build";
    if (strlen(AOT_BUILD_COMMIT) >= 7)
    {
        char commit[8];
        strcopy(commit, sizeof(commit), AOT_BUILD_COMMIT);
        Format(build, sizeof(build), "build %s", commit);
    }
    if (strlen(AOT_BUILD_DATE) > 0)
    {
        Format(line, size, "Attack on Teufort %s, %s (%s)", AOT_VERSION, build, AOT_BUILD_DATE);
    }
    else
    {
        Format(line, size, "Attack on Teufort %s, %s", AOT_VERSION, build);
    }
}

public Action Command_AotVersion(int client, int args)
{
    if (IsRenownRunning())
    {
        return Plugin_Continue;
    }
    char line[96];
    FormatAotVersion(line, sizeof(line));
    ReplyToCommand(client, "[AOT] %s", line);
    ReplyToCommand(client, "[AOT] %s", AOT_LICENSE_LINE);
    return Plugin_Handled;
}
