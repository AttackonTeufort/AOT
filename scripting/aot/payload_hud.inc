// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_HUD_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_HUD_INCLUDED

// AOT: the payload HUD on payload maps (#49). An AOT map is Mann vs. Machine
// to TF2 (missions.inc sets the game type to 5), and the client picks its
// objective panel from the game type: Mann vs. Machine shows the row of
// control points, so a payload map lost its track, cart and checkpoints
// (CTFHudObjectiveStatus::SetVisiblePanels, tf_hud_objectivestatus.cpp).
// The game rules carry a second value for exactly this: the HUD type, which
// map makers set with tf_gamerules' hud_type. A HUD type of payload shows the
// payload panel and hides the control point row whatever the game type is;
// the wave bar, the money and the upgrade station are other panels and stay.
// For payload race, the two-cart panel follows the multiple trains flag,
// which TF2 sets only when the game type is payload, so AOT sets it too.
// Nothing on the server reads the HUD type outside training. The flag is
// read by the server for payload race scoring and attack/defend, which do
// not apply in Mann vs. Machine.
// A map is payload when it has a cart, as the rest of AOT has it
// (map_mode.inc). In the control point part of a mixed map (cppl_gavle) the
// HUD type goes back to control points. The values are set on
// the play tick while AOT runs on the map, so a mission switch, a lost wave
// or a round restart cannot leave them unset; nothing is written when they
// already match. The game rules are made again for each map, so the next map
// starts from its own values.
// Included from aot.sp.

// TF2's HUD types (tf_shareddefs.h).
#define AOT_HUDTYPE_UNDEFINED 0
#define AOT_HUDTYPE_CP 2
#define AOT_HUDTYPE_ESCORT 3

void TickAotPayloadHud()
{
    TickAotPointRound();
    if (!IsAotCartRound())
    {
        LeaveAotPayloadHud();
        return;
    }
    bool race = FindEntityByClassname(-1, "tf_logic_multiple_escort") != -1;
    int hud = GameRules_GetProp("m_nHudType");
    int trains = GameRules_GetProp("m_bMultipleTrains");
    if (hud == AOT_HUDTYPE_ESCORT && trains == view_as<int>(race))
    {
        return;
    }
    GameRules_SetProp("m_nHudType", AOT_HUDTYPE_ESCORT);
    GameRules_SetProp("m_bMultipleTrains", race ? 1 : 0);
    AotTrace("aot_payload_hud", "%s hud_type %d->%d multiple_trains %d->%d game_type %d", g_AotMap, hud, GameRules_GetProp("m_nHudType"), trains, GameRules_GetProp("m_bMultipleTrains"), GameRules_GetProp("m_nGameType"));
}

// A map with a cart, in its control point part.
void LeaveAotPayloadHud()
{
    if (!HasAotMapCart() || GameRules_GetProp("m_nHudType") != AOT_HUDTYPE_ESCORT)
    {
        return;
    }
    GameRules_SetProp("m_nHudType", AOT_HUDTYPE_CP);
    GameRules_SetProp("m_bMultipleTrains", 0);
    AotTrace("aot_payload_hud", "%s hud_type %d->%d multiple_trains 0 game_type %d", g_AotMap, AOT_HUDTYPE_ESCORT, GameRules_GetProp("m_nHudType"), GameRules_GetProp("m_nGameType"));
}
