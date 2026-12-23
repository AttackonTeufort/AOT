// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's drives between two stops: how far, and to what pose.
// Included from tests/aot_tank_hit_test.sp.

// The Tanks go on where the last one got to, so the track has to do for all.
void StartDrive()
{
    int drives = STOPS - g_Stop + (SIZES - 1 - g_Size) * (STOPS - 1);
    g_Volley = false;
    g_DriveFrom = TrackDone();
    g_DriveShare = (TRACK_USED - g_DriveFrom) / float(drives);
    SetPhase(PHASE_DRIVE);
}

// Within a quarter turn: the box is the same at 0 and 90 degrees.
float QuarterYaw(float yaw)
{
    while (yaw < 0.0)
    {
        yaw += 90.0;
    }
    while (yaw >= 90.0)
    {
        yaw -= 90.0;
    }
    return yaw;
}

// Whether the Tank stands turned or tilted as at none of its stops yet.
bool IsNewPose(int tank)
{
    float angles[3];
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    float yaw = QuarterYaw(angles[1]);
    float pitch = AngleOf(angles[0]);
    for (int stop = 0; stop < g_Stop; stop++)
    {
        float turned = FloatAbs(yaw - g_StopYaw[stop]);
        turned = turned > 45.0 ? 90.0 - turned : turned;
        if (turned < 15.0 && FloatAbs(pitch - g_StopPitch[stop]) < 5.0)
        {
            return false;
        }
    }
    return true;
}

float AngleOf(float angle)
{
    return angle > 180.0 ? angle - 360.0 : angle;
}
