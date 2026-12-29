// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of AOT's memory of the places where robots get stuck
// (aot/stuck_places.inc), with places of cp_degrootkeep (#130). Not part of
// the release: CI compiles it, and tools/host-check.ts loads it on the test
// server, where it runs every case once as it loads and prints
//   [UNITTEST] stuck_places cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] stuck_places FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/stuck_places.inc"

public Plugin myinfo =
{
    name = "AOT stuck places unit test",
    author = "Attack on Teufort contributors",
    description = "Checks AOT's memory of the places where robots get stuck",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

#define ACROSS 48.0
#define RISE 96.0

int g_Cases;
int g_Failed;

void Expect(const char[] name, int got, int want)
{
    g_Cases++;
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] stuck_places FAIL %s: got %d, want %d", name, got, want);
    }
}

public void OnPluginStart()
{
    float wall[3] = {543.0, 2097.0, 192.0};
    float beside[3] = {544.0, 2130.0, 190.0};
    float further[3] = {543.0, 2175.0, 192.0};
    float below[3] = {543.0, 2097.0, -60.0};
    float past[3] = {825.0, 1925.0, -55.0};
    float way[3];

    // No list yet.
    ArrayList places = null;
    Expect("nothing on no list", FindAotPlace(places, wall, ACROSS, RISE), -1);
    Expect("no list knows no place", IsAotPlaceKnown(places, 0), false);
    Expect("no list has no way", GetAotPlaceWay(places, 0, way), false);
    SetAotPlaceWay(places, 0, past);
    ClearAotPlaceWay(places, 0);

    // One robot is not enough, a second one near it is.
    Expect("first robot", NoteAotPlace(places, wall, ACROSS, RISE), 0);
    Expect("one robot", IsAotPlaceKnown(places, 0), false);
    Expect("second robot, same place", NoteAotPlace(places, beside, ACROSS, RISE), 0);
    Expect("two robots", IsAotPlaceKnown(places, 0), true);

    // Further along the wall, or a floor lower, is another place.
    Expect("further along", FindAotPlace(places, further, ACROSS, RISE), -1);
    Expect("a floor lower", FindAotPlace(places, below, ACROSS, RISE), -1);
    Expect("another place", NoteAotPlace(places, further, ACROSS, RISE), 1);
    Expect("another place is not known", IsAotPlaceKnown(places, 1), false);

    // The way past it: kept, for that place only, and forgotten when it fails.
    Expect("no way yet", GetAotPlaceWay(places, 0, way), false);
    SetAotPlaceWay(places, 0, past);
    Expect("a way", GetAotPlaceWay(places, 0, way), true);
    Expect("the way's x", RoundToNearest(way[0]), 825);
    Expect("the way's y", RoundToNearest(way[1]), 1925);
    Expect("the way's z", RoundToNearest(way[2]), -55);
    Expect("not the other place's way", GetAotPlaceWay(places, 1, way), false);
    ClearAotPlaceWay(places, 0);
    Expect("a way that failed", GetAotPlaceWay(places, 0, way), false);
    Expect("the place stays known", IsAotPlaceKnown(places, 0), true);

    // Rows that are not there.
    Expect("row -1", IsAotPlaceKnown(places, -1), false);
    Expect("row past the end", GetAotPlaceWay(places, 2, way), false);
    SetAotPlaceWay(places, 2, past);
    ClearAotPlaceWay(places, -1);

    // A full list takes no new place, and still counts the ones on it.
    float place[3];
    while (places.Length < AOT_PLACE_LIMIT)
    {
        place[0] = 1000.0 * float(places.Length);
        NoteAotPlace(places, place, ACROSS, RISE);
    }
    place[0] = -5000.0;
    Expect("a full list", NoteAotPlace(places, place, ACROSS, RISE), -1);
    Expect("a full list counts on", NoteAotPlace(places, further, ACROSS, RISE), 1);
    Expect("and knows the place", IsAotPlaceKnown(places, 1), true);
    delete places;

    // Signal robots (#143): sizes and health from real missions.
    Expect("a signal Scout", IsAotSignalSize(0.001, 1), true);
    Expect("a signal with 5 health", IsAotSignalSize(0.01, 5), true);
    Expect("a tiny boss", IsAotSignalSize(0.05, 4000), false);
    Expect("a tiny Scout that fights", IsAotSignalSize(0.08, 125), false);
    Expect("a normal robot nearly dead", IsAotSignalSize(1.0, 1), false);

    PrintToServer("[UNITTEST] stuck_places cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] stuck_places cases=%d failed=%d", g_Cases, g_Failed);
}
