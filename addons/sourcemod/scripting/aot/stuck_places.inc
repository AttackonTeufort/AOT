// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_STUCK_PLACES_INCLUDED
    #endinput
#endif
#define _AOT_STUCK_PLACES_INCLUDED

// AOT: the places of a map where robots get stuck again and again, and from
// where to where a robot really got away. One list for the spawn room
// (stuck.inc), one for the rest of the map (stuck_field.inc).
// Included from aot.sp. It asks the game nothing, so the unit test
// (tests/aot_stuck_places_test.sp) includes it alone.

// Places on one list, at most.
#define AOT_PLACE_LIMIT 64
// A place is known once this many robots needed help there.
#define AOT_PLACE_KNOWN 2
// A signal robot (stuck.inc, #143) is no bigger than this and has at most this
// much health. Missions give theirs 0.001 to 0.01 and 1 to 5; a small robot
// that fights (0.08 and up, or thousands of health) is none.
#define AOT_SIGNAL_SCALE 0.05
#define AOT_SIGNAL_HEALTH 5

// A row of a list: the place, how many robots were helped there, and where
// one of them was put that got away from there.
enum
{
    AotPlace_X,
    AotPlace_Y,
    AotPlace_Z,
    AotPlace_Count,
    AotPlace_HasWay,
    AotPlace_WayX,
    AotPlace_WayY,
    AotPlace_WayZ,
    AotPlace_Block
};

bool IsAotSignalSize(float scale, int health)
{
    return scale <= AOT_SIGNAL_SCALE && health <= AOT_SIGNAL_HEALTH;
}

// Within this far across the ground, and this far up or down.
bool IsAotPlaceNear(const float origin[3], const float place[3], float across, float rise)
{
    float x = origin[0] - place[0];
    float y = origin[1] - place[1];
    return x * x + y * y <= across * across && FloatAbs(origin[2] - place[2]) <= rise;
}

// The row of the place near a robot, or -1. The list may be null.
int FindAotPlace(ArrayList places, const float origin[3], float across, float rise)
{
    int count = places == null ? 0 : places.Length;
    for (int row = 0; row < count; row++)
    {
        float place[3];
        for (int axis = 0; axis < 3; axis++)
        {
            place[axis] = places.Get(row, AotPlace_X + axis);
        }
        if (IsAotPlaceNear(origin, place, across, rise))
        {
            return row;
        }
    }
    return -1;
}

// One more robot was helped here. The row, or -1 when the list is full.
int NoteAotPlace(ArrayList &places, const float origin[3], float across, float rise)
{
    if (places == null)
    {
        places = new ArrayList(AotPlace_Block);
    }
    int row = FindAotPlace(places, origin, across, rise);
    if (row == -1)
    {
        if (places.Length >= AOT_PLACE_LIMIT)
        {
            return -1;
        }
        row = places.Push(origin[0]);
        places.Set(row, origin[1], AotPlace_Y);
        places.Set(row, origin[2], AotPlace_Z);
        places.Set(row, 0, AotPlace_Count);
        places.Set(row, false, AotPlace_HasWay);
    }
    places.Set(row, places.Get(row, AotPlace_Count) + 1, AotPlace_Count);
    return row;
}

bool IsAotPlaceKnown(ArrayList places, int row)
{
    return places != null && row >= 0 && row < places.Length && places.Get(row, AotPlace_Count) >= AOT_PLACE_KNOWN;
}

// A robot put at way got away from this place.
void SetAotPlaceWay(ArrayList places, int row, const float way[3])
{
    if (places == null || row < 0 || row >= places.Length)
    {
        return;
    }
    places.Set(row, true, AotPlace_HasWay);
    for (int axis = 0; axis < 3; axis++)
    {
        places.Set(row, way[axis], AotPlace_WayX + axis);
    }
}

// A robot put there came back.
void ClearAotPlaceWay(ArrayList places, int row)
{
    if (places != null && row >= 0 && row < places.Length)
    {
        places.Set(row, false, AotPlace_HasWay);
    }
}

bool GetAotPlaceWay(ArrayList places, int row, float way[3])
{
    if (places == null || row < 0 || row >= places.Length || !places.Get(row, AotPlace_HasWay))
    {
        return false;
    }
    for (int axis = 0; axis < 3; axis++)
    {
        way[axis] = places.Get(row, AotPlace_WayX + axis);
    }
    return true;
}
