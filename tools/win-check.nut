// The win check's counts (tools/win-check.ts, #94), one line just before each
// win: how many areas the map's navigation mesh has, and for each side how
// many spawn points stand in its spawn rooms and how long TF2's list of those
// rooms' exits is. TF2 adds every exit area of a room to that list once per
// enabled spawn point in the room (CTFNavMesh::DecorateMesh). Its
// CollectSpawnRoomThresholdAreas then counts along that list but reads the
// mesh's list of all areas, so a list longer than the mesh reads past its end.
//   [WINCHECK] MESH areas=<n> red_points=<n> red_exits=<n> blu_points=<n> blu_exits=<n>
// A room's box stands in for its brush, so a room that is not a box can count
// some exits more than TF2 does.
local EXIT = 8;
local areas = {};
NavMesh.GetAllAreas(areas);
local exits = [];
foreach (area in areas)
	if (area.HasAttributeTF(EXIT)) exits.append(area.GetCenter() + Vector(0, 0, 18));

local points = [0, 0, 0, 0];
local listed = [0, 0, 0, 0];
function Inside(point, low, high) {
	return point.x >= low.x && point.x <= high.x && point.y >= low.y && point.y <= high.y && point.z >= low.z && point.z <= high.z;
}
for (local room = null; room = Entities.FindByClassname(room, "func_respawnroom");) {
	if (NetProps.GetPropBool(room, "m_bDisabled")) continue;
	local low = room.GetOrigin() + room.GetBoundingMins();
	local high = room.GetOrigin() + room.GetBoundingMaxs();
	local here = 0;
	foreach (exit in exits)
		if (Inside(exit, low, high)) here++;
	for (local spot = null; spot = Entities.FindByClassname(spot, "info_player_teamspawn");) {
		if (NetProps.GetPropBool(spot, "m_bDisabled") || !Inside(spot.GetOrigin(), low, high)) continue;
		local team = spot.GetTeam();
		if (team != 2 && team != 3) continue;
		points[team]++;
		listed[team] += here;
	}
}
printl(format("[WINCHECK] MESH areas=%d red_points=%d red_exits=%d blu_points=%d blu_exits=%d", areas.len(), points[2], listed[2], points[3], listed[3]));
