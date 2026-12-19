// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of the names AOT puts into a server command (aot/command_words.inc):
// a stage name read from the map, the map's own name. Not part of the release:
// CI compiles it, and tools/host-check.ts loads it on the test server, where it
// runs every case once as it loads and prints
//   [UNITTEST] command_words cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] command_words FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/command_words.inc"

public Plugin myinfo =
{
    name = "AOT command words unit test",
    author = "Attack on Teufort contributors",
    description = "Checks which names AOT puts into a server command",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

int g_Cases;
int g_Failed;

void Expect(const char[] name, const char[] text, const char[] alsoAllowed, bool want)
{
    g_Cases++;
    bool got = IsAotCommandWord(text, alsoAllowed);
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] command_words FAIL %s: got %d, want %d", name, got, want);
    }
}

public void OnPluginStart()
{
    // Stage names of TF2's own maps and of Workshop maps.
    Expect("Dustbowl's stage", "round_1", "", true);
    Expect("Gold Rush's stage", "stage1_round", "", true);
    Expect("dash and dot", "Round-2.b", "", true);
    Expect("digits only", "3", "", true);
    Expect("wave number", "12", "", true);

    // Anything else is refused.
    Expect("empty", "", "", false);
    Expect("semicolon", "round_1;quit", "", false);
    Expect("space", "round 1", "", false);
    Expect("quote", "round\"1", "", false);
    Expect("single quote", "round'1", "", false);
    Expect("newline", "round\n1", "", false);
    Expect("carriage return", "round\r1", "", false);
    Expect("tab", "round\t1", "", false);
    Expect("comment", "round//1", "", false);
    Expect("slash", "workshop/cp_map", "", false);
    Expect("dollar", "$round", "", false);
    Expect("plus", "+round", "", false);
    Expect("not ASCII", "ründe", "", false);

    // A path: "/" too, when the caller asks for it, and nothing more.
    Expect("Workshop map", "workshop/cp_orange_x3.ugc123456", "/", true);
    Expect("map", "pl_goldrush", "/", true);
    Expect("path with semicolon", "workshop/a;quit", "/", false);
    Expect("path with quote", "workshop/a\"", "/", false);
    Expect("path with space", "workshop/a b", "/", false);

    PrintToServer("[UNITTEST] command_words cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] command_words cases=%d failed=%d", g_Cases, g_Failed);
}
