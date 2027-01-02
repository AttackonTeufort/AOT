// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_FILTER_GUARD_INCLUDED
    #endinput
#endif
#define _AOT_FILTER_GUARD_INCLUDED

// AOT: a filter tested with a player who has left (#15).
// ctf_helltrain_event has a trigger_brush named game_playerdie: TF2 uses it
// each time a player dies, and it sends TestActivator to a filter_activator_name.
// A player who leaves dies on the way out, so the input waits in the event
// queue while the player is removed. When it runs, the activator is gone and
// TF2 reads it anyway (CFilterName::PassesFilterImpl): the server stops. It
// stopped each time the host check's player left, and it would stop each time
// a person left titan's server on that map while alive.
// Each filter gets a VScript input hook that drops TestActivator when there is
// no activator: TF2 calls Input<name> in the entity's scope before the input.
// Filters are made again with each round, so this runs at each round start.
// Included from aot.sp; called from payload_reset.inc.

void GuardAotFilters()
{
    int guarded = 0;
    int entity = -1;
    // TF2 takes a * at the end of a class name as a wildcard.
    while ((entity = FindEntityByClassname(entity, "filter_*")) != -1)
    {
        RunAotScript(entity, "self.ValidateScriptScope();self.GetScriptScope().InputTestActivator<-function(){return activator!=null&&activator.IsValid()}");
        guarded++;
    }
    AotTrace("filter_guard", "filters=%d", guarded);
}
