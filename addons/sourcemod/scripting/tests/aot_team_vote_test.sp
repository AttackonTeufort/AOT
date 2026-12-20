// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of the side vote's count and wait (aot/team_vote_math.inc,
// github.com/AttackonTeufort/AOT/issues/85). Not part of the release: CI
// compiles it, and tools/host-check.ts loads it on the test server, where it
// runs every case once as it loads and prints
//   [UNITTEST] team_vote cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] team_vote FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/team_vote_math.inc"

public Plugin myinfo =
{
    name = "AOT side vote unit test",
    author = "Attack on Teufort contributors",
    description = "Checks the side vote's count and wait",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

int g_Cases;
int g_Failed;

void ExpectInt(const char[] name, int got, int want)
{
    g_Cases++;
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] team_vote FAIL %s: got %d, want %d", name, got, want);
    }
}

void ExpectBool(const char[] name, bool got, bool want)
{
    ExpectInt(name, view_as<int>(got), view_as<int>(want));
}

void ExpectFloat(const char[] name, float got, float want)
{
    g_Cases++;
    if (FloatAbs(got - want) > 0.0001)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] team_vote FAIL %s: got %.4f, want %.4f", name, got, want);
    }
}

public void OnPluginStart()
{
    // Yes votes needed, of the humans present, at 60%.
    ExpectInt("needed, 1 human at 0.6", GetAotSideVotesNeeded(1, 0.6), 1);
    ExpectInt("needed, 2 humans at 0.6", GetAotSideVotesNeeded(2, 0.6), 2);
    ExpectInt("needed, 3 humans at 0.6", GetAotSideVotesNeeded(3, 0.6), 2);
    ExpectInt("needed, 4 humans at 0.6", GetAotSideVotesNeeded(4, 0.6), 3);
    ExpectInt("needed, 5 humans at 0.6", GetAotSideVotesNeeded(5, 0.6), 3);
    ExpectInt("needed, 10 humans at 0.6", GetAotSideVotesNeeded(10, 0.6), 6);
    ExpectInt("needed, 24 humans at 0.6", GetAotSideVotesNeeded(24, 0.6), 15);
    // Two at least with three humans or more, however low the share.
    ExpectInt("needed, 1 human at 0.01", GetAotSideVotesNeeded(1, 0.01), 1);
    ExpectInt("needed, 2 humans at 0.01", GetAotSideVotesNeeded(2, 0.01), 1);
    ExpectInt("needed, 3 humans at 0.01", GetAotSideVotesNeeded(3, 0.01), 2);
    ExpectInt("needed, 12 humans at 0.01", GetAotSideVotesNeeded(12, 0.01), 2);
    ExpectInt("needed, 6 humans at 0.5", GetAotSideVotesNeeded(6, 0.5), 3);
    ExpectInt("needed, 6 humans at 1.0", GetAotSideVotesNeeded(6, 1.0), 6);
    // A share out of range is held to 0.01-1, never to no yes at all.
    ExpectInt("needed, 4 humans at 0", GetAotSideVotesNeeded(4, 0.0), 2);
    ExpectInt("needed, 1 human at 0", GetAotSideVotesNeeded(1, 0.0), 1);
    ExpectInt("needed, 4 humans at 2", GetAotSideVotesNeeded(4, 2.0), 4);
    ExpectInt("needed, no humans", GetAotSideVotesNeeded(0, 0.6), 1);

    // Votes cast do not matter, only yes votes against the humans present.
    ExpectBool("1 yes alone passes", HasAotSideVotePassed(1, 1, 0.6), true);
    ExpectBool("1 yes of 4 fails, even with nobody else voting", HasAotSideVotePassed(1, 4, 0.6), false);
    ExpectBool("1 yes of 3 at 0.01 fails", HasAotSideVotePassed(1, 3, 0.01), false);
    ExpectBool("2 yes of 3 at 0.6 pass", HasAotSideVotePassed(2, 3, 0.6), true);
    ExpectBool("2 yes of 4 at 0.6 fail", HasAotSideVotePassed(2, 4, 0.6), false);
    ExpectBool("3 yes of 5 at 0.6 pass", HasAotSideVotePassed(3, 5, 0.6), true);
    ExpectBool("no yes of 2 fails", HasAotSideVotePassed(0, 2, 0.01), false);
    // Counted when the vote ends: 4 on a team at the start, one left meanwhile.
    ExpectBool("2 yes of the 3 still on a team pass", HasAotSideVotePassed(2, 3, 0.6), true);
    // 2 on a team at the start, 3 more joined meanwhile: the starter alone fails.
    ExpectBool("1 yes of 5 on a team at the end fails", HasAotSideVotePassed(1, 5, 0.6), false);

    // The wait before a player starts another vote: 120 s, 300 after a failed one.
    ExpectFloat("wait, never voted", GetAotSideVoteWait(1000.0, 0.0, false, 120.0, 300.0), 0.0);
    ExpectFloat("wait, just started", GetAotSideVoteWait(1000.0, 1000.0, false, 120.0, 300.0), 120.0);
    ExpectFloat("wait, 50 s later", GetAotSideVoteWait(1050.0, 1000.0, false, 120.0, 300.0), 70.0);
    ExpectFloat("wait, over", GetAotSideVoteWait(1200.0, 1000.0, false, 120.0, 300.0), 0.0);
    ExpectFloat("wait, failed 50 s ago", GetAotSideVoteWait(1050.0, 1000.0, true, 120.0, 300.0), 250.0);
    ExpectFloat("wait, failed long ago", GetAotSideVoteWait(1400.0, 1000.0, true, 120.0, 300.0), 0.0);
    ExpectFloat("wait, failed but the fail wait is shorter", GetAotSideVoteWait(1050.0, 1000.0, true, 120.0, 30.0), 70.0);
    ExpectFloat("wait, off", GetAotSideVoteWait(1000.0, 1000.0, true, 0.0, 0.0), 0.0);

    PrintToServer("[UNITTEST] team_vote cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] team_vote cases=%d failed=%d", g_Cases, g_Failed);
}
